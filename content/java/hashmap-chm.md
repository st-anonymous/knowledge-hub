# HashMap and ConcurrentHashMap internals

The most asked Java internals topic at SDE2/3. Expect "how does `put` work", "what changed in Java 8", "why is HashMap not thread safe", and "how does ConcurrentHashMap avoid a global lock". Answer with the mechanism, not the API.

## HashMap: structure

```mermaid
flowchart LR
  subgraph T["table: Node array, length 16 (power of two)"]
    b0[0]
    b1[1]
    b5[5]
    b9[9]
  end
  b1 --> n1["Node(k1)"] --> n2["Node(k7)"]
  b5 --> n3["Node(k3)"]
  b9 --> tr["TreeNode root<br/>bin with 8+ nodes, table 64+"]
```

- **Table:** an array of bins, length always a power of two; default 16, created lazily on first `put`.
- **Hash spreading:** `h ^ (h >>> 16)` mixes high bits into low bits, because the index uses only the low bits: `index = (n - 1) & hash`.
- **Collisions:** a bin holds a linked list; when a bin reaches **8** nodes and the table has at least **64** slots, it becomes a red-black tree (O(log n) lookups). Below 64 slots it resizes instead. A tree bin shrinks back to a list at **6**.
- **Load factor 0.75:** when `size > capacity × 0.75`, the table doubles.
- **Null key** is allowed and lives in bin 0. Null values are allowed too.

```java
/** What HashMap does with your hashCode (JDK 8+): spread high bits down, then mask by table size. */
static int spread(Object key) {
    int h;
    return (key == null) ? 0 : (h = key.hashCode()) ^ (h >>> 16);
}
static int bucketIndex(Object key, int tableSize) {   // tableSize is always a power of two
    return (tableSize - 1) & spread(key);
}
```

## put, step by step

1. Compute the spread hash; create the table if it doesn't exist.
2. Find the bin `(n - 1) & hash`. Empty: place a new node.
3. Otherwise walk the bin: same hash **and** `equals` → replace the value. Tree bin → tree insert.
4. Else append to the list tail; if the bin now has 8 nodes, treeify (or resize if the table is small).
5. Increment `modCount` and `size`; resize if over threshold.

## Resizing

Doubling means each node either stays at index `i` or moves to `i + oldCap`, decided by one bit (`hash & oldCap`). Java 8 splits each bin into a "lo" and "hi" list **preserving order**. Java 7 inserted at the head and reversed lists during resize, which under concurrent misuse could create a cycle and an infinite loop in `get`.

:::tip Pre-size it
If you know you'll store about 1M entries, `new HashMap<>(1_400_000)` (or `HashMap.newHashMap(1_000_000)` since Java 19) avoids roughly 16 resizes and the garbage they create.
:::

## The equals and hashCode contract

- Equal objects **must** have equal hash codes; unequal objects should usually differ.
- Override both or neither. Records generate both.
- **Never mutate a key** in a way that changes its hash while it's in a map: the entry becomes unreachable.

```java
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
```

## Why HashMap isn't thread safe

Concurrent `put`s can lose updates (two threads write the same empty bin), corrupt `size`, or leave a reader seeing a half-resized table. Iterators are **fail-fast**: a structural change outside the iterator throws `ConcurrentModificationException` on a best-effort basis, which is a bug detector, not a concurrency guarantee.

```java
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
```

## ConcurrentHashMap (Java 8+)

| Concern | How CHM handles it |
|---|---|
| Reads | No locking: `get` reads volatile table slots and node fields |
| Insert into empty bin | CAS the new node into the slot |
| Insert into non-empty bin | `synchronized` on the bin's first node: only that bin is locked |
| Size | Spread across `CounterCell`s like `LongAdder`, summed on `size()`; approximate under concurrency (`mappingCount()` returns a long) |
| Resize | Cooperative: threads that touch the map during a resize help move bins in strides; moved bins hold a `ForwardingNode` that redirects lookups |
| Tree bins | Same 8 / 64 thresholds, via `TreeBin` with its own read-write locking |
| Iteration | Weakly consistent: never throws CME, may or may not reflect concurrent updates |
| Nulls | **Not allowed** for keys or values: `get` returning null must mean "absent" without a race-prone `containsKey` check |

