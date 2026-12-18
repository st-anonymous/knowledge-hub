# Logging framework

"Design a logger like Log4j/SLF4J" tests interface design (logger, appender, formatter), the Chain of Responsibility and Decorator patterns, hierarchical configuration, and one hard production question: **what happens when logging is slower than the application?**

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Levels? | TRACE < DEBUG < INFO < WARN < ERROR; a logger prints its level and above |
| Configuration? | Level per logger name, inherited by dotted hierarchy (`com.shop` configures `com.shop.cart`) |
| Destinations? | Console, file, remote; several at once |
| Formats? | Plain pattern and JSON (for log shippers) |
| Context? | Request id and user id attached automatically (MDC) |
| Performance? | Callers must not block on I/O; a disabled level must cost almost nothing |

## Model

```mermaid
classDiagram
  class LoggerContext {
    -Map levels
    -List appenders
    +get(name) Logger
    +effectiveLevel(name) Level
  }
  class Logger {
    +isEnabled(Level) boolean
    +log(Level, template, args)
  }
  class Appender {
    <<interface>>
    +append(LogEvent)
  }
  class Formatter {
    <<interface>>
    +format(LogEvent) String
  }
  class AsyncAppender
  class MemoryAppender
  class JsonFormatter
  class PatternFormatter
  LoggerContext "1" o-- "many" Logger
  LoggerContext --> Appender
  Appender <|.. AsyncAppender
  Appender <|.. MemoryAppender
  AsyncAppender --> Appender : wraps
  MemoryAppender --> Formatter
  Formatter <|.. JsonFormatter
  Formatter <|.. PatternFormatter
```

```java
enum Level { TRACE, DEBUG, INFO, WARN, ERROR }
record LogEvent(Instant time, Level level, String logger, String thread, String message, Map<String, String> context) {}

interface Formatter { String format(LogEvent e); }
interface Appender { void append(LogEvent e); default void flush() {} }
```

## Formatters (Strategy)

```java
static final class PatternFormatter implements Formatter {
    public String format(LogEvent e) {
        return e.time() + " " + e.level() + " [" + e.thread() + "] " + e.logger() + " - " + e.message()
            + (e.context().isEmpty() ? "" : " " + e.context());
    }
}
static final class JsonFormatter implements Formatter {
    public String format(LogEvent e) {
        StringBuilder sb = new StringBuilder("{\"ts\":\"").append(e.time()).append("\",\"level\":\"").append(e.level())
            .append("\",\"logger\":\"").append(esc(e.logger())).append("\",\"msg\":\"").append(esc(e.message())).append('"');
        e.context().forEach((k, v) -> sb.append(",\"").append(esc(k)).append("\":\"").append(esc(v)).append('"'));
        return sb.append('}').toString();
    }
    private static String esc(String s) { return s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\\n"); }
}
```

## Appenders and the async decorator

`AsyncAppender` wraps any appender (Decorator). Callers enqueue; one background thread drains in batches. The bounded queue forces a policy decision when it is full:

