import java.time.Instant;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicLong;

public class LoggerDemo {

    // ==== model
    enum Level { TRACE, DEBUG, INFO, WARN, ERROR }
    record LogEvent(Instant time, Level level, String logger, String thread, String message, Map<String, String> context) {}

    interface Formatter { String format(LogEvent e); }
    interface Appender { void append(LogEvent e); default void flush() {} }
    // ==== formatters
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
    // ==== appenders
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
    // ==== logger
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
    // ==== end

    public static void main(String[] args) throws Exception {
        LoggerContext ctx = new LoggerContext(Level.INFO);
        MemoryAppender mem = new MemoryAppender(new JsonFormatter());
        ctx.addAppender(mem);
        ctx.setLevel("com.shop.payments", Level.DEBUG);
        Logger pay = ctx.get("com.shop.payments.Charge"), cart = ctx.get("com.shop.cart");
        pay.debug("charging {} for {}", "u1", 500);
        cart.debug("hidden");
        Logger.mdcPut("requestId", "r-42");
        cart.info("added \"{}\"", "book");
        Logger.mdcClear();
        check(mem.lines.size() == 2, "level inheritance filters cart debug: " + mem.lines);
        check(mem.lines.get(0).contains("\"msg\":\"charging u1 for 500\""), "placeholders");
        check(mem.lines.get(1).contains("\"requestId\":\"r-42\"") && mem.lines.get(1).contains("added \\\"book\\\""), "mdc and escaping");

        // Async: many threads, small queue; errors are never dropped
        MemoryAppender sink = new MemoryAppender(new PatternFormatter());
        LoggerContext ctx2 = new LoggerContext(Level.DEBUG);
        AsyncAppender async = new AsyncAppender(sink, 64);
        ctx2.addAppender(async);
        Logger l = ctx2.get("load");
        ExecutorService pool = Executors.newFixedThreadPool(8);
        for (int t = 0; t < 8; t++) pool.submit(() -> {
            for (int i = 0; i < 2000; i++) { l.debug("d{}", i); if (i % 100 == 0) l.error("e{}", i); }
        });
        pool.shutdown(); pool.awaitTermination(10, TimeUnit.SECONDS);
        async.close();
        long errors = sink.lines.stream().filter(s -> s.contains(" ERROR ")).count();
        check(errors == 8 * 20, "every ERROR written: " + errors);
        long debugs = sink.lines.size() - errors;
        check(debugs + async.dropped.get() == 8 * 2000, "debug written + dropped = sent");
        System.out.println("Logger: all tests passed (dropped " + async.dropped.get() + " debug lines under load)");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
