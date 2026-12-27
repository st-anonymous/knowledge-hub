# Virtual threads, scoped values and structured concurrency

[Executors](#java-executors-page) introduces virtual threads. This page goes further: how they are scheduled, what changes in a real service when you switch them on, and the two APIs built around them.

## How they work

```mermaid
flowchart LR
  subgraph V["Virtual threads: many, stacks on the heap"]
    v1[vt 1: running]
    v2[vt 2: waiting for I/O]
    v3[vt 3: ready]
  end
  subgraph C["Carrier threads: about one per core"]
    c1[carrier 1]
    c2[carrier 2]
  end
  v1 --- c1
  v3 -.->|mounted next| c2
  v2 -.->|"unmounted: uses no OS thread"| H[Heap]
```

- The scheduler is a dedicated `ForkJoinPool` in FIFO mode, with as many carriers as processors (`-Djdk.virtualThreadScheduler.parallelism`). It is not the common pool.
- When a virtual thread blocks in a JDK call that supports it (sockets, locks, `sleep`, queues), its stack is copied to the heap and the carrier picks up another one.
- Scheduling is **not time-sliced**: a virtual thread keeps its carrier until it blocks or ends. A few CPU-heavy tasks can hold up all the others.
- Virtual threads are always daemon threads. The JVM will not wait for them unless you do.

**Little's law explains the benefit:** concurrency = throughput × latency. At 2,000 requests per second and 500 ms each, you need 1,000 requests in progress. With 200 platform threads you top out at 400 per second, while the CPU is idle. Virtual threads remove that limit; they do not make a single request faster.

## Fan-out in plain blocking code

```java
/** Fan out blocking calls on virtual threads. The caller gets every result, or the first failure in list order. */
static <T> List<T> fetchAll(List<Callable<T>> calls) throws InterruptedException, ExecutionException {
    try (ExecutorService vt = Executors.newVirtualThreadPerTaskExecutor()) {
        List<Future<T>> futures = calls.stream().map(vt::submit).toList();
        List<T> out = new ArrayList<>();
        try { for (Future<T> f : futures) out.add(f.get()); }
        catch (ExecutionException e) { futures.forEach(f -> f.cancel(true)); throw e; }
        return out;
    }
}
```

500 calls of 50 ms finish in well under a second, with no callbacks. Two weaknesses remain. Results are checked in list order, so a failure in the last call is noticed late, and cancellation is written by hand. Structured concurrency solves both.

## What to check before you turn them on

| Check | Why |
|---|---|
| Downstream limits | The thread pool used to protect your database by accident. Now 5,000 threads wait for 20 connections. Add a `Semaphore` or bulkhead, and a connection timeout |
| Pinning | Before JDK 24, blocking inside `synchronized` held the carrier. From JDK 24 (JEP 491) only native frames and a few rare cases do |
| `ThreadLocal` caches | A cached buffer per thread becomes a buffer per request. Use an immutable object or a real pool |
| CPU-bound endpoints | Keep them on a fixed platform pool |
| Thread dumps | `jcmd <pid> Thread.dump_to_file -format=json file` includes virtual threads; `jstack` does not list them usefully |
| Monitoring | "Active threads" loses its meaning. Watch requests in progress and pool wait time |

To find pinning, record JFR and look for `jdk.VirtualThreadPinned`: it is on by default, with a 20 ms threshold. JDK 24 removed the older `-Djdk.tracePinnedThreads` option.

Do not pool virtual threads. A pool exists to reuse something expensive, and they are not. To limit concurrency, use a semaphore.

## Scoped values (final in JDK 25)

A `ThreadLocal` can be changed by anyone, lives until someone removes it, and is copied to child threads if inheritable. A `ScopedValue` is bound for one call, cannot be changed inside it, and disappears by itself.

```java
static final ScopedValue<String> REQUEST_ID = ScopedValue.newInstance();

static String handle(String id) {
    return ScopedValue.where(REQUEST_ID, id).call(() -> audit("saved"));   // bound only inside this call
}
static String audit(String event) { return REQUEST_ID.get() + ": " + event; }   // no parameter threading
```

| | `ThreadLocal` | `ScopedValue` |
|---|---|---|
| Lifetime | Until `remove()` | The bound call |
| Mutable | Yes | No, but can be rebound for a nested call |
| Children | Copied, if inheritable | Shared with subtasks of a structured scope at no copy cost |
| Use for | Per-thread caches, legacy frameworks | Request id, user, tenant |

## Structured concurrency (preview)

The idea: subtasks belong to a block of code. They start in it, and none can outlive it.

```java
record Page(String user, String orders) {}

static Page load(Callable<String> user, Callable<String> orders) throws InterruptedException {
    try (var scope = StructuredTaskScope.open()) {        // default policy: any failure cancels the others
        var u = scope.fork(user);
        var o = scope.fork(orders);
        scope.join();                                     // throws if a subtask failed
        return new Page(u.get(), o.get());
    }                                                     // no subtask can outlive this block
}
```

- If one subtask fails, the other is cancelled and `join()` throws.
- If the caller is interrupted, all subtasks are cancelled.
- A thread dump shows which task is the parent of which.

| Joiner | Policy |
|---|---|
| `open()` with no joiner, or `awaitAllSuccessfulOrThrow()` | All must succeed |
| `allSuccessfulOrThrow()` | The same, and gives you the results together |
| `anySuccessfulResultOrThrow()` | First success wins and the rest are cancelled (hedged requests) |
| `awaitAll()` | Wait for everything and inspect each result |

:::warn Still changing
It is in its fifth preview in JDK 25, sixth in 26 and seventh in 27 (JEP 533), so it needs `--enable-preview`. Names and exceptions move between releases: `join()` throws `StructuredTaskScope.FailedException` in 25, and `ExecutionException` in 27. `anySuccessfulResultOrThrow` is called `anySuccessfulOrThrow` in newer previews. Know the idea for interviews, and do not build production code on it yet.
:::

## Virtual threads or reactive?

| | Virtual threads | Reactive (WebFlux, Reactor) |
|---|---|---|
| Code | Ordinary, blocking | Operators and callbacks |
| Stack traces and debugging | Normal | Hard |
| JDBC and other blocking libraries | Work | Need R2DBC or a separate pool |
| Streaming with backpressure | You build it with bounded queues | Built in |
| Good default for | Request-response services | Streaming, gateways, existing reactive code |

## Quick check

:::q[mid] Do virtual threads make an application faster?
They raise **throughput** when requests spend most of their time waiting and the number of platform threads is the limit. Latency for a single request does not improve, and CPU-bound work gains nothing, because there are still only as many carriers as cores.
:::

:::q[mid] Why should you not pool virtual threads?
Pools exist to reuse costly threads and to limit how many there are. Virtual threads are cheap to create, so reuse gains nothing and brings back stale `ThreadLocal` data. To limit concurrency, use a semaphore around the scarce resource. Create one virtual thread per task.
:::

:::q[senior] You enabled virtual threads and the service started timing out on database connections. Explain.
The old pool of 200 threads capped the number of requests competing for connections. Now every request gets a thread, so thousands wait for the same 20 connections and most time out. The real limit was always the database. Limit concurrency before the pool with a semaphore, shed load early with 429 or 503, keep transactions short, and never hold a connection during a remote call. Making the pool much bigger usually just moves the queue into the database.
:::

:::q[senior] What does structured concurrency give you that CompletableFuture does not?
A clear owner. With `CompletableFuture`, if one call fails, the others keep running, cancelling does not interrupt the work, and forgotten futures leak. A task scope ties subtasks to a code block: failure or interruption cancels siblings, the block cannot exit while any are running, and errors and thread dumps keep the parent-child relation. The code also reads top to bottom.
:::

:::note Tested
The fan-out example comes from `ConcurrencyToolsDemo.java` (Java 21). The scoped value and structured concurrency examples come from `StructuredDemo.java`, run on JDK 25 with `--enable-preview`.
:::

**Official references:** [Virtual threads guide](https://docs.oracle.com/en/java/javase/25/core/virtual-threads.html), [Structured concurrency guide](https://docs.oracle.com/en/java/javase/25/core/structured-concurrency.html) and [JEP 505](https://openjdk.org/jeps/505).