| Policy | Effect |
|---|---|
| Block the caller | No loss, but logging can stall request threads (Logback's default `neverBlock=false`) |
| Drop low levels, block for WARN/ERROR | What this design does: debug noise is shed, errors are kept |
| Drop everything when full, count drops | Lowest latency, lose errors in a storm |

```java
/** Collects lines in memory: the test double, and a stand-in for console or file. */
static final class MemoryAppender implements Appender {
    private final Formatter fmt; final List<String> lines = Collections.synchronizedList(new ArrayList<>());
    MemoryAppender(Formatter fmt) { this.fmt = fmt; }
    public void append(LogEvent e) { lines.add(fmt.format(e)); }
}
/** Decorator: hands events to a background thread so callers never block on I/O.
 *  Bounded queue; when full, drop DEBUG/TRACE and count drops, but block for WARN/ERROR. */
static final class AsyncAppender implements Appender, AutoCloseable {
    private final BlockingQueue<LogEvent> queue; private final Appender target; private final Thread worker;
    final AtomicLong dropped = new AtomicLong();
    private volatile boolean running = true;
    AsyncAppender(Appender target, int capacity) {
        this.target = target; this.queue = new ArrayBlockingQueue<>(capacity);
        worker = new Thread(this::drain, "log-writer"); worker.setDaemon(true); worker.start();
    }
    public void append(LogEvent e) {
        if (e.level().compareTo(Level.WARN) >= 0) {
            try { queue.put(e); } catch (InterruptedException ie) { Thread.currentThread().interrupt(); }
        } else if (!queue.offer(e)) dropped.incrementAndGet();
    }
    private void drain() {
        List<LogEvent> batch = new ArrayList<>();
        while (running || !queue.isEmpty()) {
            try {
                LogEvent first = queue.poll(50, TimeUnit.MILLISECONDS);
                if (first == null) continue;
                batch.add(first); queue.drainTo(batch, 255);          // batch writes for throughput
                for (LogEvent ev : batch) target.append(ev);
                target.flush(); batch.clear();
            } catch (InterruptedException ie) { Thread.currentThread().interrupt(); return; }
        }
    }
    public void close() {                                        // flush what is queued, bounded wait
        running = false;
        try { worker.join(2000); } catch (InterruptedException ie) { Thread.currentThread().interrupt(); }
    }
}
```

:::warn Never an unbounded queue
An unbounded queue turns a slow disk or log collector into an `OutOfMemoryError` in the application. Bound it, choose a full-queue policy, and export the drop counter as a metric.
:::

## Logger, hierarchy and MDC

```java
/** Logger per name; level and appenders inherited from the nearest configured ancestor ("a.b" → "a" → root). */
static final class LoggerContext {
    private final Map<String, Level> levels = new ConcurrentHashMap<>();
    private final List<Appender> appenders = new CopyOnWriteArrayList<>();
    private final Map<String, Logger> loggers = new ConcurrentHashMap<>();
    LoggerContext(Level rootLevel) { levels.put("", rootLevel); }
    void setLevel(String name, Level l) { levels.put(name, l); }
    void addAppender(Appender a) { appenders.add(a); }
    Logger get(String name) { return loggers.computeIfAbsent(name, n -> new Logger(n, this)); }
    Level effectiveLevel(String name) {
        for (String n = name; ; n = n.contains(".") ? n.substring(0, n.lastIndexOf('.')) : "") {
            Level l = levels.get(n);
            if (l != null) return l;
            if (n.isEmpty()) return Level.INFO;
        }
    }
    void dispatch(LogEvent e) { for (Appender a : appenders) a.append(e); }
}
static final class Logger {
    private final String name; private final LoggerContext ctx;
    private static final ThreadLocal<Map<String, String>> MDC = ThreadLocal.withInitial(HashMap::new);
    Logger(String name, LoggerContext ctx) { this.name = name; this.ctx = ctx; }
    static void mdcPut(String k, String v) { MDC.get().put(k, v); }
    static void mdcClear() { MDC.remove(); }                     // pooled threads: always clear
    boolean isEnabled(Level l) { return l.compareTo(ctx.effectiveLevel(name)) >= 0; }
    void log(Level l, String template, Object... args) {
        if (!isEnabled(l)) return;                                // cheap check before formatting
        ctx.dispatch(new LogEvent(Instant.now(), l, name, Thread.currentThread().getName(),
            render(template, args), Map.copyOf(MDC.get())));
    }
    void info(String t, Object... a) { log(Level.INFO, t, a); }
    void debug(String t, Object... a) { log(Level.DEBUG, t, a); }
    void error(String t, Object... a) { log(Level.ERROR, t, a); }
    static String render(String t, Object... args) {             // SLF4J-style {} placeholders
        StringBuilder sb = new StringBuilder(); int ai = 0, i = 0;
        while (i < t.length()) {
            if (i + 1 < t.length() && t.charAt(i) == '{' && t.charAt(i + 1) == '}' && ai < args.length) {
                sb.append(args[ai++]); i += 2;
            } else sb.append(t.charAt(i++));
        }
        return sb.toString();
    }
}
```

Design notes:
- **Cheap when disabled:** the level check comes before message formatting; `{}` placeholders avoid string concatenation for disabled levels. Lambdas (`log.debug(() -> expensive())`) for truly expensive arguments.
- **MDC** is a `ThreadLocal` map copied into each event. In thread pools, clear it in a `finally`; with `CompletableFuture` or reactive code, propagate it explicitly (or use context propagation libraries).
- **Loggers are cached per name** in a `ConcurrentHashMap`; appenders live in a `CopyOnWriteArrayList` because they are read on every event and changed almost never.

## Follow-up questions

:::q[mid] Which patterns did you use, and why?
Strategy for formatters, Decorator for async (and for filtering or buffering appenders), Chain of Responsibility in spirit for the logger hierarchy (a logger defers to its parent's level), Singleton-ish for the context (one per application, but injectable for tests), Factory for `get(name)`.
:::

:::q[mid] How do you change log levels at runtime without restarting?
Levels live in a concurrent map read on each call, so updating them is enough. Expose an admin endpoint (Spring Boot Actuator `/loggers` does exactly this) or watch a config source. Cache the effective level per logger and invalidate on change if the lookup becomes hot.
:::

:::q[senior] Logging caused a production outage. How could that happen and how do you prevent it?
Synchronous file appender on a full or slow disk blocks request threads; huge stack traces in a tight retry loop saturate I/O; an unbounded async queue causes OOM; logging PII creates a compliance incident; a log4j-style lookup feature executes attacker input (Log4Shell). Prevent: async with bounded queue and drop policy, rate-limit repeated messages, never interpolate untrusted input into lookups, structured JSON logs with redaction, disk and drop-count alerts.
:::

:::q[senior] Turn this into a centralised logging system for 500 services.
Apps write JSON to stdout; a node agent (Fluent Bit / Vector / OpenTelemetry Collector) tails, enriches with pod metadata, and ships to Kafka for buffering; consumers index into Elasticsearch/OpenSearch or Loki (hot, 7–14 days) and archive to object storage (cold, months). Sampling for debug logs, trace id in every line to join with traces. See [Observability](#fund-observability).
:::

:::note Tested
Source: `code/lld/LoggerDemo.java`. Tests cover level inheritance, placeholder rendering, MDC, JSON escaping, and 8 threads logging 16,000 debug and 160 error lines through a 64-slot async queue: every error is written, and written + dropped debug lines equal the number sent.
:::
