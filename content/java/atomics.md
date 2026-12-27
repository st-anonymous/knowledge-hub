# Atomics, CAS and lock-free code

Compare-and-set is the primitive under `AtomicInteger`, `ConcurrentHashMap` and every lock. Interviewers ask how it works, when it beats a lock, and what the ABA problem is.

## Compare-and-set

`compareAndSet(expected, new)` writes only if the current value is still the expected one, as a single CPU instruction (`cmpxchg` on x86). If it returns false, someone else won: read again and retry.

```mermaid
flowchart LR
  R[Read current] --> C[Compute new value] --> S{"CAS(current, new)"}
  S -->|succeeded| D[Done]
  S -->|"failed: value changed"| R
```

| | Lock | CAS loop |
|---|---|---|
| Waiting | Thread parks | Thread retries and uses CPU |
| Low or medium contention | Fine | Faster |
| Very high contention | More stable | Many wasted retries |
| Protects | Any amount of state | One variable (or one reference) |
| If a thread stalls | Others wait | Others carry on |

**Lock-free** means that some thread always makes progress. **Wait-free** is stronger: every thread finishes in a bounded number of steps.

## The toolbox

| Class | Use |
|---|---|
| `AtomicInteger`, `AtomicLong`, `AtomicBoolean` | Counters you must read exactly, ids, one-time flags |
| `AtomicReference<V>` | Swap an immutable snapshot |
| `LongAdder`, `LongAccumulator` | Hot counters read rarely (metrics) |
| `AtomicStampedReference` | Reference plus version, against ABA |
| `VarHandle` | CAS on a plain field; the modern replacement for `Unsafe` |

`updateAndGet` and `accumulateAndGet` contain the retry loop for you. The function may run more than once, so it must have no side effects.

## Several fields at once

CAS covers one variable. To change several values together, put them in an immutable object and swap the reference.

```java
/** Several values that must change together: one immutable snapshot behind one reference. */
record Stats(long count, long max) {
    Stats add(long v) { return new Stats(count + 1, Math.max(max, v)); }
}
static final class StatsHolder {
    private final AtomicReference<Stats> ref = new AtomicReference<>(new Stats(0, Long.MIN_VALUE));
    void record(long v) { ref.updateAndGet(s -> s.add(v)); }      // may run more than once: keep it pure
    Stats read() { return ref.get(); }
}
```

Two separate atomics for `count` and `max` would let a reader see one updated and the other not.

## A lock-free stack

```java
/** Lock-free stack. Nodes are never reused, so garbage collection rules out the ABA problem here. */
static final class TreiberStack<T> {
    private record Node<T>(T value, Node<T> next) {}
    private final AtomicReference<Node<T>> top = new AtomicReference<>();
    void push(T value) {
        Node<T> cur;
        do { cur = top.get(); } while (!top.compareAndSet(cur, new Node<>(value, cur)));
    }
    Optional<T> pop() {
        Node<T> cur;
        do { cur = top.get(); if (cur == null) return Optional.empty(); }
        while (!top.compareAndSet(cur, cur.next()));
        return Optional.of(cur.value());
    }
}
```

Each operation prepares the new state privately, then publishes it with one CAS on `top`.

## The ABA problem

A thread reads A and is paused. Others change A to B and back to A. The CAS succeeds, although the world has changed. It matters when A is a **reused** node: its `next` pointer may no longer be what you read.

In Java, garbage collection prevents most cases, since an object cannot be reused while you hold a reference to it. You still need a version when you recycle nodes yourself, or when the value is a number with a meaning, such as a balance or a state code.

```java
static boolean stampedDetectsAba() {
    Integer a = 1, b = 2;
    AtomicStampedReference<Integer> ref = new AtomicStampedReference<>(a, 0);
    int seen = ref.getStamp();                                    // thread 1 reads A at version 0
    ref.compareAndSet(a, b, 0, 1);                                // thread 2: A to B
    ref.compareAndSet(b, a, 1, 2);                                // thread 2: B back to A
    return !ref.compareAndSet(a, b, seen, seen + 1);              // same value, different version: CAS fails
}
```