Java 7's version used 16 `Segment`s (each a `ReentrantLock`), so concurrency was capped by the segment count. Java 8 locks per bin.

### Atomic compound operations

`putIfAbsent`, `computeIfAbsent`, `compute`, `merge` are atomic per key. Keep the function short and **never touch other keys of the same map inside it**: it runs while the bin is locked, so it can block other writers and recursive updates throw `IllegalStateException`.

```java
static long chmCounts() throws Exception {
    ConcurrentHashMap<String, Long> m = new ConcurrentHashMap<>();
    ExecutorService pool = Executors.newFixedThreadPool(8);
    List<Callable<Void>> tasks = new ArrayList<>();
    for (int i = 0; i < 10_000; i++) tasks.add(() -> { m.merge("k", 1L, Long::sum); return null; }); // atomic per key
    pool.invokeAll(tasks);
    pool.shutdown();
    return m.get("k");
}
```

## Other collections worth one sentence each

The full comparison, with costs, comparators and views, is in [The collections framework](#java-collections-page).

| Collection | Internals | Interview point |
|---|---|---|
| `ArrayList` | Array, grows by 1.5x | Amortised O(1) add; `remove(0)` is O(n) |
| `LinkedList` | Doubly linked | Rarely faster in practice (cache misses); use `ArrayDeque` for queues |
| `LinkedHashMap` | HashMap plus a doubly linked list | Insertion or access order; basis for LRU |
| `TreeMap` | Red-black tree | O(log n), sorted, `floorKey`/`ceilingKey` |
| `PriorityQueue` | Binary heap in an array | O(log n) offer/poll, O(n) remove(Object) |
| `CopyOnWriteArrayList` | Copies the array on write | Great for many reads and rare writes (listeners) |
| `ConcurrentSkipListMap` | Skip list | Concurrent sorted map |
| `EnumMap` / `EnumSet` | Array / bit vector | Fastest maps and sets for enum keys |

## Quick check

:::q[mid] Why is the table size always a power of two?
So the bucket index is a cheap bit mask `(n - 1) & hash` instead of a modulo, and so a resize can split each bin into "stay" or "move by oldCap" using a single bit. The hash spreading step compensates for the mask only looking at low bits.
:::

:::q[mid] What happens if all keys have the same hashCode?
They land in one bin. Before Java 8 that bin was a linked list, so lookups degraded to O(n) (a known DoS vector). Since Java 8 the bin becomes a red-black tree once it has 8 entries (and the table has 64+ slots), so lookups are O(log n); tree ordering uses `compareTo` if the keys are `Comparable`, otherwise tie-breaking by class name and identity hash.
:::

:::q[senior] Why doesn't ConcurrentHashMap allow null keys or values?
In a concurrent map, `get(k) == null` must unambiguously mean "absent". With nulls allowed you'd need `containsKey` to disambiguate, and another thread could change the map between the two calls. HashMap can allow nulls because it is single threaded, where that check-then-act is safe.
:::

:::q[senior] How does ConcurrentHashMap resize without stopping the world?
It allocates a new table and transfers bins in strides, from the end of the table backwards. Each moved bin is replaced with a `ForwardingNode` pointing at the new table, so readers follow it and writers that hit one join the transfer (`helpTransfer`) instead of waiting. A `sizeCtl` field coordinates how many threads are resizing. Reads never block during the process.
:::

:::note Tested
The code on this page comes from `JavaInternalsDemo.java` (Java 21) in the hub's `code/java` folder, whose `main` checks every snippet, including the concurrency behaviour.
:::
