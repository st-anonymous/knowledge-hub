import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Supplier;

public class RateLimiterDemo {

    // ==== clock
    /** Injectable time source so tests are deterministic. */
    interface Clock { long nanos(); }
    static final class ManualClock implements Clock {
        private long now;
        public long nanos() { return now; }
        void advanceMillis(long ms) { now += ms * 1_000_000L; }
    }
    // ==== interface
    interface RateLimiter { boolean tryAcquire(); }

    record Rule(int permits, long windowMillis) {}
    // ==== token-bucket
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
    // ==== sliding-log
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
    // ==== sliding-counter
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
    // ==== registry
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
    // ==== end

    public static void main(String[] args) throws Exception {
        Rule fivePerSec = new Rule(5, 1000);
        for (Supplier<Object[]> mk : List.<Supplier<Object[]>>of(
                () -> { ManualClock c = new ManualClock(); return new Object[]{new TokenBucket(fivePerSec, c), c}; },
                () -> { ManualClock c = new ManualClock(); return new Object[]{new SlidingWindowLog(fivePerSec, c), c}; })) {
            Object[] o = mk.get(); RateLimiter rl = (RateLimiter) o[0]; ManualClock c = (ManualClock) o[1];
            int ok = 0; for (int i = 0; i < 10; i++) if (rl.tryAcquire()) ok++;
            check(ok == 5, rl.getClass().getSimpleName() + " burst of 5");
            c.advanceMillis(1000);
            ok = 0; for (int i = 0; i < 10; i++) if (rl.tryAcquire()) ok++;
            check(ok == 5, rl.getClass().getSimpleName() + " refilled after window");
        }
        ManualClock c = new ManualClock();
        TokenBucket tb = new TokenBucket(fivePerSec, c);
        for (int i = 0; i < 5; i++) tb.tryAcquire();
        c.advanceMillis(200);                                  // 0.2 s at 5/s = 1 token
        check(tb.tryAcquire() && !tb.tryAcquire(), "token bucket partial refill");

        ManualClock c2 = new ManualClock();
        SlidingWindowCounter swc = new SlidingWindowCounter(new Rule(10, 1000), c2);
        for (int i = 0; i < 10; i++) swc.tryAcquire();         // fill window 0
        c2.advanceMillis(1500);                                 // halfway into window 1: estimate = 10*0.5
        int ok = 0; for (int i = 0; i < 10; i++) if (swc.tryAcquire()) ok++;
        check(ok == 5, "sliding counter weights previous window");

        // Concurrency: 16 threads, 1 client with 100 permits and a frozen clock: exactly 100 allowed
        ManualClock frozen = new ManualClock();
        RateLimiterService svc = new RateLimiterService(Map.of("free", new Rule(100, 60_000)), TokenBucket::new, frozen);
        AtomicInteger allowed = new AtomicInteger();
        ExecutorService pool = Executors.newFixedThreadPool(16);
        List<Future<?>> fs = new ArrayList<>();
        for (int t = 0; t < 16; t++) fs.add(pool.submit(() -> { for (int i = 0; i < 1000; i++) if (svc.allow("user-1", "free")) allowed.incrementAndGet(); }));
        for (Future<?> f : fs) f.get();
        pool.shutdown();
        check(allowed.get() == 100, "exactly 100 permits under contention, got " + allowed.get());
        System.out.println("Rate limiter: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
