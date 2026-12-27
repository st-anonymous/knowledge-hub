# Lambdas, streams and Optional

Interviewers use streams in two ways: "write this aggregation" in a coding round, and "what does this pipeline actually do" in a Java round. You need fluent collectors for the first, and laziness, ordering and side effects for the second.

## Functional interfaces

A lambda implements an interface with exactly one abstract method.

| Interface | Shape | Example |
|---|---|---|
| `Supplier<T>` | `() -> T` | Lazy default |
| `Consumer<T>` | `T -> void` | `forEach` |
| `Function<T,R>` | `T -> R` | `map` |
| `UnaryOperator<T>` / `BinaryOperator<T>` | `T -> T` / `(T,T) -> T` | `replaceAll`, `reduce` |
| `Predicate<T>` | `T -> boolean` | `filter` |
| `ToIntFunction<T>`, `IntPredicate`, ... | Primitive versions | Avoid boxing |

```java
static Function<String, String> pipeline() {
    Function<String, String> trim = String::strip;
    return trim.andThen(String::toLowerCase).andThen(s -> s.replace(' ', '-'));
}
static <A, B> Function<A, B> memoize(Function<A, B> f) {
    Map<A, B> cache = new HashMap<>();                    // single-threaded and unbounded: a demo, not a cache
    return a -> { if (!cache.containsKey(a)) cache.put(a, f.apply(a)); return cache.get(a); };
}
```

**How lambdas compile:** the body becomes a private method, and the call site is an `invokedynamic` instruction that creates the function object through `LambdaMetafactory` the first time it runs. There is no extra class file per lambda. On HotSpot, a lambda that captures nothing is created once and reused; a capturing one is normally a new object each time, though escape analysis often removes it.

**Captured variables must be effectively final.** The lambda copies the value, and may run later or on another thread, so a changing local would be ambiguous. Using a one-element array to get around this is a race waiting to happen in a parallel stream.

`this` inside a lambda is the enclosing object; inside an anonymous class it is the anonymous object.

## Streams are lazy and process one element at a time

```java
static List<String> lazyTrace() {
    List<String> trace = new ArrayList<>();
    Stream.of(1, 2, 3, 4, 5)
        .filter(x -> { trace.add("filter " + x); return x % 2 == 0; })
        .map(x -> { trace.add("map " + x); return x * 10; })
        .findFirst();                                     // short-circuits after the first match
    return trace;
}
```

The trace is `filter 1`, `filter 2`, `map 2`. Elements travel through the whole pipeline one by one, and `findFirst` stops it: 3, 4 and 5 are never looked at.

| Kind | Operations | Notes |
|---|---|---|
| Stateless intermediate | `filter`, `map`, `flatMap`, `mapMulti`, `peek` | Cheap, one element at a time |
| Stateful intermediate | `sorted`, `distinct`, `limit`, `skip` | `sorted` must read everything before it emits anything |
| Short-circuiting | `findFirst`, `anyMatch`, `limit`, `takeWhile` | Make infinite streams usable |
| Terminal | `collect`, `reduce`, `forEach`, `toList`, `count` | Starts the work; the stream is then used up |

- Put `filter` before `map` and `sorted`, so there is less work downstream.
- `count()` may skip the pipeline if the size is already known, so a `peek` before it might never run. Use `peek` for debugging only.
- A second terminal operation on the same stream throws `IllegalStateException`.

## Collectors worth memorising

```java
static Map<String, Emp> topPaidByDept(List<Emp> emps) {
    return emps.stream().collect(Collectors.toMap(
        Emp::dept, e -> e,
        BinaryOperator.maxBy(Comparator.comparingInt(Emp::salary)),   // merge function: without it, duplicates throw
        TreeMap::new));
}
static Map<String, Double> averageSalary(List<Emp> emps) {
    return emps.stream().collect(Collectors.groupingBy(Emp::dept, Collectors.averagingInt(Emp::salary)));
}
record MinMax(int min, int max) {}
/** teeing (Java 12): two collectors over one pass. */
static MinMax salaryRange(List<Emp> emps) {
    return emps.stream().collect(Collectors.teeing(
        Collectors.minBy(Comparator.comparingInt(Emp::salary)),
        Collectors.maxBy(Comparator.comparingInt(Emp::salary)),
        (lo, hi) -> new MinMax(lo.orElseThrow().salary(), hi.orElseThrow().salary())));
}
```

| Need | Collector |
|---|---|
| Index by key | `toMap(key, value, merge)`: **without a merge function, duplicates throw** |
| Group, then aggregate | `groupingBy(key, counting() / summingLong / mapping / averagingInt)` |
| Sorted groups | `groupingBy(key, TreeMap::new, downstream)` |
| Yes/no split | `partitioningBy`: always contains both keys |
| Two results in one pass | `teeing` |
| Join strings | `joining(", ", "[", "]")` |

`toMap` also throws `NullPointerException` on a null value. `groupingBy` rejects null keys.

