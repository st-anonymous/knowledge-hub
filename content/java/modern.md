# Modern Java (17 to 27)

Interviewers at product companies increasingly expect Java 17+ idioms: records for data, sealed types with pattern matching for closed domain models, and knowing what Java 21 and 25 (the two most recent LTS releases) changed. The latest feature release is 27 (September 2026); the next LTS is planned to be 29 (September 2027). Use them in machine-coding rounds; they make code shorter and safer.

## What changed, LTS to LTS

| Release | Features worth using or naming |
|---|---|
| **17** (LTS) | Records, sealed classes, text blocks, `switch` expressions, pattern matching for `instanceof`, helpful NPE messages |
| **21** (LTS) | **Virtual threads**, pattern matching for `switch` and **record patterns**, sequenced collections (`getFirst`, `addFirst`, `reversed`), generational ZGC |
| 22 to 24 | Unnamed variables `_`, foreign function and memory API (final), stream gatherers (final in 24), class-file API, virtual threads no longer pin on `synchronized` (JEP 491, Java 24) |
| **25** (LTS) | Scoped values (final), flexible constructor bodies (statements before `super(...)`), module import declarations, compact source files and instance `main`, compact object headers (product), AOT method profiling |
| 26 | HTTP/3 in `HttpClient`, higher G1 throughput (JEP 522), AOT cache with any collector including ZGC, warnings when reflection changes a `final` field (JEP 500), Applet API removed |
| 27 | **G1 is the default collector everywhere** (JEP 523), **compact object headers on by default** (JEP 534), post-quantum hybrid key exchange for TLS 1.3, JFR redaction of secrets |

Structured concurrency is still a preview in 27 (its seventh), as are primitive types in patterns and lazy constants; mention them as the direction, not as production API.

## Records

Use records for DTOs, value objects, map keys, events and multi-value returns. Validate and normalise in the **compact constructor**; defensively copy mutable components so the record really is immutable.

```java
/** Records: immutable data carriers. Validate and normalise in the compact constructor; copy mutable inputs. */
record Money(long minor, String currency) {
    Money {
        if (minor < 0) throw new IllegalArgumentException("negative");
        currency = currency.toUpperCase(Locale.ROOT);
    }
    Money plus(Money o) {
        if (!currency.equals(o.currency)) throw new IllegalArgumentException("currency mismatch");
        return new Money(minor + o.minor, currency);
    }
}
record Order(String id, List<String> items) {
    Order { items = List.copyOf(items); }                  // defensive copy: the record stays immutable
}
```

:::warn Record gotchas
- `equals`/`hashCode` use **all** components; arrays compare by reference (wrap or override).
- Records are shallowly immutable: a `List` component can still be mutated unless you copy it with `List.copyOf`.
- JPA entities should not be records (entities need mutability, a no-arg constructor and identity semantics); records work well as projections and DTOs.
:::

## Sealed types and pattern matching

A sealed interface lists all its implementations, so a `switch` over it can be **exhaustive** without `default`. Adding a new subtype breaks compilation everywhere it is not handled, which is exactly what you want in a domain model (payment states, commands, events).

```java
/** Sealed hierarchy + record patterns: the compiler checks the switch is exhaustive, no default needed. */
sealed interface Shape permits Circle, Rect, Tri {}
record Circle(double r) implements Shape {}
record Rect(double w, double h) implements Shape {}
record Tri(double b, double h) implements Shape {}

static double area(Shape s) {
    return switch (s) {
        case Circle(double r) -> Math.PI * r * r;
        case Rect(double w, double h) when w == h -> w * w;          // guard
        case Rect(double w, double h) -> w * h;
        case Tri(double b, double h) -> 0.5 * b * h;
    };
}
```

The same idea gives a typed `Result` for expected failures (validation, parsing), keeping exceptions for bugs and infrastructure errors:

```java
/** A sealed Result type: errors as values for expected failures, exceptions for bugs. */
sealed interface Result<T> permits Ok, Err {}
record Ok<T>(T value) implements Result<T> {}
record Err<T>(String reason) implements Result<T> {}

static Result<Integer> parsePort(String s) {
    try {
        int p = Integer.parseInt(s.strip());
        return (p > 0 && p < 65536) ? new Ok<>(p) : new Err<>("out of range: " + p);
    } catch (NumberFormatException e) { return new Err<>("not a number: " + s); }
}
static String describe(Result<Integer> r) {
    return switch (r) {
        case Ok<Integer>(Integer v) -> "port " + v;
        case Err<Integer>(String why) -> "invalid (" + why + ")";
    };
}
```

## Newer APIs you should reach for

```java
/** Java 21 sequenced collections, text blocks, Optional done right, String helpers. */
static String newerApis() {
    List<Integer> xs = new ArrayList<>(List.of(1, 2, 3));
    xs.addFirst(0);                                                // SequencedCollection (Java 21)
    int last = xs.getLast();
    LinkedHashMap<String, Integer> lhm = new LinkedHashMap<>();
    lhm.put("a", 1); lhm.put("b", 2);
    var firstEntry = lhm.firstEntry();                             // SequencedMap
    String json = """
        {"first": %d, "last": %d, "key": "%s"}
        """.formatted(xs.getFirst(), last, firstEntry.getKey()).strip();
    String name = Optional.ofNullable(System.getenv("NO_SUCH_VAR_XYZ")).map(String::strip).orElse("default");
    return json + " " + name + " " + "  padded ".isBlank() + " " + "ab".repeat(2);
}
```

## Virtual threads in one paragraph

Virtual threads (Java 21) are cheap threads scheduled by the JVM onto a few carrier threads; blocking I/O unmounts them instead of blocking an OS thread. They let you write simple blocking code (JDBC, HTTP clients) at high concurrency. They do not make CPU-bound work faster, and limited resources (a 50-connection DB pool) still need limits (a semaphore), not more threads. Full detail: [Virtual threads and structured concurrency](#java-virtual-page).

## Quick check

:::q[mid] Record or Lombok @Value?
Records are a language feature: no annotation processor, canonical constructor, deconstruction in record patterns, well understood by frameworks (Jackson, Spring binding). Lombok still helps for builders with many optional fields and mutable entities. For new value types, records.
:::

:::q[mid] Why is exhaustiveness checking on sealed types valuable?
When a new case is added (a new payment state), the compiler flags every switch that does not handle it. With an open hierarchy and `default`, the new case silently falls into the default branch and becomes a production bug.
:::

:::q[senior] You are upgrading a large Spring service from Java 17 to 21 or 25. What do you check and what do you gain?
Check: framework versions (Spring Boot 3.2+ for virtual threads support, 3.5/4.x for 25), libraries using internal APIs or old bytecode tooling (ASM, Byte Buddy, Lombok versions), removed or deprecated APIs (Security Manager is gone in 24, finalisation deprecated), GC flag changes, container images. Gains: virtual threads for blocking I/O (`spring.threads.virtual.enabled=true`), generational ZGC, compact object headers on 25, startup gains with AOT caches, and language features. Roll out behind a canary with GC and latency dashboards.
:::
