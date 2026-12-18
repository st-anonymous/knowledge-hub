# Ticket booking at scale

Design a system like an event or movie ticketing platform for a high-demand on-sale: millions of users arrive at the same minute for tens of thousands of seats. The [LLD version](#lld-movie-booking) covers the seat-hold logic in one process; this page is about doing it under a flash crowd without overselling and without melting down.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Browse events, see a live seat map | **Never sell a seat twice** (strong consistency on seats) |
| Hold seats for a few minutes during checkout | Survive 100× normal traffic at on-sale time |
| Pay and confirm; release holds on timeout | Fairness: first come, first served, bots limited |
| Waiting room for hot events | Seat map can be slightly stale; booking cannot |
| Tickets delivered and verifiable at entry | Payment failures never leave seats locked forever |

## 2. Estimates

- Hot on-sale: 2M users in the first 10 minutes for 50k seats. Only 50k bookings can succeed; most traffic is reads and retries.
- Seat map reads: if each user polls every 5 s, 400k reads per second at peak. This must come from cache or a push channel, never the seat database.
- Booking writes: bounded by the waiting room to what the payment and seat services can handle, say 2k holds per second.

## 3. Design

```mermaid
flowchart LR
  U[Users] --> CDN[CDN: static pages, event info]
  U --> WR[Waiting room: queue tokens]
  WR -->|admitted token| GW[API gateway: auth, rate limit, bot checks]
  GW --> MAP[Seat map service]
  MAP --> CACHE[(Redis: seat availability bitmap)]
  GW --> HOLD[Booking service]
  HOLD --> DB[(Postgres: seats, holds, orders)]
  HOLD --> PAY[Payment service]
  PAY --> PSP[PSP]
  HOLD --> K[Kafka: booking events]
  K --> MAP
  K --> TIX[Ticket issuing and notifications]
  EXP[Hold expiry worker] --> DB
```

### Waiting room

A virtual queue in front of everything for hot events. Users get a signed token with their position; the system admits N users per second, matched to booking capacity. Admitted tokens are short-lived and required by the booking API. This turns an unbounded spike into a steady, fair flow and is the single most important box in this design. Randomise positions for users who arrive before opening to remove the advantage of refreshing early.

### Holding seats without overselling

The seat row is the source of truth. A hold is a conditional update in one transaction:

```sql
UPDATE seats
SET status = 'HELD', hold_id = :hold, held_until = now() + interval '10 minutes'
WHERE event_id = :e AND seat_id = ANY(:seats) AND status = 'AVAILABLE';
-- succeed only if the row count equals the number of seats requested, else roll back
```

All-or-nothing for a group of seats, no lost updates, and no distributed lock needed. Partition seat tables by event so one hot event does not contend with others; within an event, contention is only on the same seats, which is inherent. See [Postgres locking](#pg-transactions).

An alternative for extreme events is to keep seat state in Redis with a Lua script doing the check-and-set atomically, and write to Postgres asynchronously. Faster, but now Redis durability and failover decide whether you oversell. Mention it as a trade-off, and prefer the database unless numbers force otherwise.

### Hold expiry

`held_until` on the row makes expiry correct even if the worker is late: a booking query treats `HELD` with `held_until < now()` as available. The expiry worker cleans up and publishes "released" events so the seat map updates.

### Payment and confirmation

Checkout creates an order with an idempotency key and calls the payment service ([payment design](#hld-payments)). On success, a transaction moves the seats from `HELD` with the matching `hold_id` to `SOLD`, only if the hold is still valid. If payment succeeds after the hold expired and the seat was resold, refund automatically: rare but must be designed. Use the outbox pattern to publish "booked" events.

### Seat map at scale

The map does not need to be exact. Keep an availability bitmap per event section in Redis, updated from booking events, and push changes to clients over WebSocket or SSE, or let them poll the cache. A user who clicks a seat that just went gets a clear error and a refreshed map.

## 4. Deep dives

- **Bots and scalpers:** per-account and per-card limits, CAPTCHA or device checks at the waiting room, verified-fan presales.
- **Hot partition:** one event is one hot key everywhere. Pre-scale for announced on-sales, pre-warm caches, and keep the hot event on dedicated capacity.
- **Failure:** if the payment provider slows, the waiting room admits fewer users. Holds expire, seats return. Never hold seats past the payment timeout plus a margin.
- **Tickets:** signed QR codes (event, seat, ticket id, signature) verifiable offline at the gate, with a revocation list synced before doors open.

## Follow-up questions

:::q[senior] Two users click the same seat in the same millisecond. What happens?
Both send a hold request; both run the conditional update. The database serialises updates to that row: the first sets `HELD`, the second finds `status = 'AVAILABLE'` false and updates zero rows, so its transaction rolls back and the user sees "seat just taken". No lock service needed.
:::

:::q[senior] Why not use a distributed lock in Redis per seat?
It adds a second source of truth and the classic lock problems (expiry during a GC pause, failover losing the lock). The conditional update on the seat row is already an atomic compare-and-set on the authoritative data. Use locks only where there is no single row to guard.
:::

:::q[senior] How do you size the waiting room's admission rate?
From the bottleneck downstream: the number of holds per second the seat database and payment provider sustain with headroom. Make it adjustable at runtime and drive it from error rate and latency, like a feedback loop, so the system slows admissions before it fails.
:::

:::q[mid] A user holds seats and closes the browser. What happens?
The hold expires at `held_until`. Correctness does not depend on the expiry worker running on time, because the booking query treats expired holds as available. The worker only cleans up and updates the map.
:::

:::q[senior] How would you handle a stadium with general admission plus assigned seats?
Assigned seats as rows as above. General admission as a counter per zone with a conditional decrement (`UPDATE zone SET left = left - :n WHERE left >= :n`), which is a single hot row. If that row is too hot, split the inventory into several sub-counters and pick one at random, merging when they run low.
:::
