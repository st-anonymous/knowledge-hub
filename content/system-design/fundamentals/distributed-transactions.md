# Distributed transactions

Once data lives in more than one service or database, a single ACID transaction no longer covers a business operation. The senior skill is choosing between avoiding the problem (better boundaries), atomic commit (2PC), and compensation (sagas), and making every step idempotent.

## First, avoid it

- Put data that must change atomically in **one service and one database**. Many "distributed transaction" problems are boundary problems.
- Use **one shard key** so related rows live together.
- Accept **eventual consistency** with a clear user-facing state ("payment pending").

## Two-phase commit (2PC)

```mermaid
sequenceDiagram
  participant C as Coordinator
  participant A as Participant A
  participant B as Participant B
  C->>A: prepare
  C->>B: prepare
  A-->>C: yes (locks held, durable)
  B-->>C: yes
  C->>C: write COMMIT decision to log
  C->>A: commit
  C->>B: commit
```

| Pros | Cons |
|---|---|
| Atomic across resources | Blocking: if the coordinator dies after prepare, participants hold locks until it recovers |
| Familiar ACID semantics | Latency of two round trips plus forced log writes |
| Supported by XA, databases internally | All participants must support it; poor fit across services and third parties |

Where it is used well: inside a database (Spanner and CockroachDB run 2PC over Raft groups, so the coordinator itself is replicated), and in Kafka transactions. Across microservices it is usually avoided.

## Sagas

A saga is a sequence of local transactions; each has a **compensating action** that semantically undoes it if a later step fails.

| Step | Action | Compensation |
|---|---|---|
| 1 | Create order (PENDING) | Cancel order |
| 2 | Reserve inventory | Release inventory |
| 3 | Charge payment | Refund payment |
| 4 | Confirm order | (none: pivot point) |

**Choreography** (services react to each other's events) vs **orchestration** (a coordinator tells each service what to do):

| | Choreography | Orchestration |
|---|---|---|
| Control flow | Implicit in event subscriptions | Explicit in the orchestrator (state machine) |
| Coupling | Low between services | Services depend on the orchestrator's commands |
| Visibility | Hard to see the whole flow | Easy: one place shows saga state |
| Best for | 2 to 3 steps | Longer flows, timeouts, complex compensation |
| Tools | Kafka events | Temporal, AWS Step Functions, Camunda, custom state machine |

### Saga pitfalls

- **No isolation:** other transactions see intermediate states (inventory reserved but payment not taken). Countermeasures: semantic locks (a PENDING status others respect), commutative updates, re-reading values before acting.
- **Compensations must be idempotent and retryable,** and can't always restore the past (an email already sent; use a follow-up email).
- **Pivot transaction:** after the step that can't be compensated (payment captured, item shipped), only forward recovery is possible: retry until success.

## Transactional outbox

Solves the dual write between a database and a message broker.

1. In the business transaction, also insert the event into an `outbox` table.
2. A relay (CDC with Debezium, or a poller) publishes outbox rows to the broker.
3. Consumers deduplicate by event id because the relay is at-least-once.

The **inbox** pattern is the consumer-side mirror: record received message ids in the same transaction as the effect.

## Idempotency keys for APIs

For operations a client may retry (payments, orders):

1. Client generates a key (UUID) per logical operation and sends it in a header.
2. Server stores `(key, request hash, status, response)` in a table with a unique constraint, in the same transaction as the operation.
3. A retry with the same key returns the stored response; a different request body with the same key is rejected.
4. Keys expire after a window (for example 24 hours).

## Quick check

:::q[mid] Why are sagas preferred over 2PC between microservices?
2PC holds locks across services during the protocol and blocks if the coordinator fails, coupling the availability of every participant. Many services and third-party APIs can't take part in 2PC at all. Sagas use local transactions and compensations, so each service stays independently available, at the cost of no isolation and the need for compensation logic.
:::

:::q[senior] Design the checkout saga for order, inventory and payment. What happens if the refund itself fails?
Orchestrated saga: create order PENDING, reserve inventory with a TTL, authorize payment, confirm order, then capture. On payment failure release inventory and cancel the order. If a compensation like a refund fails, it is retried with backoff (idempotent via a refund key); compensations must eventually succeed, and after a retry limit they go to a manual-resolution queue with alerting. The saga state is persisted so a crashed orchestrator resumes where it stopped.
:::

:::q[senior] How do you guarantee an "OrderPlaced" event is published if and only if the order is saved?
Transactional outbox: write the order and the event row in one local transaction; a relay publishes from the outbox (CDC on the WAL is preferred: no polling load, ordered). Publishing is at-least-once, so consumers dedupe by event id. Publishing directly after commit can lose the event on a crash; publishing before commit can announce an order that rolls back.
:::