### Writing your own

```java
/** supplier, accumulator, combiner, finisher. The combiner is used only by parallel streams. */
static <T> Collector<T, ?, List<List<T>>> batching(int size) {
    return Collector.of(
        ArrayList::new,
        (List<List<T>> acc, T item) -> {
            if (acc.isEmpty() || acc.getLast().size() == size) acc.add(new ArrayList<>());
            acc.getLast().add(item);
        },
        (left, right) -> { throw new UnsupportedOperationException("sequential only"); },
        Collections::unmodifiableList);
}
```

Java 24 made **gatherers** final, which are the same idea for intermediate operations. Fixed and sliding windows, scans and bounded concurrent mapping are built in:

```java
static List<List<Integer>> windows() {
    return Stream.of(1, 2, 3, 4).gather(Gatherers.windowSliding(2)).toList();   // final since Java 24
}
```

## flatMap and mapMulti

```java
static List<String> words(List<String> lines) {
    return lines.stream().flatMap(l -> Arrays.stream(l.split("\\s+"))).filter(Predicate.not(String::isBlank)).toList();
}
/** mapMulti (Java 16) pushes zero or more results without creating a stream per element. */
static List<Integer> onlyInts(List<Object> mixed) {
    return mixed.stream().<Integer>mapMulti((o, sink) -> { if (o instanceof Integer i) sink.accept(i); }).toList();
}
```

`map` is one to one. `flatMap` turns each element into a stream and concatenates them. `mapMulti` does the same by pushing values, which is cheaper when most elements produce zero or one result.

## reduce or collect?

`reduce` combines **immutable** values and needs an associative function with a true identity. `collect` fills a **mutable** container. Building a list or string with `reduce` copies everything at each step, which is O(n²).

## Optional

```java
record Address(String city) {}
record User(String name, Address address) {}
static String cityOf(User u) {
    return Optional.ofNullable(u).map(User::address).map(Address::city).orElse("unknown");
}
```

- Use it as a **return type** for "may be absent". Avoid it for fields, parameters and collections (return an empty list instead).
- `orElse(x)` evaluates `x` every time; `orElseGet(supplier)` only when empty. That matters when the fallback is a query.
- Prefer `orElseThrow()` to `get()`: same behaviour, but the name admits it can fail.

## Parallel streams

Use them only for CPU-heavy work on large in-memory data that splits well (arrays, `ArrayList`, ranges), with no shared state. They run in the common pool, which the whole JVM shares; see [Executors](#java-executors-page). Ordered operations such as `limit` and `findFirst` cost more in parallel; `unordered()` or `findAny` can help.

## When a loop is better

Choose a loop when you need the index, checked exceptions, early exit from several levels, or more than one mutable result. In tight numeric code use a loop or `IntStream`: `Stream<Integer>` boxes every value.

## Quick check

:::q[mid] What is the difference between `map` and `flatMap`?
`map` applies a function and keeps one output per input. If the function returns a stream, `map` gives you a stream of streams. `flatMap` replaces each element with the contents of its stream, giving one flat stream: orders to order lines, or lines to words.
:::

:::q[mid] `orElse` or `orElseGet`?
`orElse(expensive())` always runs `expensive()`, because Java evaluates arguments before the call. `orElseGet(() -> expensive())` runs it only when the Optional is empty. Use `orElse` for constants.
:::

:::q[mid] Why must variables used in a lambda be effectively final?
The lambda captures a copy of the local variable's value, not the variable. If it could change afterwards, the lambda and the method would disagree, and with threads there would be a race on a stack variable. Fields can still change because the lambda captures `this`, but then you are responsible for thread safety.
:::

:::q[senior] What is wrong with `list.parallelStream().forEach(result::add)` when `result` is an ArrayList?
`ArrayList` is not thread safe, so elements can be lost or it can throw. `forEach` also ignores encounter order in parallel. Use `.toList()` or `collect`, which gives each thread its own container and merges them. Side effects in streams are the smell.
:::

:::q[senior] How does a stream pipeline execute internally?
Each intermediate operation adds a stage to a linked list. The terminal operation wraps the stages into one chain of `Sink`s and pushes elements from the source's `Spliterator` through it, so the pipeline is fused into a single pass. Stateful stages such as `sorted` act as barriers. For parallel streams the `Spliterator` is split into parts, which run as fork/join tasks and are combined. Its characteristics (SIZED, ORDERED, DISTINCT, SORTED) allow shortcuts, such as skipping a sort.
:::

:::note Tested
The code comes from `CollectionsStreamsDemo.java` (Java 21) in the hub's `code/java` folder. The gatherer example comes from `StructuredDemo.java`, run on JDK 25.
:::

**Official references:** [Collections and streams on dev.java](https://dev.java/learn/api/collections-and-streams/) and the [Gatherer API](https://dev.java/learn/api/collections-and-streams/streams/gatherers/).
