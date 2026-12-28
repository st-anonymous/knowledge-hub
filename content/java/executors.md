# Executors, CompletableFuture and virtual threads

Production Java concurrency is mostly about **thread pools you configured on purpose**, **async composition with timeouts and error handling**, and, since Java 21, **virtual threads** for blocking I/O. Interviewers probe pool sizing, queue choice and failure handling.

## ThreadPoolExecutor: how a task is placed

```mermaid
flowchart TD
  S[submit task] --> A{threads < core?}
  A -->|yes| N1[start a new core thread]
  A -->|no| B{queue accepts?}
  B -->|yes| Q[enqueue]
  B -->|no| C{threads < max?}
  C -->|yes| N2[start a non-core thread]
  C -->|no| R[rejection handler]
```

The surprise: **max threads are only used when the queue is full**. With an unbounded queue, the pool never grows past core size.

| Factory | Hidden choice | Risk |
|---|---|---|
| `newFixedThreadPool(n)` | Unbounded `LinkedBlockingQueue` | Queue grows without limit under overload → memory exhaustion, unbounded latency |
| `newCachedThreadPool()` | `SynchronousQueue`, max = `Integer.MAX_VALUE` | Thread explosion under load |
| `newSingleThreadExecutor()` | Unbounded queue | Same as fixed |
| `newVirtualThreadPerTaskExecutor()` | A new virtual thread per task | Unbounded concurrency against downstream resources |

For services, build the pool explicitly: bounded queue, named threads, a rejection policy you chose.

```java
static ThreadPoolExecutor boundedPool() {
    return new ThreadPoolExecutor(
        4, 8,                                         // core, max
        30, TimeUnit.SECONDS,                         // idle threads above core die after this
        new ArrayBlockingQueue<>(100),                // BOUNDED queue: max threads only grow once it is full
        r -> { Thread t = new Thread(r); t.setName("orders-" + t.threadId()); return t; },
        new ThreadPoolExecutor.CallerRunsPolicy());   // backpressure: the submitter runs the task itself
}
```

### Rejection policies

| Policy | Behaviour | Use when |
|---|---|---|
| `AbortPolicy` (default) | Throws `RejectedExecutionException` | Caller can handle failure (return 503) |
| `CallerRunsPolicy` | Submitting thread runs the task | Natural backpressure on producers |
| `DiscardPolicy` / `DiscardOldestPolicy` | Silently drop | Lossy work only (metrics samples) |

### Sizing

- **CPU-bound:** about the number of cores (N or N+1).
- **I/O-bound:** N × (1 + wait time / compute time); for example 8 cores, 90% waiting → about 80 threads. Measure, then tune.
- Separate pools per dependency (**bulkheads**) so one slow downstream can't consume every thread.
- Always `shutdown()` and `awaitTermination` on exit.

## CompletableFuture

| Method | Use |
|---|---|
| `supplyAsync(supplier, executor)` | Start async work; **pass an executor** for blocking work |
| `thenApply` | Transform the result (like `map`) |
| `thenCompose` | Chain another async call (like `flatMap`) |
| `thenCombine` | Combine two independent futures |
| `allOf` / `anyOf` | Wait for all / the first |
| `exceptionally`, `handle`, `whenComplete` | Recover, transform result or error, side effects |
| `orTimeout`, `completeOnTimeout` (Java 9+) | Bound the wait |
| `join` vs `get` | `join` throws unchecked `CompletionException`; `get` throws checked exceptions |

Fan out to several providers, tolerate failures and slow responders, and take the best answer:

```java
record Quote(String provider, int price) {}
static CompletableFuture<Quote> fetch(String provider, int price, long delayMs, ExecutorService io) {
    return CompletableFuture.supplyAsync(() -> {
        try { Thread.sleep(delayMs); } catch (InterruptedException e) { throw new CompletionException(e); }
        if (price < 0) throw new IllegalStateException(provider + " failed");
        return new Quote(provider, price);
    }, io);                                           // pass your own executor for blocking work
}
static Optional<Quote> bestQuote(ExecutorService io) {
    List<CompletableFuture<Optional<Quote>>> calls = List.of(
            fetch("fast", 120, 10, io), fetch("broken", -1, 10, io), fetch("slow", 90, 2_000, io))
        .stream()
        .map(f -> f.orTimeout(200, TimeUnit.MILLISECONDS)             // per-call timeout
                   .thenApply(Optional::of)
                   .exceptionally(ex -> Optional.empty()))            // one failure doesn't sink the rest
        .toList();
    return CompletableFuture.allOf(calls.toArray(CompletableFuture[]::new))
        .thenApply(v -> calls.stream().map(CompletableFuture::join).flatMap(Optional::stream)
                             .min(Comparator.comparingInt(Quote::price)))
        .join();
}
```

Pitfalls interviewers look for:

- **Blocking in the common pool:** async methods without an executor use `ForkJoinPool.commonPool()`, sized to cores − 1 and shared JVM-wide (parallel streams use it too). Blocking calls there starve everything.
- **Swallowed exceptions:** a failed future nobody joins or handles fails silently.
- **No timeouts:** one hung dependency holds the whole chain.
- **`orTimeout` doesn't cancel the underlying work;** the task keeps running in its executor.

## Virtual threads (Java 21)

Virtual threads are cheap user-mode threads scheduled by the JVM onto a few carrier (platform) threads. When one blocks on I/O, it unmounts and the carrier runs another.

- **Use for:** many concurrent blocking tasks (HTTP calls, JDBC, request-per-thread servers). Spring Boot 3.2+ enables them with `spring.threads.virtual.enabled=true`.
- **Not for:** CPU-bound work (no speedup), or pooling (create one per task; never pool virtual threads).
- **Limit concurrency with semaphores,** not pool sizes: 10,000 virtual threads can still overwhelm a database with 20 connections.
- **Pinning:** before JDK 24, blocking inside `synchronized` pinned the carrier thread; JEP 491 (JDK 24) removed that for monitors. Native calls can still pin.
- **ThreadLocals:** work but get expensive with millions of threads; scoped values are the replacement (finalised in JDK 25).
- **Structured concurrency** (`StructuredTaskScope`) treats a group of subtasks as one unit with shared cancellation; still a preview API as of JDK 25. See [virtual threads in depth](#java-virtual-page).

```java
static int virtualThreads() throws Exception {
    Semaphore dbPermits = new Semaphore(20);          // virtual threads are cheap; the database is not
    AtomicInteger done = new AtomicInteger();
    try (ExecutorService vt = Executors.newVirtualThreadPerTaskExecutor()) {
        for (int i = 0; i < 10_000; i++) {
            vt.submit(() -> {
                dbPermits.acquire();
                try { Thread.sleep(1); done.incrementAndGet(); } finally { dbPermits.release(); }
                return null;
            });
        }
    }                                                 // close() waits for all tasks
    return done.get();
}
```

## Quick check

:::q[mid] A service uses newFixedThreadPool(10) and memory keeps growing under load until it crashes. Why?
The fixed pool's `LinkedBlockingQueue` is unbounded. When tasks arrive faster than 10 threads can process them, the queue grows without limit, holding every pending task (and what it references) in memory, while latency climbs. Use a bounded queue with a rejection policy (abort to return 503, or caller-runs for backpressure) and size the pool from measurements.
:::

:::q[senior] thenApply vs thenCompose?
`thenApply` maps the result with a synchronous function, giving `CompletableFuture<U>`. If the function itself returns a future, `thenApply` gives a nested `CompletableFuture<CompletableFuture<U>>`; `thenCompose` flattens it, chaining the second async call after the first completes. Same distinction as `map` vs `flatMap`.
:::

:::q[senior] Should you move a Spring Boot service to virtual threads?
If it's I/O-bound with thread-per-request blocking (JDBC, REST clients) and thread-pool limits are the bottleneck, yes: throughput under concurrency improves with little code change. Before switching, cap concurrency against downstream resources (connection pools become the real limit), check libraries for long `synchronized` blocks around I/O on JDKs before 24 and for heavy ThreadLocal use, and load test. CPU-bound services gain nothing.
:::

:::note Tested
The code on this page comes from `JavaInternalsDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet, including the concurrency behaviour.
:::
