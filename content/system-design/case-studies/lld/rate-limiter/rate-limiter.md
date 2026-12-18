# Rate limiter (LLD)

The LLD version focuses on clean abstractions for several algorithms, per-client limits, thread safety and testability. The distributed version (Redis, gateways) is covered in [rate limiting](#fund-rate-limiting).

## Requirements

- Limit requests per client (user id, API key or IP) according to a rule: N permits per window.
- Different tiers (free, pro) have different rules; rules are configurable.
- Pluggable algorithms: token bucket, sliding window log, sliding window counter.
- Thread safe; `tryAcquire()` is non-blocking and fast.
- Testable without sleeping: time must be injectable.

## Design

```mermaid
classDiagram
  class RateLimiter {
    <<interface>>
    +tryAcquire() boolean
  }
  class TokenBucket
  class SlidingWindowLog
  class SlidingWindowCounter
  class RateLimiterService {
    -ConcurrentHashMap limiters
    -Map~String,Rule~ rulesByTier
    -factory
    +allow(clientId, tier) boolean
  }
  class Clock {
    <<interface>>
    +nanos() long
  }
  class Rule {
    +permits int
    +windowMillis long
  }
  RateLimiter <|.. TokenBucket
  RateLimiter <|.. SlidingWindowLog
  RateLimiter <|.. SlidingWindowCounter
  RateLimiterService --> RateLimiter : one per client
  TokenBucket --> Clock
  RateLimiterService --> Rule
```

Key decisions:

- **Strategy** for the algorithm, chosen by a **factory** function (`TokenBucket::new`), so the service never names a concrete class.
- **One limiter object per client**, created lazily with `ConcurrentHashMap.computeIfAbsent`, which guarantees a single instance per key even under races.
- **Clock interface** so tests advance time manually instead of sleeping. This is the detail interviewers remember.
- `synchronized` per limiter: contention is only between requests of the **same** client, so a simple monitor is fine.

## Code

```java
/** Injectable time source so tests are deterministic. */
interface Clock { long nanos(); }
static final class ManualClock implements Clock {
    private long now;
    public long nanos() { return now; }
    void advanceMillis(long ms) { now += ms * 1_000_000L; }
}
```

```java
interface RateLimiter { boolean tryAcquire(); }

record Rule(int permits, long windowMillis) {}
```

```java
/** Capacity = burst size; refills continuously. Lazy refill: no timer threads. */
static final class TokenBucket implements RateLimiter {
    private final double capacity, refillPerNano;
    private final Clock clock;
    private double tokens;
    private long last;
    TokenBucket(Rule rule, Clock clock) {
        this.capacity = rule.permits();
        this.refillPerNano = rule.permits() / (rule.windowMillis() * 1_000_000.0);
        this.clock = clock; this.tokens = capacity; this.last = clock.nanos();
    }
    public synchronized boolean tryAcquire() {
        long now = clock.nanos();
        tokens = Math.min(capacity, tokens + (now - last) * refillPerNano);
        last = now;
        if (tokens >= 1) { tokens -= 1; return true; }
        return false;
    }
}
```

```java
/** Exact: keeps a timestamp per accepted request. Memory O(permits) per key. */
static final class SlidingWindowLog implements RateLimiter {
    private final Rule rule; private final Clock clock;
    private final ArrayDeque<Long> log = new ArrayDeque<>();
    SlidingWindowLog(Rule rule, Clock clock) { this.rule = rule; this.clock = clock; }
    public synchronized boolean tryAcquire() {
        long now = clock.nanos(), windowStart = now - rule.windowMillis() * 1_000_000L;
        while (!log.isEmpty() && log.peekFirst() <= windowStart) log.pollFirst();
        if (log.size() < rule.permits()) { log.addLast(now); return true; }
        return false;
    }
}
```

```java
/** Approximate: weights the previous fixed window by how much of it still overlaps. O(1) memory. */
static final class SlidingWindowCounter implements RateLimiter {
    private final Rule rule; private final Clock clock;
    private long windowId = Long.MIN_VALUE; private int current, previous;
    SlidingWindowCounter(Rule rule, Clock clock) { this.rule = rule; this.clock = clock; }
    public synchronized boolean tryAcquire() {
        long w = rule.windowMillis() * 1_000_000L, now = clock.nanos(), id = now / w;
        if (id != windowId) {
            previous = (id == windowId + 1) ? current : 0;
            current = 0; windowId = id;
        }
        double elapsed = (double) (now % w) / w;
        double estimate = previous * (1 - elapsed) + current;
        if (estimate < rule.permits()) { current++; return true; }
        return false;
    }
}
```

```java
/** One limiter per client key, created lazily and atomically. Strategy chosen by a factory. */
static final class RateLimiterService {
    private final ConcurrentHashMap<String, RateLimiter> limiters = new ConcurrentHashMap<>();
    private final Map<String, Rule> rulesByTier;
    private final java.util.function.BiFunction<Rule, Clock, RateLimiter> factory;
    private final Clock clock;
    RateLimiterService(Map<String, Rule> rulesByTier, java.util.function.BiFunction<Rule, Clock, RateLimiter> factory, Clock clock) {
        this.rulesByTier = rulesByTier; this.factory = factory; this.clock = clock;
    }
    boolean allow(String clientId, String tier) {
        Rule rule = rulesByTier.getOrDefault(tier, rulesByTier.get("free"));
        return limiters.computeIfAbsent(clientId + "|" + tier, k -> factory.apply(rule, clock)).tryAcquire();
    }
}
```

## Algorithm comparison

| Algorithm | Memory per client | Accuracy | Bursts |
|---|---|---|---|
| Token bucket | 2 numbers | Exact for its model | Allows bursts up to capacity |
| Sliding window log | One timestamp per permit | Exact | No bursts beyond the limit |
| Sliding window counter | 3 numbers | Approximate (assumes even spread in previous window) | Smooth |
| Fixed window | 2 numbers | Up to 2x at boundaries | Edge bursts |

## Testing it

The demo verifies bursts and refill for each algorithm with a manual clock, the token bucket's partial refill (200 ms at 5/s gives exactly one token), the sliding counter's weighting, and a contention test: 16 threads making 16,000 calls for one client with 100 permits get **exactly 100** through.

## Follow-up questions

:::q[mid] What's wrong with this registry if there are millions of clients?
Limiters are never removed, so memory grows without bound. Evict idle limiters: store last-access time and sweep periodically, or use a bounded cache with expire-after-access (Caffeine) as the registry. A full bucket that is evicted and recreated behaves identically, so eviction is safe for token buckets.
:::

:::q[mid] How would you support blocking acquire with a timeout?
Compute how long until the next token is available (`(1 - tokens) / refillRate`), and if it's within the timeout, reserve the token (allow `tokens` to go negative) and sleep for that duration outside the lock. Guava's `RateLimiter` works this way: it reserves future permits and makes the caller wait.
:::

:::q[senior] Why does the contention test use a frozen clock?
With a real clock, tokens refill during the test, so the number of allowed requests depends on timing and the test becomes flaky. Freezing time isolates what we want to verify: that concurrent `tryAcquire` calls never over-admit. Injectable time is a general technique for testing anything time-based.
:::

:::q[senior] How would you move this to a cluster of API servers?
Keep the `RateLimiter` interface; add a `RedisTokenBucket` implementation whose `tryAcquire` runs a Lua script atomically in Redis (keyed by client), so all servers share state. Add a local fallback limiter and a fail-open or fail-closed policy for Redis outages, and optionally a small local pre-check to absorb very hot clients. The service and its callers don't change.
:::

:::note Tested
The code on this page comes from one runnable file, `RateLimiterDemo.java` (Java 21), kept with its tests in the hub's `code/lld` folder. Compiled with `javac -Xlint:all` and run with assertions on.
:::
