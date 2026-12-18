# Parking lot: patterns and key decisions

Name a pattern only where it solves a real change in the requirements. For the parking lot, three things are likely to change: **how a spot is chosen**, **how the fee is computed**, and **how payment happens**. Those get interfaces.

## Strategy: spot allocation

Different lots want different rules: nearest to the entrance, fill lower floors first, spread load across floors, keep EV spots for EVs.

```java
public interface SpotAllocationStrategy {
    Optional<ParkingSpot> allocate(Vehicle v, List<ParkingFloor> floors);
}

public final class LowestFloorFirst implements SpotAllocationStrategy {
    public Optional<ParkingSpot> allocate(Vehicle v, List<ParkingFloor> floors) {
        for (SpotType t : SpotFit.allowed(v.type()))      // preference order
            for (ParkingFloor f : floors) {
                Optional<ParkingSpot> s = f.takeSpot(t);    // atomic take
                if (s.isPresent()) return s;
            }
        return Optional.empty();
    }
}
```

Note the loop order: **type outer, floor inner** keeps a car out of a large spot while any compact spot exists anywhere. Swapping the loops gives "nearest floor first, even if a bigger spot". Either is defensible; state which you chose.

## Strategy: pricing

```java
public interface PricingStrategy {
    Money price(Ticket t, Instant exitTime);
}
```

Implementations: `HourlyPricing` (rate per vehicle type, rounded up per started hour), `FlatThenHourly` (first two hours flat), `WeekendPricing`. Compose them with a **decorator** for surcharges and discounts (`PeakHourSurcharge wraps HourlyPricing`), or with a **chain of rules** if the business adds many.

## Strategy (or factory): payment

```java
public interface PaymentProcessor { PaymentResult pay(Money amount); }

final class PaymentProcessorFactory {
    private final Map<PaymentMethod, PaymentProcessor> byMethod;
    PaymentProcessor forMethod(PaymentMethod m) { return byMethod.get(m); }
}
```

New method (UPI, wallet) means a new class plus one registry entry; nothing else changes. That is the **open/closed principle** in practice.

## Observer: display boards

Floors publish "free count changed for type T" and boards subscribe. Entry gates can also subscribe to show "Lot full". This keeps floors unaware of how many boards exist or what they display.

```java
interface SpotListener { void onFreeCountChanged(int floor, SpotType t, int free); }
```

## State: ticket and spot lifecycle

```mermaid
stateDiagram-v2
  [*] --> ACTIVE: issued at entry
  ACTIVE --> PAID: payment ok
  ACTIVE --> LOST: driver lost ticket
  LOST --> PAID: lost-ticket fee paid
  PAID --> [*]: exit gate opens
```

For two or three states, an enum plus guarded transitions in the class is enough. Reach for the full **State pattern** (a class per state) only if behaviour per state grows, for example a spot with `FREE`, `RESERVED`, `OCCUPIED`, `MAINTENANCE` and different rules in each.

## Singleton: should `ParkingLot` be one?

Classic answers make `ParkingLot` a singleton. A better answer: there is one instance **per process**, created and injected at startup (dependency injection), not a global `getInstance()`. Singletons hide dependencies and make tests hard, and if the system ever manages several lots the singleton has to be undone.

## Factory: building the lot

A `ParkingLotBuilder` or factory reads a layout (floors, spot counts per type) from config and creates floors and spots. Keeps construction noise out of the domain classes.

## SOLID checklist to mention

| Principle | Where it shows |
|---|---|
| Single responsibility | Floor manages spots; pricing computes fees; gates only accept requests |
| Open/closed | New pricing, allocation or payment = new class |
| Liskov | Any `PricingStrategy` can replace another |
| Interface segregation | Small interfaces: one method each |
| Dependency inversion | `ParkingLot` depends on interfaces, implementations injected |

## Quick check

:::q[mid] Why not use inheritance for vehicles (Car, Truck, Motorcycle)?
They have no different behaviour, only a different size class. A `VehicleType` enum plus a data table of allowed spots is simpler and extends by adding a line. Use subclasses only if types gain distinct behaviour (an EV needing a charging session, say), and even then composition (a `ChargingRequirement`) is often cleaner.
:::

:::q[mid] Where would you apply the decorator pattern here?
Pricing add-ons: a base `HourlyPricing` wrapped by `PeakHourSurcharge`, `MemberDiscount` or `EvChargingFee`, each adding or adjusting the amount. You can stack them per lot without combinatorial subclasses.
:::
