import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.locks.ReentrantLock;

public class LruCacheDemo {

    // ==== interface
    interface Cache<K, V> {
        Optional<V> get(K key);
        void put(K key, V value);
        int size();
    }
    // ==== lru
    /** O(1) LRU: HashMap for lookup + doubly linked list for recency. One lock: simple and correct. */
    static final class LruCache<K, V> implements Cache<K, V> {
        private static final class Node<K, V> {
            final K key; V value; Node<K, V> prev, next;
            Node(K key, V value) { this.key = key; this.value = value; }
        }
        private final int capacity;
        private final Map<K, Node<K, V>> map = new HashMap<>();
        private final Node<K, V> head = new Node<>(null, null), tail = new Node<>(null, null); // sentinels
        private final ReentrantLock lock = new ReentrantLock();

        LruCache(int capacity) {
            if (capacity <= 0) throw new IllegalArgumentException("capacity must be positive");
            this.capacity = capacity;
            head.next = tail; tail.prev = head;
        }

        public Optional<V> get(K key) {
            lock.lock();
            try {
                Node<K, V> n = map.get(key);
                if (n == null) return Optional.empty();
                moveToFront(n);
                return Optional.of(n.value);
            } finally { lock.unlock(); }
        }

        public void put(K key, V value) {
            lock.lock();
            try {
                Node<K, V> n = map.get(key);
                if (n != null) { n.value = value; moveToFront(n); return; }
                if (map.size() == capacity) {               // evict least recently used
                    Node<K, V> lru = tail.prev;
                    unlink(lru);
                    map.remove(lru.key);
                }
                n = new Node<>(key, value);
                map.put(key, n);
                addFront(n);
            } finally { lock.unlock(); }
        }

        public int size() { lock.lock(); try { return map.size(); } finally { lock.unlock(); } }

        private void moveToFront(Node<K, V> n) { unlink(n); addFront(n); }
        private void unlink(Node<K, V> n) { n.prev.next = n.next; n.next.prev = n.prev; }
        private void addFront(Node<K, V> n) { n.next = head.next; n.prev = head; head.next.prev = n; head.next = n; }
    }
    // ==== linked-hash-map
    /** The 10-line version interviewers accept once you've shown you know the internals. */
    static final class LinkedLru<K, V> extends LinkedHashMap<K, V> {
        private final int capacity;
        LinkedLru(int capacity) { super(16, 0.75f, true); this.capacity = capacity; } // accessOrder = true
        @Override protected boolean removeEldestEntry(Map.Entry<K, V> eldest) { return size() > capacity; }
    }
    // ==== segmented
    /** Higher throughput: N independent LRU segments chosen by key hash. Eviction becomes per segment (approximate global LRU). */
    static final class SegmentedLru<K, V> implements Cache<K, V> {
        private final List<LruCache<K, V>> segments = new ArrayList<>();
        SegmentedLru(int capacity, int nSegments) {
            int per = Math.max(1, capacity / nSegments);
            for (int i = 0; i < nSegments; i++) segments.add(new LruCache<>(per));
        }
        private LruCache<K, V> seg(K key) {
            int h = key.hashCode(); h ^= (h >>> 16);
            return segments.get(Math.floorMod(h, segments.size()));
        }
        public Optional<V> get(K key) { return seg(key).get(key); }
        public void put(K key, V value) { seg(key).put(key, value); }
        public int size() { return segments.stream().mapToInt(LruCache::size).sum(); }
    }
    // ==== end

    public static void main(String[] args) throws Exception {
        LruCache<Integer, String> c = new LruCache<>(2);
        c.put(1, "a"); c.put(2, "b");
        check(c.get(1).orElseThrow().equals("a"), "get 1");
        c.put(3, "c");                                       // evicts 2 (1 was used more recently)
        check(c.get(2).isEmpty(), "2 evicted");
        c.put(1, "a2");                                      // update keeps size
        check(c.size() == 2 && c.get(1).orElseThrow().equals("a2"), "update");

        LinkedLru<Integer, Integer> l = new LinkedLru<>(2);
        l.put(1, 1); l.put(2, 2); l.get(1); l.put(3, 3);
        check(!l.containsKey(2) && l.containsKey(1), "LinkedHashMap LRU");

        // 8 threads hammer one cache: size must never exceed capacity, no exceptions
        LruCache<Integer, Integer> shared = new LruCache<>(100);
        ExecutorService pool = Executors.newFixedThreadPool(8);
        List<Future<?>> fs = new ArrayList<>();
        for (int t = 0; t < 8; t++) {
            int seed = t;
            fs.add(pool.submit(() -> {
                Random r = new Random(seed);
                for (int i = 0; i < 100_000; i++) {
                    int k = r.nextInt(500);
                    if (r.nextBoolean()) shared.put(k, k); else shared.get(k).ifPresent(v -> check(v == k, "value matches key"));
                }
            }));
        }
        for (Future<?> f : fs) f.get();
        pool.shutdown();
        check(shared.size() == 100, "size at capacity after concurrent load");

        SegmentedLru<Integer, Integer> s = new SegmentedLru<>(64, 8);
        for (int i = 0; i < 1000; i++) s.put(i, i);
        check(s.size() <= 64, "segmented respects capacity");
        System.out.println("LRU: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
