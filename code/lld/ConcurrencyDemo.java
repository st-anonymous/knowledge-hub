import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
import java.util.concurrent.locks.*;

public class ConcurrencyDemo {

    // ==== check-then-act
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
    // ==== compute
    static final class WordCounter {
        private final ConcurrentHashMap<String, LongAdder> counts = new ConcurrentHashMap<>();
        void add(String w) { counts.computeIfAbsent(w, k -> new LongAdder()).increment(); } // LongAdder: low contention counter
        long get(String w) { LongAdder a = counts.get(w); return a == null ? 0 : a.sum(); }
    }
    // ==== cas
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
    // ==== lock-ordering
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
    // ==== producer-consumer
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
    // ==== lazy-singleton
    static final class Config {
        private Config() {}
        private static final class Holder { static final Config INSTANCE = new Config(); } // class init is thread safe and lazy
        static Config get() { return Holder.INSTANCE; }
    }
    // ==== end

    public static void main(String[] args) throws Exception {
        SeatMap seats = new SeatMap();
        ExecutorService pool = Executors.newFixedThreadPool(16);
        List<Callable<Boolean>> tasks = new ArrayList<>();
        for (int i = 0; i < 1000; i++) { String u = "u" + i; tasks.add(() -> seats.book("A1", u)); }
        long winners = pool.invokeAll(tasks).stream().filter(f -> { try { return f.get(); } catch (Exception e) { throw new RuntimeException(e); } }).count();
        check(winners == 1, "exactly one booking");

        WordCounter wc = new WordCounter();
        List<Callable<Void>> adds = new ArrayList<>();
        for (int i = 0; i < 10_000; i++) adds.add(() -> { wc.add("x"); return null; });
        pool.invokeAll(adds);
        check(wc.get("x") == 10_000, "counter");

        Account acct = new Account(1000);
        List<Callable<Boolean>> w = new ArrayList<>();
        for (int i = 0; i < 2000; i++) w.add(() -> acct.withdraw(1));
        pool.invokeAll(w);
        check(acct.balance() == 0, "never overdrawn: " + acct.balance());

        Transfer.Acct a = new Transfer.Acct(1, 10_000), b = new Transfer.Acct(2, 10_000);
        List<Callable<Boolean>> tr = new ArrayList<>();
        for (int i = 0; i < 5000; i++) { tr.add(() -> Transfer.transfer(a, b, 1)); tr.add(() -> Transfer.transfer(b, a, 1)); }
        pool.invokeAll(tr);
        check(a.bal + b.bal == 20_000, "money conserved, no deadlock");
        pool.shutdown();

        check(producerConsumer() == 1000, "all items consumed");
        check(Config.get() == Config.get(), "singleton");
        System.out.println("Concurrency: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
