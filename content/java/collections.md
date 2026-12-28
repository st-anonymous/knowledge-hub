# The collections framework

[HashMap and ConcurrentHashMap](#java-hashmap) have their own page. This one covers everything else: which collection to pick, what each operation costs, and the ordering and view behaviour that produces quiet bugs.

## The map of the framework

```mermaid
flowchart TD
  I[Iterable] --> C[Collection]
  C --> SC[SequencedCollection]
  SC --> L["List: ArrayList, LinkedList"]
  SC --> D["Deque: ArrayDeque, LinkedList"]
  C --> S["Set: HashSet"]
  S --> SS["SequencedSet: LinkedHashSet, TreeSet"]
  C --> Q["Queue: PriorityQueue, BlockingQueue"]
  M["Map: HashMap"] --> SM["SequencedMap: LinkedHashMap, TreeMap"]
```

`Map` is not a `Collection`. The `Sequenced` interfaces (Java 21) give every ordered collection the same `getFirst`, `getLast`, `addFirst` and `reversed`.

## Choosing one

| Need | Use | Why |
|---|---|---|
| A list | `ArrayList` | Contiguous array, cache friendly |
| Stack or FIFO queue | `ArrayDeque` | Faster than `Stack` (synchronised) and `LinkedList` (a node per element) |
| Unique elements | `HashSet` | O(1); it is a `HashMap` with a dummy value |
| Unique, in insertion order | `LinkedHashSet` | Predictable iteration |
| Sorted, or nearest-key queries | `TreeMap` / `TreeSet` | `floorKey`, `ceilingKey`, `subMap` |
| Smallest or largest first | `PriorityQueue` | Binary heap |
| Enum keys | `EnumMap` / `EnumSet` | Array and bit vector |
| Compare keys by identity | `IdentityHashMap` | Serialisers, graph walks |
| Hand-off between threads | `ArrayBlockingQueue` | Bounded, so it applies backpressure |
| Read often, change rarely, many threads | `CopyOnWriteArrayList` | Lock-free snapshot iteration |

## Costs

| | get / contains | add | remove |
|---|---|---|---|
| `ArrayList` | O(1) by index, O(n) by value | Amortised O(1) at the end, O(n) in the middle | O(n), O(1) at the end |
| `LinkedList` | O(n) | O(1) at the ends | O(1) only when you already hold the iterator position |
| `ArrayDeque` | O(n) by value | Amortised O(1) at both ends | O(1) at both ends |
| `HashMap` | O(1) expected, O(log n) in a tree bin | O(1) expected | O(1) expected |
| `TreeMap` | O(log n) | O(log n) | O(log n) |
| `PriorityQueue` | O(1) peek, O(n) contains | O(log n) | O(log n) poll, O(n) arbitrary |

**Why `LinkedList` loses in practice:** each element is a separate node (about 24 bytes plus the value), scattered over the heap, so every step may be a cache miss. Shifting an array is one fast memory copy.

**How `ArrayList` grows:** the default constructor allocates nothing. The first add makes room for 10, then capacity grows by about 1.5 times. If you know the size, pass it.

## Ordering: Comparable and Comparator

`Comparable` is the type's one natural order. `Comparator` is any other order, supplied from outside.

```java
record Emp(String name, String dept, int salary, Integer rating) {}

/** Department ascending, salary descending, unrated people last, then name so that the order is total. */
static final Comparator<Emp> ORDER = Comparator.comparing(Emp::dept)
    .thenComparing(Comparator.comparingInt(Emp::salary).reversed())
    .thenComparing(Emp::rating, Comparator.nullsLast(Comparator.reverseOrder()))
    .thenComparing(Emp::name);

static int brokenCompare(int a, int b) { return a - b; }               // overflows: use Integer.compare
```

- **Never subtract** to compare: it overflows. Use `Integer.compare` or `Comparator.comparingInt`.
- `reversed()` flips **everything before it** in the chain. To reverse one key, reverse that key's comparator, as above.
- A comparator that breaks the rules (not transitive, or not symmetric) makes `sort` throw "Comparison method violates its general contract!", but only on some inputs.
- `TreeMap` and `TreeSet` use **`compareTo`, not `equals`**. Two elements that compare as 0 are duplicates. A `TreeSet` ordered only by salary keeps one person per salary. Add a tie-breaker.

Object sorting uses TimSort: stable, O(n log n), close to O(n) on partly sorted data. Primitive arrays use a dual-pivot quicksort, which is not stable, but for primitives nobody can tell.

## Nearest-key queries

```java
/** Price tiers: floorEntry finds the rule that applies to a quantity in O(log n). */
static int priceFor(NavigableMap<Integer, Integer> tiers, int quantity) {
    Map.Entry<Integer, Integer> tier = tiers.floorEntry(quantity);
    if (tier == null) throw new IllegalArgumentException("below the first tier");
    return tier.getValue();
}
```

`TreeMap` solves rate tiers, time-versioned values ("the config as of 10:42"), calendar overlap checks and consistent hashing rings. If your answer involves "largest key less than or equal to", say `floorEntry`.

## Views, copies and unmodifiable collections

```java
static List<Integer> views() {
    List<Integer> base = new ArrayList<>(List.of(1, 2, 3, 4, 5));
    base.subList(1, 3).clear();                           // a view: this removes 2 and 3 from base
    List<Integer> view = Collections.unmodifiableList(base);
    List<Integer> copy = List.copyOf(base);
    base.add(6);
    return List.of(base.size(), view.size(), copy.size());   // the view follows base, the copy does not
}
```

`views()` returns `[4, 4, 3]`.

| Call | Kind | Follows later changes? |
|---|---|---|
| `subList`, `keySet`, `values`, `reversed`, `Arrays.asList` | View, writes through | Yes |
| `Collections.unmodifiableList(x)` | Read-only view | Yes |
| `List.copyOf(x)`, `List.of(...)` | Unmodifiable, separate | No; rejects nulls |
| `new ArrayList<>(x)` | Modifiable copy | No |

- `Arrays.asList(array)` has a fixed size: `set` works and changes the array, `add` throws.
- `map.keySet().removeAll(...)` removes entries from the map.
- A small `subList` keeps the whole backing list in memory. Copy it if you keep it.
- The iteration order of `Set.of` and `Map.of` changes between JVM runs on purpose. Tests that rely on it are flaky.

## PriorityQueue details

A min-heap in an array: children of index `i` are at `2i + 1` and `2i + 2`. Only the head is ordered, so iterating or printing does **not** give sorted output. Do not change the priority of an element that is inside; remove and add it again. For the top k largest, keep a min-heap of size k ([heaps](#dsa-heaps-topk)).

## Queues for threads

| Queue | Property | Use |
|---|---|---|
| `ArrayBlockingQueue` | Bounded array, one lock | Default for producer-consumer |
| `LinkedBlockingQueue` | Optionally bounded, separate put and take locks | Higher throughput. **Set a capacity** |
| `SynchronousQueue` | Holds nothing: direct hand-off | Cached thread pools |
| `PriorityBlockingQueue` | Ordered, unbounded | Prioritised jobs |
| `DelayQueue` | Elements become available after a delay | Retries, expiry |
| `ConcurrentLinkedQueue` | Lock-free, unbounded, does not block | When you poll and never wait |

`offer` and `poll` return at once or wait for a timeout, `put` and `take` block, `add` and `remove` throw.

## Quick check

:::q[mid] ArrayList or LinkedList for frequent inserts in the middle?
Usually still `ArrayList`. A linked list inserts in O(1) only once you are at the position; getting there is O(n) with a cache miss per node. The array shift is also O(n), but it is a single memory copy. `LinkedList` helps only when you insert through a `ListIterator` while walking a large list.
:::

:::q[mid] How do you remove elements while iterating?
`collection.removeIf(predicate)`, or `Iterator.remove()`. Calling `list.remove` inside a for-each loop throws `ConcurrentModificationException`, or silently skips an element if you remove the second to last one. On `ArrayList`, `removeIf` is O(n) in total, while repeated `remove` is O(n²).
:::

:::q[mid] A TreeSet of employees is missing people. Why?
Its comparator returns 0 for different employees, for example because it compares only salary. `TreeSet` treats 0 as "same element" and does not call `equals`. Add a unique tie-breaker such as `thenComparing(Employee::id)`.
:::

:::q[senior] What does "consistent with equals" mean, and which JDK class breaks it?
`compareTo` should return 0 exactly when `equals` returns true. `BigDecimal` breaks this: `1.0` and `1.00` compare as 0 but are not equal, because `equals` includes the scale. So a `HashSet` keeps both and a `TreeSet` keeps one. Sorted collections still work, but no longer follow the general `Set` contract.
:::

:::q[senior] How would you hold 10 million int-to-int pairs in memory?
Not in `HashMap<Integer, Integer>`: with the table slot, node and two boxed integers, each entry costs roughly 70 bytes, so close to 700 MB. If keys are dense, use an `int[]`. Otherwise use sorted parallel arrays with binary search, or an open-addressing primitive map (Eclipse Collections, fastutil), at roughly 10 to 20 bytes per entry. That also reduces GC marking work.
:::

:::note Tested
The code on this page comes from `CollectionsStreamsDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official reference:** [The Collections Framework on dev.java](https://dev.java/learn/api/collections-and-streams/collections-framework/intro/).
