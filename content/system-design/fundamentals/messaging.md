# Messaging and async patterns

Moving work off the request path buys latency, resilience and decoupling, at the cost of eventual consistency and harder debugging. Senior answers show how retries, idempotency, ordering and backpressure fit together, and when *not* to go async.

## Sync vs async

| Use synchronous calls when | Use async messaging when |
|---|---|
| The caller needs the answer to continue (auth, price check) | The work can finish later (emails, thumbnails, indexing) |
| Strong consistency across the call is required | Several consumers react to one event |
| Low fan-out and the dependency is reliable | Load is bursty and needs buffering |
| Simplicity matters more than decoupling | The producer must not fail when the consumer is down |

## Queue vs log

| | Queue (RabbitMQ, SQS) | Log (Kafka, Kinesis, Pulsar) |
|---|---|---|
| Consumption | Competing consumers; message removed on ack | Consumer groups read independently; data retained |
| Replay | No | Yes, by offset or time |
| Ordering | Per queue (weak with many consumers); FIFO queues limited | Per partition |
| Per-message features | Delays, priorities, TTL, dead lettering, routing | Minimal; built in the application |
| Scale | Scale consumers freely | Parallelism capped at partition count |
| Fits | Task queues, jobs | Event streams, CDC, many subscribers, stream processing |

See [Kafka](#kafka-overview) for the log in depth.

## Delivery semantics

At-least-once delivery with idempotent consumers is the default for real systems. Exactly-once **processing** is possible inside one system (Kafka transactions) or with idempotent and transactional sinks, never as a network guarantee. Details in [Kafka delivery semantics](#kafka-semantics).

## Idempotency

Make every handler safe to run twice:

- **Natural idempotency:** "set status to SHIPPED", upserts by key.
- **Idempotency key:** the producer attaches a unique id; the consumer records processed ids (a table with a unique constraint, written in the same transaction as the effect).
- **Version checks:** apply an update only if `version = expected` (optimistic concurrency).

```sql
BEGIN;
INSERT INTO processed_messages(message_id) VALUES ($1);  -- fails on duplicate, so the whole tx rolls back
UPDATE accounts SET balance = balance - $2 WHERE id = $3;
COMMIT;
```

## Retries done right

- **Only retry transient failures** (timeouts, 503, throttling), never validation errors.
- **Exponential backoff with jitter:** `sleep = random(0, min(cap, base * 2^attempt))` ("full jitter") spreads retries so they don't arrive in waves.
- **Retry budgets:** cap retries as a fraction of traffic; layered retries multiply (3 retries at each of 3 layers = up to 64x load).
- **Timeouts everywhere,** shorter than the caller's timeout, so a request doesn't keep working after the caller gave up.
- **Dead letter queues** for messages that keep failing, with alerting and a replay tool.

## Circuit breakers and bulkheads

- **Circuit breaker:** after the error rate crosses a threshold, fail fast for a cool-down period (open), then let a few trial requests through (half-open). Protects both caller threads and the struggling dependency. Resilience4j in Java.
- **Bulkhead:** separate thread pools or connection pools per dependency, so one slow dependency can't exhaust all workers.

## Backpressure

When consumers can't keep up, something must give:

| Strategy | How | Trade-off |
|---|---|---|
| Buffer | Queue absorbs bursts | Latency grows; buffers are finite |
| Drop or shed | Reject or sample excess | Data loss, but the system stays up |
| Slow the producer | Bounded queues block, reactive streams' `request(n)`, HTTP 429 | Pushes the problem upstream, which is usually right |
| Scale consumers | Autoscale on lag | Capped by partitions; costs money |

## Ordering

Global ordering kills parallelism. Order only what must be ordered, per key: route by entity id to one partition or one FIFO group, and process per key sequentially. Handle out-of-order arrival with versions or sequence numbers (drop updates older than the stored version).

## Event-driven patterns

| Pattern | What | When |
|---|---|---|
| Event notification | "Order 42 placed", consumers fetch details | Loose coupling, small events |
| Event-carried state transfer | Event carries the full state | Consumers keep local copies, fewer callbacks |
| Event sourcing | Events are the source of truth; state is derived | Audit-heavy domains (ledgers); adds complexity |
| CQRS | Separate write model and read models fed by events | Read patterns differ greatly from writes |
| Transactional outbox | Write event to an outbox table in the same DB tx, relay to the broker | Avoid dual-write inconsistency |

## Quick check

:::q[mid] Why add jitter to exponential backoff?
Without jitter, clients that failed together retry together, creating synchronized waves that hit the recovering service at the same moments. Random jitter spreads retries over the window, smoothing load and letting the service recover.
:::

:::q[senior] A downstream payment provider gets slow, and your whole checkout service stops responding. Explain and fix.
Threads block waiting on the slow provider until every worker thread is occupied, so even requests that don't need the provider hang. Fix with tight timeouts, a circuit breaker that fails fast when error or latency thresholds are crossed, a bulkhead (separate bounded pool for provider calls), and an async flow: accept the order, enqueue payment, notify the user when it completes. Retries must be budgeted and idempotent (provider idempotency key).
:::

:::q[senior] When would you avoid introducing a message broker?
When the caller needs the result immediately, when the team can't operate the broker reliably, when volume is low enough that a database table works as a queue (`SELECT ... FOR UPDATE SKIP LOCKED`), or when eventual consistency would confuse users with no workaround. Async adds failure modes (lost, duplicated, reordered messages) and makes tracing harder; it must pay for itself.
:::
