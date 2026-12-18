# Design patterns for interviews

Interviewers don't want a catalogue; they want to see a pattern used where it removes a real `if` chain or a real coupling, and named in passing. This page lists the patterns that recur in LLD rounds, the smell each one fixes, and where it appears in the case studies.

## The ones that matter

| Pattern | Smell it fixes | Typical LLD use | In this hub |
|---|---|---|---|
| Strategy | `switch` on a type or mode to pick an algorithm | Pricing, allocation, dispatch, rate-limit algorithm, split rules | [Parking lot](#parking-patterns), [rate limiter](#lld-rate-limiter), [elevator](#lld-elevator) |
| Factory / factory method | `new ConcreteX()` scattered across callers | Payment processors, notification channels, vehicles | [Rate limiter](#lld-rate-limiter) (`TokenBucket::new`) |
| Builder | Constructors with many optional parameters | Requests, configs, immutable value objects | Any object with 4+ optional fields |
| Observer | Objects polling for changes, or knowing every consumer | Display boards, notifications, event listeners | [Parking lot](#parking-patterns) boards |
| State | Behaviour that changes with a status field, `if (status == ...)` everywhere | Vending machine, order lifecycle, elevator modes | [Elevator](#lld-elevator) modes follow-up |
| Decorator | Subclass explosion for combinations of features | Pricing add-ons, logging or caching wrappers, I/O streams | [Parking lot](#parking-patterns) pricing |
| Chain of responsibility | One method checking many independent rules | Validation pipelines, logger levels, approval flows | Logging framework |
| Command | Requests that need queueing, undo or replay | Elevator requests, text editor undo, job queues | [Elevator](#lld-elevator) inbox |
| Adapter | Third-party API doesn't match your interface | Payment gateways, legacy services | Payment providers |
| Facade | Callers coordinate many subsystems | `ParkingLot`, `BookingService` entry points | [Parking lot](#parking-model) |
| Singleton | Exactly one instance per process | Config, registry | Prefer DI; see [concurrency](#lld-concurrency) |

## SOLID in one line each

- **S**ingle responsibility: one reason to change per class (pricing changes don't touch allocation).
- **O**pen/closed: add behaviour by adding classes (a new strategy), not editing existing ones.
- **L**iskov: any implementation can replace its interface without surprising callers.
- **I**nterface segregation: small interfaces (`tryAcquire()`), not a `Manager` with 20 methods.
- **D**ependency inversion: high-level code depends on interfaces; implementations are injected.

## Composition over inheritance

Inheritance couples a subclass to its parent's internals and fixes behaviour at compile time. Composition (holding a strategy, a state, a decorator) lets behaviour change at runtime and combine freely. In interviews, `Vehicle` with a `VehicleType` enum plus data beats `Car extends Vehicle` with no behaviour; a `Car` that **has** a `ChargingCapability` beats `ElectricCar extends Car`.

## Anti-patterns interviewers notice

- **God class:** `ParkingLotManager` doing allocation, pricing, payment and printing.
- **Anaemic model:** entities with only getters and setters, all logic in "service" classes.
- **Pattern soup:** factories for classes that are created once, interfaces with one implementation that will never change.
- **Primitive obsession:** money as `double`, ids as raw strings everywhere; use small value types (`record Money(long minor, Currency c)`).
- **Stringly typed state:** `status = "PAID"` instead of an enum with guarded transitions.

## Quick check

:::q[mid] Strategy vs State: what's the difference?
Structurally similar: an object delegates to an interchangeable object. Strategy is chosen by the client or configuration and usually doesn't change during the object's life (a pricing rule). State is changed by the object itself as it transitions (a vending machine moving from `Idle` to `HasMoney` to `Dispensing`), and each state knows the next.
:::

:::q[senior] When would you not use a pattern?
When the variation it supports isn't real: one payment method that will never change doesn't need a factory and an interface. Patterns add indirection; they pay off only where the requirements or the interviewer signal change. Say "I'd add a Strategy here if pricing rules multiply" rather than building it up front.
:::
