import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;

public class JavaInternalsDemo {

    // ==== hash-spread
    /** What HashMap does with your hashCode (JDK 8+): spread high bits down, then mask by table size. */
    static int spread(Object key) {
        int h;
        return (key == null) ? 0 : (h = key.hashCode()) ^ (h >>> 16);
    }
    static int bucketIndex(Object key, int tableSize) {   // tableSize is always a power of two
        return (tableSize - 1) & spread(key);
    }
    // ==== mutable-key
    static final class Point {
        int x, y;
        Point(int x, int y) { this.x = x; this.y = y; }
        @Override public boolean equals(Object o) { return o instanceof Point p && p.x == x && p.y == y; }
        @Override public int hashCode() { return Objects.hash(x, y); }
    }
    static boolean mutableKeyLost() {
        Map<Point, String> m = new HashMap<>();
        Point p = new Point(1, 2);
        m.put(p, "here");
        p.x = 99;                                         // hashCode changes: entry sits in the old bucket
        return m.get(p) == null && m.get(new Point(1, 2)) == null && m.size() == 1;
    }
    // ==== fail-fast
    static boolean failFast() {
        List<Integer> list = new ArrayList<>(List.of(1, 2, 3, 4));
        try {
            for (Integer x : list) if (x == 2) list.remove(x);   // structural change during iteration
            return false;
        } catch (ConcurrentModificationException e) {
            list.removeIf(x -> x == 2);                          // the safe way
            return list.equals(List.of(1, 3, 4));
        }
    }
    // ==== chm-atomic
    static long chmCounts() throws Exception {
        ConcurrentHashMap<String, Long> m = new ConcurrentHashMap<>();
        ExecutorService pool = Executors.newFixedThreadPool(8);
        List<Callable<Void>> tasks = new ArrayList<>();
        for (int i = 0; i < 10_000; i++) tasks.add(() -> { m.merge("k", 1L, Long::sum); return null; }); // atomic per key
        pool.invokeAll(tasks);
        pool.shutdown();
        return m.get("k");
    }
    // ==== volatile-flag
    static final class Worker implements Runnable {
        private volatile boolean running = true;          // without volatile the loop may never see the update
        private final AtomicLong iterations = new AtomicLong();
        public void run() { while (running) iterations.incrementAndGet(); }
        void stop() { running = false; }
    }
    // ==== dcl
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
    // ==== thread-pool
    static ThreadPoolExecutor boundedPool() {
        return new ThreadPoolExecutor(
            4, 8,                                         // core, max
            30, TimeUnit.SECONDS,                         // idle threads above core die after this
            new ArrayBlockingQueue<>(100),                // BOUNDED queue: max threads only grow once it is full
            r -> { Thread t = new Thread(r); t.setName("orders-" + t.threadId()); return t; },
            new ThreadPoolExecutor.CallerRunsPolicy());   // backpressure: the submitter runs the task itself
    }
    // ==== completable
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
    // ==== virtual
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
    // ==== end

    public static void main(String[] args) throws Exception {
        check(bucketIndex("a", 16) == ("a".hashCode() ^ ("a".hashCode() >>> 16)) % 16, "index = hash & (n-1)");
        check(bucketIndex(null, 16) == 0, "null key goes to bucket 0");
        check(mutableKeyLost(), "mutable key lost");
        check(failFast(), "fail-fast iterator");
        check(chmCounts() == 10_000, "CHM merge is atomic");

        Worker w = new Worker(); Thread t = new Thread(w); t.start();
        Thread.sleep(50); w.stop(); t.join(2_000);
        check(!t.isAlive(), "volatile flag stops the loop");

        check(Lazy.get() == Lazy.get(), "DCL singleton");

        ThreadPoolExecutor pool = boundedPool();
        AtomicInteger ran = new AtomicInteger();
        for (int i = 0; i < 500; i++) pool.execute(() -> { try { Thread.sleep(1); } catch (InterruptedException e) {} ran.incrementAndGet(); });
        pool.shutdown(); pool.awaitTermination(30, TimeUnit.SECONDS);
        check(ran.get() == 500, "no task rejected with CallerRuns");

        ExecutorService io = Executors.newFixedThreadPool(4);
        long start = System.nanoTime();
        Optional<Quote> best = bestQuote(io);
        long ms = (System.nanoTime() - start) / 1_000_000;
        io.shutdownNow();
        check(best.isPresent() && best.get().provider().equals("fast"), "best of the quotes that arrived in time");
        check(ms < 1_000, "timeout bounded the wait: " + ms + " ms");

        check(virtualThreads() == 10_000, "10k virtual threads");
        System.out.println("Java internals: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
