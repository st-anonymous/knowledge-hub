import java.lang.invoke.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
import java.util.concurrent.locks.*;

public class ConcurrencyToolsDemo {

    // ==== bounded-buffer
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
    // ==== try-lock
    static boolean updateOrGiveUp(ReentrantLock lock, Runnable work, long millis) throws InterruptedException {
        if (!lock.tryLock(millis, TimeUnit.MILLISECONDS)) return false;   // return 503, retry later, or skip
        try { work.run(); return true; } finally { lock.unlock(); }
    }
    // ==== stamped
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
    // ==== start-gate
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
    // ==== aqs-latch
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
    // ==== treiber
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
    // ==== aba
    static boolean stampedDetectsAba() {
        Integer a = 1, b = 2;
        AtomicStampedReference<Integer> ref = new AtomicStampedReference<>(a, 0);
        int seen = ref.getStamp();                                    // thread 1 reads A at version 0
        ref.compareAndSet(a, b, 0, 1);                                // thread 2: A to B
        ref.compareAndSet(b, a, 1, 2);                                // thread 2: B back to A
        return !ref.compareAndSet(a, b, seen, seen + 1);              // same value, different version: CAS fails
    }
    // ==== snapshot
    /** Several values that must change together: one immutable snapshot behind one reference. */
    record Stats(long count, long max) {
        Stats add(long v) { return new Stats(count + 1, Math.max(max, v)); }
    }
    static final class StatsHolder {
        private final AtomicReference<Stats> ref = new AtomicReference<>(new Stats(0, Long.MIN_VALUE));
        void record(long v) { ref.updateAndGet(s -> s.add(v)); }      // may run more than once: keep it pure
        Stats read() { return ref.get(); }
    }
    // ==== varhandle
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
    // ==== blocking-server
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
    // ==== end

    public static void main(String[] args) throws Exception {
        BoundedBuffer<Integer> buf = new BoundedBuffer<>(4);
        LongAdder sum = new LongAdder();
        List<Thread> ts = new ArrayList<>();
        for (int p = 0; p < 4; p++) {
            ts.add(Thread.ofPlatform().start(() -> { try { for (int i = 1; i <= 1000; i++) buf.put(i); } catch (InterruptedException e) {} }));
            ts.add(Thread.ofPlatform().start(() -> { try { for (int i = 1; i <= 1000; i++) sum.add(buf.take()); } catch (InterruptedException e) {} }));
        }
        for (Thread t : ts) { t.join(10_000); check(!t.isAlive(), "buffer finished"); }
        check(sum.sum() == 4L * 500_500, "bounded buffer loses nothing");

        ReentrantLock lock = new ReentrantLock();
        check(updateOrGiveUp(lock, () -> {}, 10), "free lock");
        Gate held = new Gate(), release = new Gate();
        Thread holder = Thread.ofPlatform().start(() -> { lock.lock(); try { held.open(); release.await(); } catch (InterruptedException e) {} finally { lock.unlock(); } });
        held.await();
        check(!updateOrGiveUp(lock, () -> {}, 20), "gives up when held");
        release.open(); holder.join();

        Position pos = new Position();
        race(8, () -> { for (int i = 0; i < 1000; i++) { pos.move(3, 4); double r = pos.distance() / 5; check(r == Math.rint(r), "torn read"); } });
        check(pos.distance() == 40_000, "stamped lock");

        TreiberStack<Integer> st = new TreiberStack<>();
        race(8, () -> { for (int i = 0; i < 1000; i++) st.push(i); });
        AtomicInteger popped = new AtomicInteger();
        race(8, () -> { while (st.pop().isPresent()) popped.incrementAndGet(); });
        check(popped.get() == 8000, "treiber");
        check(stampedDetectsAba(), "aba");

        StatsHolder sh = new StatsHolder();
        race(8, () -> { for (int i = 0; i < 1000; i++) sh.record(i); });
        check(sh.read().equals(new Stats(8000, 999)), "snapshot");

        Task task = new Task(); AtomicInteger winners = new AtomicInteger();
        race(16, () -> { if (task.claim()) winners.incrementAndGet(); });
        check(winners.get() == 1, "one claim");

        List<Callable<Integer>> calls = new ArrayList<>();
        for (int i = 0; i < 500; i++) { int n = i; calls.add(() -> { Thread.sleep(50); return n; }); }
        long t0 = System.nanoTime();
        check(fetchAll(calls).size() == 500, "fan out");
        check((System.nanoTime() - t0) / 1_000_000 < 5_000, "ran concurrently");
        try { fetchAll(List.<Callable<Integer>>of(() -> { throw new IllegalStateException("down"); }, () -> { Thread.sleep(60_000); return 1; })); check(false, "must fail"); }
        catch (ExecutionException e) { check(e.getCause().getMessage().equals("down"), "cause kept"); }
        System.out.println("Concurrency tools: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
