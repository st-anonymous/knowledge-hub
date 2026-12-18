# Parking lot: requirements and scope

"Design a parking lot" is deliberately vague. The first five minutes decide the interview: ask questions, write down the agreed scope, and say what you are leaving out.

:::tip How the 45 minutes usually go
5 min requirements, 10 min entities and class diagram, 5 min key patterns, 15 min code for the core flow, 10 min concurrency and extensions.
:::

## Clarifying questions to ask

| Question | Typical answer | Why it matters |
|---|---|---|
| One lot or many? | One lot, multiple floors | Many lots turns it into an HLD problem |
| Vehicle types? | Motorcycle, car, truck (maybe EV) | Drives the spot types and fit rules |
| Spot types? | Small, compact, large, EV charging, disabled | Allocation rules |
| Can a small vehicle use a bigger spot? | Yes, if its own type is full | Allocation strategy |
| Entry and exit gates? | Several of each | Concurrency on spot assignment |
| How is the fee computed? | Hourly, per vehicle type, first hour flat | Pricing strategy |
| Payment methods? | Cash, card, UPI or wallet | Payment abstraction |
| Tickets or plate recognition? | Paper or digital ticket at entry | Ticket entity |
| Display boards? | Free spots per floor and type | Observer |
| Reservations? | Usually out of scope | Mention as an extension |

## Agreed scope (write this on the board)

**Functional**

1. The lot has multiple floors; each floor has spots of different types.
2. A vehicle enters through any entry gate and gets a ticket assigned to a suitable free spot.
3. A vehicle exits through any exit gate; the system computes the fee from the ticket, takes payment, frees the spot.
4. Fees depend on vehicle type and duration; pricing rules must be easy to change.
5. Display boards show free spots per floor and spot type.
6. Admin can add or remove floors and spots, and mark a spot out of service.

**Non-functional**

- Two gates must never assign the same spot (correctness under concurrency).
- Allocation should be fast: O(1) or O(log n), not a scan of every spot.
- Easy to extend: new vehicle types, spot types, pricing rules, payment methods.

**Out of scope (say it)** Reservations, multiple lots, plate recognition hardware, refunds, monthly passes. Offer them as extensions at the end.

## Core use cases

```mermaid
flowchart LR
  D((Driver)) --> E[Enter and get ticket]
  D --> X[Pay and exit]
  A((Admin)) --> M[Manage floors and spots]
  A --> R[Change pricing rules]
  S((Display board)) --> F[Show free spots]
```

## What interviewers are looking for

- You **drive** the scoping instead of waiting for requirements.
- Clean separation of responsibilities (no god `ParkingLot` class holding all logic).
- Extensibility through interfaces where change is likely: allocation, pricing, payment.
- You notice the concurrency problem without being asked.
- Working, readable code for the main flow.
