# Strings, numbers and dates

Small types cause expensive bugs: money in `double`, `==` on `Integer`, a report that is an hour out twice a year. These are common screening questions and common production incidents.

## Numbers

```java
static List<Boolean> numberTraps() {
    Integer a = 127, b = 127, c = 1000, d = 1000;
    return List.of(
        a == b,                                                       // true: Integer cache covers -128..127
        c == d,                                                       // false here: two objects, use equals
        0.1 + 0.2 == 0.3,                                             // false: binary floating point
        new BigDecimal("1.0").equals(new BigDecimal("1.00")),         // false: equals compares scale too
        new BigDecimal("1.0").compareTo(new BigDecimal("1.00")) == 0, // true: compareTo compares value
        Integer.MAX_VALUE + 1 == Integer.MIN_VALUE,                   // true: silent overflow
        Math.abs(Integer.MIN_VALUE) < 0);                             // true: no positive counterpart
}
```

| Trap | Rule |
|---|---|
| `Integer` with `==` | Compare with `equals`, or unbox. Values from -128 to 127 are cached, so tests with small numbers pass and production fails |
| Unboxing `null` | `int x = map.get(key)` throws `NullPointerException` when the key is missing |
| `Integer` in a ternary | `flag ? intValue : integerObject` unboxes, and fails on null |
| Overflow | Silent. Use `Math.addExact`, `multiplyExact`, or `long` |
| `int` product assigned to `long` | `long ms = days * 86_400_000` overflows before widening. Write `86_400_000L` |
| Negative remainder | `-7 % 3` is `-1`. Use `Math.floorMod` for bucket indexes |
| `NaN` | Not equal to itself. Use `Double.isNaN` |

## Money

Never use `double`. Two good options:

- **`long` minor units** (paise, cents): fast, exact, easy to store. Say which currency, because the number of decimals differs (JPY has 0, KWD has 3).
- **`BigDecimal`** for rates, tax and division. Build it from a string or `BigDecimal.valueOf`; `new BigDecimal(0.1)` copies the binary error. Division without a scale and `RoundingMode` throws if the result does not terminate.

`BigDecimal.equals` includes the scale, so `1.0` and `1.00` are different `HashMap` keys. Compare with `compareTo`, or normalise with `setScale` or `stripTrailingZeros` first.

Splitting a bill is the standard follow-up. Divide, then hand out the remainder so that the parts add up to the total:

```java
/** Split an amount without losing a paisa: give the remainder to the first shares. */
static List<Long> split(long minorUnits, int people) {
    long base = minorUnits / people, extra = minorUnits % people;
    return LongStream.range(0, people).map(i -> i < extra ? base + 1 : base).boxed().toList();
}
```

## Strings

| Question | Answer |
|---|---|
| Why immutable? | Safe to share between threads and to pool, stable as map keys (the hash is cached), and safe for security checks such as file paths |
| `new String("a") == "a"` | `false`. Literals are pooled, `new` makes another object, `intern()` returns the pooled one |
| Where is the pool? | On the heap, so unused interned strings can be collected |
| `StringBuilder` or `StringBuffer`? | `StringBuilder`. `StringBuffer` synchronises every call and is rarely useful |
| `+` in a loop | Creates a new string each time, O(n²) in total. One expression outside a loop is fine |
| Passwords | Often kept in `char[]` so they can be wiped, since a `String` stays until it is collected |

### Characters, code points and bytes

`length()` counts UTF-16 units, not what a person sees. `"é"` has length 1 and 2 bytes in UTF-8. `"😀"` has length 2 and is one code point. Use `codePoints()` when you process text, and a `BreakIterator` for user-visible characters.

Always name the charset when converting: `getBytes(StandardCharsets.UTF_8)`. Since Java 18 the default is UTF-8 on every platform; before that it depended on the machine.

## Dates and times

| Type | Meaning | Use for |
|---|---|---|
| `Instant` | A point on the UTC timeline | Timestamps, logs, database columns |
| `LocalDate` | A date with no zone | Birthdays, due dates |
| `LocalDateTime` | Date and time with **no zone** | Not a point in time. Rarely what you want for events |
| `ZonedDateTime` | Local time plus zone rules | Showing times; "9 AM in New York every day" |
| `OffsetDateTime` | Local time plus fixed offset | API payloads (ISO 8601) |
| `Duration` / `Period` | Seconds / calendar units | Timeouts / "one month later" |

```java
static List<String> dates() {
    ZoneId ny = ZoneId.of("America/New_York");
    ZonedDateTime before = ZonedDateTime.of(2026, 3, 7, 12, 0, 0, 0, ny);   // clocks go forward that night
    return List.of(
        before.plus(Period.ofDays(1)).toLocalTime().toString(),             // same wall-clock time
        before.plus(Duration.ofDays(1)).toLocalTime().toString(),           // exactly 24 hours later
        LocalDate.of(2026, 1, 31).plusMonths(1).toString());                // clamped to the end of February
}
/** Inject a Clock so that time-dependent code can be tested. */
static boolean expired(Instant expiresAt, Clock clock) { return !clock.instant().isBefore(expiresAt); }
```

`dates()` returns `12:00`, `13:00` and `2026-02-28`. Across a daylight saving change, "plus one day" and "plus 24 hours" are different.

- **Store past events as `Instant`.** For future local events (a meeting at 9:00 next June), store the local time **and the zone id**, because governments change the rules.
- `java.time` types are immutable and thread safe. `SimpleDateFormat` is neither: a shared static one gives wrong dates under load. Use `DateTimeFormatter`.
- In format patterns, `yyyy` is the calendar year and `YYYY` is the week-based year. `YYYY` gives the wrong year around New Year.
- Measure elapsed time with `System.nanoTime()`. `currentTimeMillis()` can jump when the clock is adjusted.

## Quick check

:::q[mid] `Integer a = 127, b = 127; a == b` is true, but with 1000 it is false. Why?
Autoboxing calls `Integer.valueOf`, which returns cached objects for -128 to 127. `==` compares references, so small values match by accident. Larger values are normally separate objects. Use `equals` or `intValue()`.
:::

:::q[mid] How would you store a price in Java and in the database?
As a `long` number of minor units plus a currency code, or as `BigDecimal` mapped to `NUMERIC(p, s)`. Never `float` or `double`, because binary fractions cannot represent 0.1 exactly and the errors add up. Fix the rounding mode as a business decision and round once, at a defined step.
:::

:::q[senior] A daily job scheduled for 2:30 AM local time did not run one day in March. What happened?
Clocks went forward from 2:00 to 3:00, so 2:30 did not exist. In autumn the same time can happen twice. Schedule in UTC, or pick a local time outside the change window. Also make the job idempotent, so a double run is harmless.
:::

:::q[senior] How do you make code that depends on the current time testable?
Inject a `java.time.Clock` instead of calling `Instant.now()` directly. Production passes `Clock.systemUTC()`; tests pass `Clock.fixed(...)` or a mutable test clock. Expiry, rate limiting and scheduling can then be tested without sleeping.
:::

:::note Tested
The code on this page comes from `LanguageDemo.java` (Java 21) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official reference:** [Java Core Libraries guide, JDK 25](https://docs.oracle.com/en/java/javase/25/core/index.html).
