# Locks and synchronizers

[Concurrency for LLD](#lld-concurrency) tells you which tool to pick for a design round. This page explains how the tools work: explicit locks and conditions, read-write and stamped locks, the synchronizers, and AQS, the class underneath most of them.

## synchronized or ReentrantLock

| | `synchronized` | `ReentrantLock` |
|---|---|---|
| Release | Automatic, even on exceptions | You must `unlock()` in `finally` |
| Give up after a timeout | No | `tryLock(time, unit)` |
| Interruptible while waiting | No | `lockInterruptibly()` |
| Fairness | No | Optional, at a cost in throughput |
| Wait sets | One per object | Many `Condition`s |
| Virtual threads | Pinned the carrier before JDK 24 | Never pinned |

Default to `synchronized`; move to `ReentrantLock` when you need a feature from the right-hand column. Lock on a `private final` object, never on `this`, a `String` or a boxed number, because other code can lock those too.

```java
static boolean updateOrGiveUp(ReentrantLock lock, Runnable work, long millis) throws InterruptedException {
    if (!lock.tryLock(millis, TimeUnit.MILLISECONDS)) return false;   // return 503, retry later, or skip
    try { work.run(); return true; } finally { lock.unlock(); }
}
```

Lock **before** the `try`: if `lock()` is inside it and fails, `finally` calls `unlock()` on a lock you do not hold and throws `IllegalMonitorStateException`.

**Fairness:** a fair lock serves waiters in order. An unfair lock lets a running thread grab a lock that has just been released, which avoids a context switch and gives much higher throughput. Use fairness only when you have measured starvation.

## Conditions

```java
/** Two conditions on one lock: producers and consumers wait separately, so signal() wakes the right side. */
static final class BoundedBuffer<T> {
    private final Deque<T> items = new ArrayDeque<>();
    private final int capacity;
    private final ReentrantLock lock = new ReentrantLock();
    private final Condition notFull = lock.newCondition(), notEmpty = lock.newCondition();
    BoundedBuffer(int capacity) { this.capacity = capacity; }

    void put(T item) throws InterruptedException {
        lock.lockInterruptibly();
        try {
            while (items.size() == capacity) notFull.await();     // while, not if: re-check after waking
            items.addLast(item);
            notEmpty.signal();
        } finally { lock.unlock(); }                              // always in finally
    }
    T take() throws InterruptedException {
        lock.lockInterruptibly();
        try {
            while (items.isEmpty()) notEmpty.await();
            T item = items.removeFirst();
            notFull.signal();
            return item;
        } finally { lock.unlock(); }
    }
}
```

Three rules the code follows:

1. Wait in a **`while` loop**. A thread can wake without a signal, or another thread can take the item first.
2. Hold the lock when calling `await` or `signal`. `await` releases it while waiting and takes it back before returning.
3. With one wait set (`wait`/`notify`), `notify` may wake a producer when you meant a consumer, and everything stalls. Either use `notifyAll`, or separate conditions as here.

In production code, use `ArrayBlockingQueue`; this is roughly how it works inside.

## ReadWriteLock and StampedLock

A read-write lock lets many readers in, or one writer. It pays off only when reads are **long and frequent** and writes are rare. For short critical sections, the bookkeeping costs more than a plain lock.

- **Upgrading deadlocks:** taking the write lock while holding the read lock waits for yourself. Downgrading (write, then read, then release write) is allowed.
- An access-ordered LRU cache mutates on read, so a read lock is wrong there ([LRU cache](#lld-lru)).

`StampedLock` adds an **optimistic read**: no lock at all, just a version check afterwards.

```java
static final class Position {
    private final StampedLock sl = new StampedLock();
    private double x, y;
    void move(double dx, double dy) {
        long stamp = sl.writeLock();
        try { x += dx; y += dy; } finally { sl.unlockWrite(stamp); }
    }
    double distance() {
        long stamp = sl.tryOptimisticRead();                      // no lock taken, just a version number
        double cx = x, cy = y;                                    // copy to locals first
        if (!sl.validate(stamp)) {                                // a writer got in: fall back to a real read lock
            stamp = sl.readLock();
            try { cx = x; cy = y; } finally { sl.unlockRead(stamp); }
        }
        return Math.hypot(cx, cy);
    }
}
```

Copy fields into locals, then validate, and only then use them. `StampedLock` is **not reentrant** and has no conditions, so keep it inside small classes.

## Synchronizers

| Tool | Question it answers | Reusable |
|---|---|---|
| `CountDownLatch` | Have N events happened? | No |
| `CyclicBarrier` | Have all N threads reached this point? | Yes, round after round |
| `Phaser` | The same, with parties joining and leaving | Yes |
| `Semaphore` | Are fewer than N holders active? | Yes |
| `Exchanger` | Can two threads swap objects? | Yes |

```java
/** Release all threads at once, wait for all to finish: the shape of most concurrency tests. */
static void race(int threads, Runnable body) throws InterruptedException {
    CountDownLatch start = new CountDownLatch(1), done = new CountDownLatch(threads);
    for (int i = 0; i < threads; i++) Thread.ofPlatform().start(() -> {
        try { start.await(); body.run(); }
        catch (InterruptedException e) { Thread.currentThread().interrupt(); }
        finally { done.countDown(); }
    });
    start.countDown();
    if (!done.await(10, TimeUnit.SECONDS)) throw new IllegalStateException("stuck");
}
```

- `countDown()` belongs in `finally`. If a worker fails before it, `await()` waits forever, so always give `await` a timeout.
- A `Semaphore` has no owner: any thread can release, and releasing twice adds a permit. With one permit it is a mutex that is not reentrant.
- If one thread in a `CyclicBarrier` is interrupted or times out, all the others get `BrokenBarrierException`.

## AbstractQueuedSynchronizer (AQS)

`ReentrantLock`, `Semaphore`, `CountDownLatch` and `ReentrantReadWriteLock` are thin layers over AQS. It holds an `int state`, changed by CAS, and a FIFO queue of waiting threads.

| Class | Meaning of `state` |
|---|---|
| `ReentrantLock` | Hold count (0 = free) |
| `Semaphore` | Permits left |
| `CountDownLatch` | Count left |
| `ReentrantReadWriteLock` | High 16 bits readers, low 16 bits writer holds |

```mermaid
flowchart LR
  A["tryAcquire: CAS on state"] -->|success| R[Run]
  A -->|fail| Q["Join the queue, then park"]
  Q -->|"unparked by the previous holder"| A
  R --> U["release: change state, unpark the next"]
```

You supply only the rule for "may I pass?"; AQS supplies queueing, parking, timeouts and interruption:

```java
/** A one-shot gate on AbstractQueuedSynchronizer: state 0 = closed, 1 = open. AQS supplies the wait queue. */
static final class Gate {
    private static final class Sync extends AbstractQueuedSynchronizer {
        private static final long serialVersionUID = 1L;
        @Override protected int tryAcquireShared(int ignored) { return getState() == 1 ? 1 : -1; }
        @Override protected boolean tryReleaseShared(int ignored) { setState(1); return true; }
    }
    private final Sync sync = new Sync();
    void open() { sync.releaseShared(1); }
    void await() throws InterruptedException { sync.acquireSharedInterruptibly(1); }
}
```

## Liveness problems

| Problem | What happens | Fix |
|---|---|---|
| Deadlock | A cycle of threads, each waiting for the next | Global lock order, `tryLock` with a timeout, one lock per operation |
| Livelock | Threads keep reacting to each other and make no progress | Random back-off |
| Starvation | A thread never gets the lock or a pool slot | Fair lock, separate pools |
| Pool deadlock | Tasks wait for other tasks queued in the same full pool | Do not block on subtasks in the same pool |

To reduce contention, in order of payoff: do less inside the lock (no I/O), split one lock into several, use concurrent collections, and give each thread its own data and merge at the end.

## Quick check

:::q[mid] Why call `await()` in a loop?
Waking up does not prove the condition holds. There can be a spurious wakeup, another thread may have taken the item between the signal and re-acquiring the lock, or the signal may have been for a different condition. The loop checks again while holding the lock.
:::

:::q[mid] CountDownLatch or CyclicBarrier?
A latch counts **events** and cannot be reset: one thread waits for N workers to finish. A barrier counts **threads** that wait for each other, runs an optional action, and resets for the next round, as in a simulation that goes step by step.
:::

:::q[senior] How does ReentrantLock work internally?
It uses AQS. `lock()` tries to CAS `state` from 0 to 1 and records the owner. If the owner calls it again, the state goes up by one. If it fails, the thread joins a FIFO queue and parks. `unlock()` decrements the state, and at 0 it clears the owner and unparks the first waiter. An unfair lock lets a newcomer try the CAS before joining the queue; a fair one first checks whether others are waiting.
:::

:::q[senior] A ReadWriteLock made our cache slower. Why?
Readers still write shared memory: each one changes the reader count, so that cache line bounces between cores. If the critical section is a hash lookup, that costs more than the lookup. Use `ConcurrentHashMap`, whose reads take no lock, or publish an immutable snapshot through a volatile reference. Keep read-write locks for long reads.
:::

:::q[senior] Four pool threads each submit a subtask to the same pool and wait for it. What happens?
If the pool has four threads, all of them are waiting, so the subtasks never start: a deadlock that a thread dump does not report as one, because no lock cycle exists. Use a separate pool, compose with `CompletableFuture` instead of blocking, use a `ForkJoinPool` with `join`, or run on virtual threads.
:::

:::note Tested
The code on this page comes from `ConcurrencyToolsDemo.java` (Java 21) in the hub's `code/java` folder. Its `main` runs each class under contention.
:::

**Official references:** [Java Language Specification, chapter 17](https://docs.oracle.com/javase/specs/jls/se25/html/) and the [Java Core Libraries guide](https://docs.oracle.com/en/java/javase/25/core/index.html).