Database optimistic locking with a `version` column is the same idea ([PostgreSQL transactions](#pg-transactions)).

## LongAdder and contention

Many threads updating one `AtomicLong` fight over one cache line. `LongAdder` spreads increments over several padded cells and adds them up in `sum()`. Writes scale; the sum is not a snapshot while writes continue. So use it for metrics, and not for "stop at exactly 100", which needs a single CAS.

**False sharing** is the same cost by accident: two unrelated hot fields on one cache line (usually 64 bytes) slow each other down.

## VarHandle and access modes

```java
/** VarHandle: CAS on a plain field, without one AtomicInteger object per instance. */
static final class Task {
    private volatile int state;                                   // 0 new, 1 claimed
    private static final VarHandle STATE;
    static {
        try { STATE = MethodHandles.lookup().findVarHandle(Task.class, "state", int.class); }
        catch (ReflectiveOperationException e) { throw new ExceptionInInitializerError(e); }
    }
    boolean claim() { return STATE.compareAndSet(this, 0, 1); }
}
```

| Mode | Guarantee | Use |
|---|---|---|
| Plain | None between threads | Data confined to one thread, or guarded by a lock |
| Opaque | Reads eventually see writes; no ordering with other variables | Progress counters |
| Acquire / release | Writes before the release are visible after the acquire | One producer publishing to consumers |
| Volatile | Acquire/release plus one total order over all volatile accesses | The default when unsure |

Weaker modes matter mainly on ARM and only in library code. In an interview, name them and say you would use volatile unless a benchmark proved otherwise. To test low-level code, use [jcstress](https://github.com/openjdk/jcstress/), which runs the interleavings that a unit test almost never hits.

## ThreadLocal

The cheapest synchronisation is not sharing. `ThreadLocal` gives each thread its own value. The map lives in the thread, with weakly referenced keys but **strongly referenced values**. In a pool, threads live forever, so a value you do not remove is a leak, and the next request can see the previous user's data. Always call `remove()` in `finally`. For virtual threads, see [scoped values](#java-virtual-page).

## Quick check

:::q[mid] How does AtomicInteger.incrementAndGet work without a lock?
It performs an atomic read-modify-write in hardware. Conceptually it is a loop: read the value, CAS from `v` to `v + 1`, retry on failure. On x86 the JIT turns it into one `lock xadd` instruction. The field is volatile, so the result is visible to other threads.
:::

:::q[mid] AtomicLong or LongAdder?
`LongAdder` for counters that many threads write and that are read now and then, such as request metrics. `AtomicLong` when you need the exact value as part of the update: ids, limits, or a compare-and-set.
:::

:::q[senior] Explain the ABA problem and whether it affects Java.
A CAS checks only that the value is the same, not that nothing happened. If A became B and then A again, the CAS passes on an outdated assumption. In C++ this corrupts lock-free structures when memory is reused. In Java, the collector does not reuse an object that you still reference, so linked structures with new nodes are safe. It still applies to pooled nodes and to plain values. `AtomicStampedReference` or a version number fixes it.
:::

:::q[senior] Is lock-free code always faster?
No. Under heavy contention, retries waste CPU and cache lines bounce between cores, while a lock queues threads quietly. Lock-free code is also much harder to get right. Its real benefits are that a stalled thread cannot block others, and good performance at low to medium contention. Reduce sharing first, by striping or per-thread state; then use the concurrent classes from the JDK; write your own last.
:::

:::note Tested
The code on this page comes from `ConcurrencyToolsDemo.java` (Java 21) in the hub's `code/java` folder. Its `main` runs each class under contention.
:::

**Official references:** [jcstress](https://github.com/openjdk/jcstress/) and the [Java Language Specification, chapter 17](https://docs.oracle.com/javase/specs/jls/se25/html/).
