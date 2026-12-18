# LRU cache

A favourite because it fits in 45 minutes yet tests data structure choice, clean API design, generics and thread safety. At senior level, expect follow-ups on concurrency strategy, TTLs and why real caches (Caffeine) don't use strict LRU.

## Requirements

- `get(key)` and `put(key, value)` in **O(1)**.
- Fixed capacity; evict the **least recently used** entry when full. Both `get` and `put` count as use.
- Generic keys and values; safe for concurrent use.
- Follow-ups to expect: TTL per entry, eviction listeners, metrics (hit ratio), LFU instead of LRU, distributed cache.

## Design

```mermaid
classDiagram
  class Cache~K,V~ {
    <<interface>>
    +get(K) Optional~V~
    +put(K, V)
    +size() int
  }
  class LruCache~K,V~ {
    -int capacity
    -Map~K,Node~ map
    -Node head
    -Node tail
    -ReentrantLock lock
  }
  class SegmentedLru~K,V~ {
    -List~LruCache~ segments
  }
  Cache <|.. LruCache
  Cache <|.. SegmentedLru
  SegmentedLru o-- LruCache
```

- **HashMap → node** gives O(1) lookup; a **doubly linked list** gives O(1) move-to-front and remove-from-tail.
- **Sentinel head and tail** nodes remove every null check from the list operations.
- `get` mutates the list, so even reads need exclusive access: a `ReadWriteLock` does **not** help here, a common trap.

## Core implementation

```java
interface Cache<K, V> {
    Optional<V> get(K key);
    void put(K key, V value);
    int size();
}
```

```java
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
```

## The shortcut

Once you've shown the internals, say you'd use `LinkedHashMap` with access order in production code (or Caffeine):

```java
/** The 10-line version interviewers accept once you've shown you know the internals. */
static final class LinkedLru<K, V> extends LinkedHashMap<K, V> {
    private final int capacity;
    LinkedLru(int capacity) { super(16, 0.75f, true); this.capacity = capacity; } // accessOrder = true
    @Override protected boolean removeEldestEntry(Map.Entry<K, V> eldest) { return size() > capacity; }
}
```

## Concurrency options

| Option | Throughput | Exactness | Notes |
|---|---|---|---|
| One lock around everything | Low under contention | Exact LRU | Correct, simple; the right first answer |
| `Collections.synchronizedMap(new LinkedLru(...))` | Low | Exact | Same as above, fewer lines |
| Segmented (lock striping) | High | Approximate: LRU per segment | Like old `ConcurrentHashMap` design |
| Concurrent map + buffered recency updates | Very high | Approximate | Caffeine: reads record access in a ring buffer, drained in batches under a lock; uses W-TinyLFU admission for better hit rates than LRU |

```java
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
```

## Testing it

The demo checks eviction order, updates, `LinkedHashMap` parity, and runs 8 threads doing 800,000 mixed operations while asserting values match keys and the size ends at capacity.

## Follow-up questions

:::q[mid] Why doesn't a ReadWriteLock help an LRU cache?
Because `get` is a write to the recency list (it moves the node to the front). Every operation mutates shared structure, so they all need the write lock, and you pay ReadWriteLock overhead for nothing. You either accept a single lock, stripe it, or make recency updates approximate and asynchronous like Caffeine.
:::

:::q[mid] Add a TTL per entry.
Store `expiresAt` in the node. On `get`, treat an expired node as a miss and remove it (lazy expiry). To stop expired entries from occupying capacity, also run cleanup: on each `put` evict expired entries from the tail first, or keep a priority queue (or a timer wheel, as Caffeine does) ordered by expiry. Use an injectable clock for tests.
:::

:::q[senior] LRU vs LFU: when is LRU a bad policy?
A one-off scan (a batch job reading every key once) flushes the whole working set from an LRU cache. LFU resists scans but adapts slowly when popularity shifts and needs frequency ageing. Modern caches combine them: W-TinyLFU keeps a small LRU window for new items and admits to the main area only if the candidate's estimated frequency (count-min sketch) beats the victim's.
:::

:::q[senior] How would you make this a distributed cache?
Partition keys across nodes with consistent hashing (virtual nodes for balance), each node running a local LRU. Replicate each partition for availability (leader-follower or quorum). Clients route directly using a shared ring (or a proxy). Then discuss hot keys, rebalancing when nodes join, and consistency with the database (cache-aside with delete on write). See [caching](#fund-caching) and [replication and sharding](#fund-replication-sharding).
:::

:::q[senior] Implement LFU in O(1).
Map key → node (value, frequency); map frequency → doubly linked list of nodes (LRU order within a frequency); track `minFreq`. On access, move the node from list f to list f+1 and bump `minFreq` if list f became empty and f was the minimum. On insert into a full cache, evict the tail of the `minFreq` list, then insert the new node with frequency 1 and set `minFreq = 1`.
:::

:::note Tested
The code on this page comes from one runnable file, `LruCacheDemo.java` (Java 21), kept with its tests in the hub's `code/lld` folder. Compiled with `javac -Xlint:all` and run with assertions on.
:::
