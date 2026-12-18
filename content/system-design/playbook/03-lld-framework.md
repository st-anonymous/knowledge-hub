# LLD and machine coding framework

LLD rounds reward a clear model and clean code more than cleverness. Machine coding adds a hard constraint: **it must run** by the end. The plan below works for both; machine coding just spends more of the time in the IDE.

## The plan

| Step | LLD (45 to 60 min) | Machine coding (90 min) |
|---|---|---|
| 1. Requirements and scope | 5 min | 5 to 10 min |
| 2. Entities and relationships | 10 min | 10 min |
| 3. Class diagram and interfaces | 10 min | 5 min, on paper |
| 4. Core code | 15 min | 50 to 60 min |
| 5. Concurrency, extensions, tests | 5 to 10 min | 10 min, plus a demo run |

## 1. Requirements and scope

- List the use cases as verbs: park, exit, pay; add expense, settle up.
- Ask about the parts most likely to change (pricing, allocation rules, payment methods): these become interfaces.
- Agree what is out of scope and write it down.
- For machine coding, ask about the input format (CLI commands, a driver class, tests) and whether persistence is needed (usually in-memory is fine).

## 2. Entities and relationships

Underline the nouns; keep those with identity or behaviour. For each, write one line of responsibility. Watch for:

- **God classes:** a `ParkingLot` or `Manager` that does everything. Split into services.
- **Anaemic hierarchies:** `Car extends Vehicle` with no behaviour. Prefer an enum plus data.
- **Missing value objects:** money, time ranges, coordinates deserve small immutable classes.

## 3. Class diagram and interfaces

Draw entities, then services, then the interfaces for things that vary (strategy), get created in many ways (factory or builder), or react to events (observer). Keep the diagram small: 8 to 15 boxes.

## 4. Core code

Write in this order so you always have something that runs:

1. Enums and value objects.
2. Entities with their invariants (a spot can't hold two vehicles).
3. Repositories as in-memory maps behind interfaces.
4. Services with the core use cases.
5. A driver (`main`) or tests that exercise the flows.

```java
// Skeleton that fits most LLD prompts
interface Repository<T, ID> { Optional<T> find(ID id); void save(T t); }

final class InMemoryRepository<T, ID> implements Repository<T, ID> {
    private final Map<ID, T> store = new ConcurrentHashMap<>();
    private final Function<T, ID> idOf;
    InMemoryRepository(Function<T, ID> idOf) { this.idOf = idOf; }
    public Optional<T> find(ID id) { return Optional.ofNullable(store.get(id)); }
    public void save(T t) { store.put(idOf.apply(t), t); }
}
```

:::tip Machine coding survival rules
Get one end-to-end flow running in the first 30 minutes, then widen. Commit to simple storage (maps). Handle invalid input with clear exceptions. Leave 10 minutes to run the demo and fix what breaks. Unfinished but well-structured code scores better than finished spaghetti, but not running at all is usually a reject.
:::

## 5. Concurrency, extensions, tests

- **Concurrency:** find every check-then-act on shared state and make it atomic (see [Parking lot concurrency](#parking-concurrency)).
- **Extensions:** walk through one or two likely changes and show which single class changes.
- **Tests:** name the edge cases even if you don't write them all.

## Patterns that come up most

| Pattern | Typical use in LLD prompts |
|---|---|
| Strategy | Pricing, allocation, split rules, scheduling algorithms |
| Factory | Creating vehicles, payment processors, notifications per channel |
| Builder | Objects with many optional fields (requests, configs) |
| Observer | Display boards, notifications on state change |
| State | Vending machine, elevator, order lifecycle |
| Decorator | Pricing add-ons, logging wrappers |
| Chain of responsibility | Logger levels, request validation pipelines |
| Singleton (carefully) | One instance per process, better via dependency injection |

## Quick check

:::q[mid] How do you decide which parts of an LLD get interfaces?
Put interfaces where the requirements or the interviewer suggest change: pricing rules, allocation or scheduling strategies, payment and notification channels, storage. Keep stable things (value objects, simple entities) concrete. Interfaces everywhere are as much a smell as none.
:::

:::q[mid] In machine coding, you have 20 minutes left and two features unfinished. What do you do?
Make sure the main flow runs end to end and the demo works. Finish the feature that matters more to the core use case; stub the other behind its interface with a clear TODO and explain how it would plug in. Spend the last 5 minutes walking the interviewer through the structure.
:::
