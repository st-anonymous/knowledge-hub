# Java language core: what seniors are asked

"Basics" questions at SDE2/SDE3 are traps for imprecise answers: equals and hashCode, immutability, string handling, generics and erasure, exceptions, and streams. This page gives the precise version of each. For more depth, continue with [objects and dispatch](#java-oop-page), [strings, numbers and dates](#java-values-page), [generics](#java-generics-page), [streams](#java-streams-page) and [exceptions and I/O](#java-io-page).

## equals and hashCode

- Contract: equal objects must have equal hash codes; `equals` must be reflexive, symmetric, transitive and consistent.
- Break it and `HashMap`/`HashSet` lose objects. Mutate a field used in `hashCode` after insertion and the entry becomes unreachable in its bucket. See [HashMap internals](#java-hashmap).
- `instanceof` vs `getClass()` in `equals`: `getClass()` keeps symmetry with subclasses; `instanceof` allows subclass equality (and breaks symmetry if subclasses add state). Records and final classes avoid the question.
- JPA entities: base equality on a stable business key or the id with care (the id is null before persist).

## Immutability

An immutable class: `final` class (or sealed), all fields `private final`, no setters, defensive copies in and out for mutable components. Benefits: thread safety without locks, safe as map keys, simpler reasoning, safe publication through final field semantics ([memory model](#java-jmm)). `List.of`/`Map.of` are unmodifiable (and reject nulls); `Collections.unmodifiableList` is only a view over a list that can still change.

## Strings

- Immutable, with a cached hash; the string pool interns literals.
- `==` compares references; always use `equals`.
- Concatenation in a loop creates garbage; use `StringBuilder` (the compiler already optimises single expressions with `invokedynamic` string concat).
- Since Java 9, compact strings store Latin-1 text in one byte per char.
- Use `String.format`/`formatted` sparingly in hot paths; logging placeholders avoid formatting disabled logs.

## Generics

```java
/** PECS: Producer Extends, Consumer Super. */
static double sum(Collection<? extends Number> xs) {               // we read (produce) numbers
    double t = 0; for (Number n : xs) t += n.doubleValue(); return t;
}
static void fillInts(List<? super Integer> out, int n) {           // we write (consume) integers
    for (int i = 0; i < n; i++) out.add(i);
}
static <T extends Comparable<? super T>> T max(List<? extends T> xs) {
    T best = xs.get(0);
    for (T x : xs) if (x.compareTo(best) > 0) best = x;
    return best;
}
```

- **Type erasure:** generic types exist only at compile time; at runtime `List<String>` and `List<Integer>` are both `List`. Consequences: no `new T()`, no `instanceof List<String>`, no generic arrays, overloads that differ only by type parameter clash. Pass a `Class<T>` or a type token when you need the type at runtime (Jackson's `TypeReference`).
- **PECS:** producer extends, consumer super. `Collections.copy(List<? super T> dest, List<? extends T> src)` is the canonical example.
- **Invariance:** `List<Integer>` is not a `List<Number>`; arrays are covariant and fail at runtime (`ArrayStoreException`), generics fail at compile time.

## Exceptions

| Kind | Use |
|---|---|
| Checked | Recoverable conditions the caller must handle (rare in modern code; they do not compose with lambdas) |
| Unchecked | Programming errors and most application errors; translate at boundaries |
| Errors | JVM problems (`OutOfMemoryError`, `StackOverflowError`); do not catch except at the very top to log |

Rules: never swallow; wrap with cause (`new ServiceException("...", e)`); use try-with-resources (suppressed exceptions are kept); do not use exceptions for control flow in hot paths (stack trace capture is costly); in Spring, a checked exception does **not** roll back a `@Transactional` method by default.

## Streams

```java
record Sale(String region, String product, long amount) {}

static Map<String, Long> totalByRegion(List<Sale> sales) {
    return sales.stream().collect(Collectors.groupingBy(Sale::region, TreeMap::new, Collectors.summingLong(Sale::amount)));
}
static Map<String, Optional<Sale>> biggestSalePerRegion(List<Sale> sales) {
    return sales.stream().collect(Collectors.groupingBy(Sale::region,
        Collectors.maxBy(Comparator.comparingLong(Sale::amount))));
}
static Map<Boolean, List<String>> partitionBig(List<Sale> sales, long threshold) {
    return sales.stream().collect(Collectors.partitioningBy(s -> s.amount() >= threshold,
        Collectors.mapping(Sale::product, Collectors.toList())));
}
/** Java 16+ toList() returns an unmodifiable list; Collectors.toList() makes no such promise. */
static List<String> topProducts(List<Sale> sales, int k) {
    return sales.stream().sorted(Comparator.comparingLong(Sale::amount).reversed())
        .limit(k).map(Sale::product).toList();
}
```

Streams are lazy pipelines: nothing runs until a terminal operation. Know `groupingBy` with downstream collectors, `partitioningBy`, `toMap` with a merge function (it throws on duplicate keys otherwise), `flatMap`, and that `parallel()` uses the common ForkJoinPool (rarely a good idea in a server; it shares threads with everything else and blocks badly on I/O).

## Quick check

:::q[mid] What happens if you use a mutable object as a HashMap key and then change it?
Its hash code changes, but the entry stays in the bucket for the old hash. `get` with the same object looks in the new bucket and misses; the entry is effectively leaked and `containsKey` returns false. Use immutable keys.
:::

:::q[mid] Why can't you create a generic array, and how does ArrayList manage?
Arrays know their component type at runtime and check stores; with erasure, `new T[]` cannot know `T`, so the check would be unsound. `ArrayList` stores an `Object[]` internally and casts on the way out (unchecked but safe because only `E` values go in).
:::

:::q[senior] Your team debates checked vs unchecked exceptions for a new service layer. What do you recommend?
Unchecked for almost everything: checked exceptions leak implementation details through signatures, do not work with lambdas and streams, and get wrapped or swallowed in practice. Model expected business outcomes as return types (a sealed `Result`, `Optional`) where the caller must decide, and use a small hierarchy of unchecked domain exceptions mapped to HTTP responses in one place (`@ControllerAdvice`).
:::

:::q[senior] When is `parallelStream()` appropriate?
CPU-bound work on large in-memory data with no shared mutable state, cheap splitting (arrays, `ArrayList`, ranges, not `LinkedList` or I/O sources), and where using the common pool will not starve other work, typically in batch jobs, not request handling. Measure; for small inputs the overhead dominates. For I/O fan-out use virtual threads or `CompletableFuture` with a dedicated executor.
:::
