# Concurrency for LLD

Every LLD prompt has a concurrency question hiding in it: two gates and one spot, two users and one seat, two withdrawals and one balance. Seniors find the shared mutable state, name the invariant, and pick the lightest tool that protects it.

## The method

1. **List shared mutable state:** maps of spots or seats, counters, balances, queues.
2. **Write the invariant:** "a seat has at most one holder", "balance never goes below zero".
3. **Find every check-then-act or read-modify-write** on that state; each is a race.
4. **Make each one atomic** with the lightest tool that works (table below).
5. **Keep slow work outside locks:** payments, I/O, notifications.

## Choosing the tool

| Situation | Tool | Why |
|---|---|---|
| Claim a key once (seat, username) | `ConcurrentHashMap.putIfAbsent` / `computeIfAbsent` | Atomic per key, no global lock |
| Counter under heavy contention | `LongAdder` | Striped cells, sums on read |
| Single value with a condition | `AtomicLong` / `AtomicReference` + CAS loop | Lock-free, retries on conflict |
| Several fields changed together | `synchronized` or `ReentrantLock` | Simple, correct; keep the critical section small |
| Need tryLock, timeouts, fairness, conditions | `ReentrantLock` | More control than `synchronized` |
| Mostly reads of a large structure | `ReadWriteLock` or `StampedLock` (optimistic reads) | Only if reads truly don't mutate (not LRU!) |
| Hand work between threads | `BlockingQueue` (bounded) | Backpressure built in |
| Many listeners, rare changes | `CopyOnWriteArrayList` | Lock-free iteration |
| Pool of identical resources | `Semaphore` | Counts permits |
| Wait for N tasks | `CountDownLatch`, `CompletableFuture.allOf` | Coordination |

## Check-then-act

```java
static final class SeatMap {
    private final ConcurrentHashMap<String, String> holder = new ConcurrentHashMap<>();
    // BROKEN: two threads can both see the seat free, then both book it
    boolean bookBroken(String seat, String user) {
        if (!holder.containsKey(seat)) { holder.put(seat, user); return true; }
        return false;
    }
    // CORRECT: one atomic operation decides the winner
    boolean book(String seat, String user) { return holder.putIfAbsent(seat, user) == null; }
}
```

## Atomic updates per key

```java
static final class WordCounter {
    private final ConcurrentHashMap<String, LongAdder> counts = new ConcurrentHashMap<>();
    void add(String w) { counts.computeIfAbsent(w, k -> new LongAdder()).increment(); } // LongAdder: low contention counter
    long get(String w) { LongAdder a = counts.get(w); return a == null ? 0 : a.sum(); }
}
```

## Compare-and-set

```java
static final class Account {
    private final AtomicLong balance;
    Account(long initial) { balance = new AtomicLong(initial); }
    boolean withdraw(long amount) {
        while (true) {                                        // optimistic retry loop
            long cur = balance.get();
            if (cur < amount) return false;
            if (balance.compareAndSet(cur, cur - amount)) return true;
        }
    }
    long balance() { return balance.get(); }
}
```

## Deadlock: lock ordering

Deadlock needs four conditions: mutual exclusion, hold and wait, no preemption, circular wait. Breaking **circular wait** by always acquiring locks in a global order (by id) is the standard fix. Alternatives: `tryLock` with timeout and back-off, or redesign so one operation needs only one lock.

```java
static final class Transfer {
    static final class Acct { final int id; long bal; final ReentrantLock lock = new ReentrantLock(); Acct(int id, long b) { this.id = id; bal = b; } }
    /** Always lock the lower id first: no cycle of waits, so no deadlock. */
    static boolean transfer(Acct from, Acct to, long amt) {
        Acct first = from.id < to.id ? from : to, second = first == from ? to : from;
        first.lock.lock();
        try {
            second.lock.lock();
            try {
                if (from.bal < amt) return false;
                from.bal -= amt; to.bal += amt; return true;
            } finally { second.lock.unlock(); }
        } finally { first.lock.unlock(); }
    }
}
```

## Producer-consumer with backpressure

A bounded queue blocks producers when consumers fall behind, which is usually what you want. Virtual threads (Java 21) make one-thread-per-task cheap for blocking I/O; they don't make CPU-bound work faster, and pinning (blocking while holding a `synchronized` monitor) was a known pitfall before JDK 24.

```java
static int producerConsumer() throws InterruptedException {
    BlockingQueue<Integer> q = new ArrayBlockingQueue<>(100);  // bounded = backpressure
    AtomicInteger consumed = new AtomicInteger();
    Thread consumer = Thread.ofVirtual().start(() -> {
        try {
            while (true) { int x = q.take(); if (x < 0) break; consumed.incrementAndGet(); } // poison pill ends it
        } catch (InterruptedException e) { Thread.currentThread().interrupt(); }
    });
    for (int i = 0; i < 1000; i++) q.put(i);                  // blocks when full
    q.put(-1);
    consumer.join();
    return consumed.get();
}
```

## Singleton, if you must

Prefer dependency injection. If asked for a thread-safe lazy singleton, the holder idiom is simpler than double-checked locking (which needs `volatile` to be correct). An `enum` singleton is also safe against serialization and reflection.

```java
static final class Config {
    private Config() {}
    private static final class Holder { static final Config INSTANCE = new Config(); } // class init is thread safe and lazy
    static Config get() { return Holder.INSTANCE; }
}
```

## When the state lives in a database

In a real service the "lock" is usually the database: a conditional update (`UPDATE seats SET holder = ? WHERE id = ? AND holder IS NULL`), a unique constraint, `SELECT ... FOR UPDATE SKIP LOCKED` for work queues, or optimistic locking with a version column. In-process locks don't help once you run more than one instance. See [parking lot concurrency](#parking-concurrency).

## Quick check

:::q[mid] Is ConcurrentHashMap enough to make a booking system thread safe?
Only if each operation is a single atomic map call. `containsKey` followed by `put` is still a race, even on a ConcurrentHashMap. Use `putIfAbsent`, `compute` or `computeIfAbsent`, or a lock around multi-step logic. And once there are multiple service instances, the atomicity must move to the database or a distributed store.
:::

:::q[mid] synchronized vs ReentrantLock?
Both give mutual exclusion and memory visibility. `synchronized` is simpler and released automatically. `ReentrantLock` adds `tryLock` (with timeout), interruptible locking, fairness, and multiple `Condition`s. Use `synchronized` by default; switch when you need those features.
:::

:::q[senior] How do you test concurrent code in an interview setting?
Hammer the shared object from many threads with an executor, using a start latch so they begin together, then assert the invariant (one winner, conserved total, no exceptions). Freeze time with an injectable clock where timing matters. Mention tools beyond that: jcstress for low-level races, and thread dumps to diagnose deadlocks.
:::

:::note Tested
Every snippet comes from `ConcurrencyDemo.java` in the hub's `code/lld` folder. Its `main` checks each one under contention: exactly one booking, exact counts, no overdraft, money conserved with no deadlock, and all queued items consumed.
:::
