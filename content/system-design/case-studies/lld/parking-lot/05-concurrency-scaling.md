# Parking lot: concurrency and scaling

The interviewer's favourite follow-up: "Two cars arrive at two gates at the same moment and one spot is left. What happens?" Then: "Now it's 500 lots across a city."

## The race

```mermaid
sequenceDiagram
  participant G1 as Gate 1
  participant G2 as Gate 2
  participant S as Spot C-0-7 (FREE)
  G1->>S: isFree()? yes
  G2->>S: isFree()? yes
  G1->>S: assign(car A)
  G2->>S: assign(car B)
  Note over S: both tickets point at C-0-7
```

Any **check-then-act** on shared state (look for a free spot, then mark it taken) breaks under concurrency. The fix is to make "find and take" one atomic step.

## Options in a single process

| Approach | How | Trade-off |
|---|---|---|
| `synchronized park()` on the lot | One lock for everything | Correct and simple; serializes all gates. Fine for a single small lot; say why it is not the final answer |
| Lock per floor or per spot type | `ReentrantLock` per (floor, type) | More parallelism; careful lock ordering if a call takes several |
| Lock-free queue of free spots | `ConcurrentLinkedDeque.pollFirst()` per (floor, type) | Atomic take with no locks; what the implementation uses |
| CAS on spot status | `AtomicReference<SpotStatus>.compareAndSet(FREE, OCCUPIED)` | Works with a scan; retry on failure |

```java
// CAS variant: safe even if two threads find the same spot
boolean tryOccupy(ParkingSpot s) {
    return s.status.compareAndSet(SpotStatus.FREE, SpotStatus.OCCUPIED);
}
```

:::tip Say the invariant
"A spot moves from FREE to OCCUPIED in exactly one atomic operation, and only the thread that wins that operation creates a ticket." Then show where in your code that happens.
:::

## Exits and payments

- Same pattern for tickets: claim the ticket atomically (remove from the active map, or CAS its status from ACTIVE to PAYING), then charge, then release the spot.
- If payment fails, put the ticket back (or CAS back to ACTIVE).
- Payment calls are slow and remote: never hold a lock while calling the payment provider.
- Use an **idempotency key** (the ticket id) with the payment provider so a retried request after a timeout does not charge twice.

## With a database (the realistic version)

Gates are separate devices talking to a backend; state lives in a database. The atomic step becomes a conditional write.

```sql
-- Claim any free compact spot on the lowest floor; SKIP LOCKED lets gates not wait on each other
WITH s AS (
  SELECT id FROM spots
  WHERE lot_id = $1 AND type = 'COMPACT' AND status = 'FREE'
  ORDER BY floor, id
  LIMIT 1
  FOR UPDATE SKIP LOCKED
)
UPDATE spots SET status = 'OCCUPIED', vehicle_plate = $2
FROM s WHERE spots.id = s.id
RETURNING spots.id;
```

Alternatives: optimistic locking with a version column (`UPDATE ... WHERE id = ? AND version = ?`, retry if 0 rows), or a Redis set per (lot, type) of free spot ids with atomic `SPOP`, written back to the DB.

## Scaling to many lots (LLD to HLD)

```mermaid
flowchart LR
  G[Gate devices] --> API[Parking API]
  App[Driver app] --> API
  API --> AS[Allocation service]
  API --> TS[Ticket and billing service]
  AS --> R[(Redis: free spots per lot and type)]
  AS --> DB[(Postgres: spots, tickets<br/>sharded by lot_id)]
  TS --> DB
  TS --> PAY[Payment provider]
  AS -- spot events --> K[[Kafka]]
  K --> BOARD[Display boards and availability API]
  K --> AN[Analytics]
```

- **Shard by lot id.** A lot's spots and tickets never need cross-lot transactions, so each lot fits in one shard; contention stays local.
- **Availability counts** come from events (spot taken, spot freed) feeding a read model and display boards, which can be slightly stale.
- **Gates must work offline:** cache the lot's layout and issue tickets locally with ids that cannot collide (gate id + sequence, or ULID), then sync. Decide what to do if two offline gates pick the same spot: reconcile, and reassign the later one.
- **Reservations** add a RESERVED state with expiry; a scheduled job or TTL releases no-shows.

## Quick check

:::q[mid] Is making park() synchronized a good answer?
It is correct and a fine first step for one small lot, so say it. Then explain the cost: all gates serialize on one lock, including slow I/O. Improve by narrowing the critical section to the atomic "take a spot" step per floor and type, or by using lock-free structures, and never holding a lock during payment or printing.
:::

:::q[senior] Two exit gates read the same lost-and-found ticket. How do you prevent a double exit?
Claim the ticket atomically: CAS status ACTIVE to PAYING (or a conditional DB update `WHERE status = 'ACTIVE'`). Only the winner proceeds to pricing and payment; the loser gets "ticket already in use". On payment failure, CAS back to ACTIVE. Use the ticket id as the payment idempotency key.
:::
