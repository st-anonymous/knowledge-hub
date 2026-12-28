# Java memory model and threads

Concurrency bugs in Java are mostly **visibility** and **ordering** bugs, not just races on counters. The Java memory model (JMM) defines when a write by one thread is guaranteed to be seen by another: the **happens-before** relation. Seniors explain bugs and fixes in those terms.

## Why it matters

Compilers, the JIT and CPUs reorder instructions and cache values in registers and store buffers. Without a happens-before edge, another thread may see a write late, never, or out of order relative to other writes.

## Happens-before rules

| Rule | Edge |
|---|---|
| Program order | Each action happens-before later actions in the same thread |
| Monitor lock | Unlocking a monitor happens-before every later lock of the same monitor |
| Volatile | A write to a volatile field happens-before every later read of that field |
| Thread start | `t.start()` happens-before anything in `t` |
| Thread join | Everything in `t` happens-before `t.join()` returns |
| Final fields | A correctly constructed object's final fields are visible to any thread that sees the reference |
| Transitivity | A hb B and B hb C implies A hb C |
| `java.util.concurrent` | e.g. putting into a `BlockingQueue` happens-before taking it out; `Future.get` sees the task's writes |

A **data race** is two accesses to the same variable from different threads, at least one a write, not ordered by happens-before. Programs free of data races behave as if sequentially consistent.

## volatile: visibility, not atomicity

```java
static final class Worker implements Runnable {
    private volatile boolean running = true;          // without volatile the loop may never see the update
    private final AtomicLong iterations = new AtomicLong();
    public void run() { while (running) iterations.incrementAndGet(); }
    void stop() { running = false; }
}
```

- `volatile` guarantees visibility and prevents reordering across the access.
- `count++` on a volatile is still a race (read, add, write). Use `AtomicInteger` or `LongAdder`.
- Use volatile for flags, published references and single-writer values.

## synchronized

- Mutual exclusion **and** visibility: everything a thread did before releasing the lock is visible to the next thread that acquires it.
- Reentrant; the lock is the object's monitor (or the `Class` for static methods).
- JVM optimisations: biased locking was removed (JDK 15 deprecation, later removed); thin locks use CAS and inflate to OS-backed monitors under contention.

### Inside, before or after the block

Take a `set()` that does `count++` and assigns `obj`, where `obj` is always read and written under `synchronized(this)`. `obj` is safe wherever `count++` goes; `count` is not:

| `count++` placed | Atomic across threads | Visible to a thread that later locks `this` |
|---|---|---|
| Inside the block | Yes | Yes |
| Before the block | No, updates can be lost | Yes: program order to the unlock, then the monitor rule |
| After the block | No, updates can be lost | Not guaranteed: it follows the unlock, so this release doesn't publish it |

- The JVM may move ordinary accesses **into** a synchronized block but not **out** of it ("roach motel" ordering). It may therefore turn the last two into the first, but never rely on it.
- Visibility needs the **same lock** on both sides. A reader that takes no lock, or a different one, gets no guarantee even when the write is inside the block.

## Safe publication and double-checked locking

An object reference published without a happens-before edge can be seen **before its constructor's writes**. That's why double-checked locking needs `volatile`:

```java
static final class Lazy {
    private static volatile Lazy instance;            // volatile is required: prevents publishing a half-built object
    private final Map<String, String> config;
    private Lazy() { config = Map.of("mode", "prod"); }
    static Lazy get() {
        Lazy local = instance;
        if (local == null) {
            synchronized (Lazy.class) {
                local = instance;
                if (local == null) instance = local = new Lazy();
            }
        }
        return local;
    }
}
```

Safe publication options: a `final` field, a `volatile` field, a lock, a static initializer (the holder idiom), or a concurrent collection.

## Thread lifecycle and interruption

- States: NEW, RUNNABLE, BLOCKED (waiting for a monitor), WAITING / TIMED_WAITING (`wait`, `join`, `park`, `sleep`), TERMINATED.
- **Interruption is cooperative:** `interrupt()` sets a flag; blocking methods throw `InterruptedException` and clear it. Either propagate the exception or restore the flag with `Thread.currentThread().interrupt()`; never swallow it.
- `wait`/`notify` must be called holding the monitor, inside a `while` loop on the condition (spurious wakeups). Prefer `java.util.concurrent` utilities.

## Performance-level details seniors mention

- **False sharing:** two hot fields on the same 64-byte cache line ping-pong between cores. `LongAdder` pads its cells; `@jdk.internal.vm.annotation.Contended` exists internally.
- **Lock contention** shows up as BLOCKED threads in thread dumps (`jstack`, JFR). Shrink critical sections, stripe locks, or go lock-free.
- **Deadlock detection:** thread dumps report Java-level deadlocks; prevent with lock ordering or `tryLock` timeouts (see [concurrency for LLD](#lld-concurrency)).

Next: how [locks and synchronizers](#java-locks-page) and [atomics](#java-atomics-page) are built on these rules.

## Quick check

:::q[mid] A background thread loops on `while (!stopped)` and never stops after another thread sets `stopped = true`. Why?
`stopped` isn't volatile and isn't accessed under a lock, so there's no happens-before edge. The JIT may hoist the read out of the loop and spin on a cached value forever. Make it `volatile` (or an `AtomicBoolean`), or use interruption.
:::

:::q[mid] A setter does `count++` just before its `synchronized(this)` block instead of inside it. What breaks?
Atomicity, not visibility. Two threads can both read 5 and both write 6, losing an update. The write is still visible to any thread that later acquires the same lock, because it precedes the unlock in program order. Move it after the block and that visibility guarantee goes too. Put it inside the block, or use `AtomicLong` or `LongAdder` if only the counter matters.
:::

:::q[senior] Why is double-checked locking broken without volatile?
`instance = new Lazy()` is several steps: allocate, run the constructor, assign the reference. Without volatile these may be reordered so the reference is assigned before the constructor's writes are visible. A second thread passes the unsynchronized null check, sees a non-null reference and uses a partially constructed object. Volatile adds the happens-before edge from the write of the reference to the read.
:::

:::q[senior] Is reading a long or double field atomic?
Not guaranteed for non-volatile `long` and `double`: the JLS allows a 64-bit write to be split into two 32-bit writes, so a reader can see half of each. Declaring them volatile makes reads and writes atomic. On 64-bit JVMs it's atomic in practice, but the spec doesn't promise it.
:::

:::note Tested
The code on this page comes from `JavaInternalsDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet, including the concurrency behaviour.
:::
