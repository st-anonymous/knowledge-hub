# Parking lot: domain model and class diagram

Find the nouns in the requirements, keep those with behaviour or identity, and give each one a single responsibility.

## Entities

| Class | Responsibility |
|---|---|
| `ParkingLot` | Facade: entry point for park and exit. Owns floors, gates and services. |
| `ParkingFloor` | Holds spots of one floor, tracks free spots per type. |
| `ParkingSpot` | One spot: id, type, floor, current vehicle, status. |
| `Vehicle` | Plate number and `VehicleType`. |
| `Ticket` | Issued at entry: id, vehicle, spot, entry time, exit time, status. |
| `EntryGate` / `ExitGate` | Where requests come in. Thin: delegate to services. |
| `SpotAllocationStrategy` | Interface: choose a free spot for a vehicle. |
| `PricingStrategy` | Interface: compute the fee for a ticket. |
| `PaymentProcessor` | Interface per payment method. |
| `DisplayBoard` | Observer of spot changes; shows free counts. |

## Enums

```java
enum VehicleType { MOTORCYCLE, CAR, TRUCK, ELECTRIC_CAR }
enum SpotType    { SMALL, COMPACT, LARGE, EV }
enum SpotStatus  { FREE, OCCUPIED, OUT_OF_SERVICE }
enum TicketStatus{ ACTIVE, PAID, LOST }
```

## Class diagram

```mermaid
classDiagram
  class ParkingLot {
    -List~ParkingFloor~ floors
    -SpotAllocationStrategy allocation
    -PricingStrategy pricing
    -TicketRepository tickets
    +park(Vehicle) Ticket
    +exit(ticketId, PaymentMethod) Receipt
  }
  class ParkingFloor {
    -int number
    -Map~SpotType,FreeSpots~ free
    +takeSpot(SpotType) Optional~ParkingSpot~
    +release(ParkingSpot)
    +freeCount(SpotType) int
  }
  class ParkingSpot {
    -String id
    -SpotType type
    -SpotStatus status
    -Vehicle vehicle
    +assign(Vehicle)
    +release()
  }
  class Vehicle {
    -String plate
    -VehicleType type
  }
  class Ticket {
    -String id
    -Vehicle vehicle
    -ParkingSpot spot
    -Instant entryTime
    -Instant exitTime
    -TicketStatus status
  }
  class SpotAllocationStrategy {
    <<interface>>
    +allocate(Vehicle, List~ParkingFloor~) Optional~ParkingSpot~
  }
  class NearestFirstStrategy
  class PricingStrategy {
    <<interface>>
    +price(Ticket, Instant) Money
  }
  class HourlyPricing
  class PaymentProcessor {
    <<interface>>
    +pay(Money) PaymentResult
  }
  class CardPayment
  class CashPayment
  class DisplayBoard {
    +onSpotChanged(floor, type, freeCount)
  }

  ParkingLot "1" *-- "many" ParkingFloor
  ParkingFloor "1" *-- "many" ParkingSpot
  ParkingLot --> SpotAllocationStrategy
  ParkingLot --> PricingStrategy
  ParkingLot ..> PaymentProcessor
  Ticket --> Vehicle
  Ticket --> ParkingSpot
  SpotAllocationStrategy <|.. NearestFirstStrategy
  PricingStrategy <|.. HourlyPricing
  PaymentProcessor <|.. CardPayment
  PaymentProcessor <|.. CashPayment
  ParkingFloor ..> DisplayBoard : notifies
```

## Vehicle to spot fit

| Vehicle | Allowed spots, in order of preference |
|---|---|
| Motorcycle | SMALL, COMPACT, LARGE |
| Car | COMPACT, LARGE |
| Electric car | EV, COMPACT, LARGE |
| Truck | LARGE |

Keep this as **data** (a map from `VehicleType` to an ordered list of `SpotType`), not as `if` chains or a class per vehicle. Adding a van is then one line.

## Key modelling decisions

**Vehicle as a class with a type, not a hierarchy.** `Car extends Vehicle` adds classes with no behaviour. Use subclasses only if types truly behave differently. Say this out loud: interviewers like the reasoning either way.

**Free spots per floor and type in a queue or set.** Scanning every spot on every entry is O(n). Keeping `Map<SpotType, Deque<ParkingSpot>>` per floor makes allocation O(floors × types), effectively constant.

**Ticket holds spot and times; fee is computed at exit.** Do not store the fee on entry, pricing may change and duration is unknown.

**`ParkingLot` is a facade, not a god class.** It wires services together; allocation, pricing and payment live behind their own interfaces.

## Main flows

```mermaid
sequenceDiagram
  participant G as EntryGate
  participant L as ParkingLot
  participant A as AllocationStrategy
  participant F as ParkingFloor
  participant T as TicketRepository
  G->>L: park(vehicle)
  L->>A: allocate(vehicle, floors)
  A->>F: takeSpot(COMPACT)
  F-->>A: spot C-2-14
  A-->>L: spot
  L->>T: save(new Ticket)
  L-->>G: ticket
```

```mermaid
sequenceDiagram
  participant G as ExitGate
  participant L as ParkingLot
  participant P as PricingStrategy
  participant Pay as PaymentProcessor
  participant F as ParkingFloor
  G->>L: exit(ticketId, CARD)
  L->>P: price(ticket, now)
  P-->>L: amount
  L->>Pay: pay(amount)
  Pay-->>L: success
  L->>F: release(spot)
  L-->>G: receipt
```
