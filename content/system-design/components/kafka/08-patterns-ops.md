# Kafka: design patterns and operations

This page is what turns "I know Kafka" into "I have run Kafka": sizing, keys, failure handling, schemas and the metrics that matter.

## Choosing the partition count

Rule of thumb: partitions = max(target throughput / per-partition producer throughput, target throughput / per-partition consumer throughput), then add headroom for 1 to 2 years of growth.

- A partition typically handles roughly 10 MB/s of writes comfortably; consumer side is usually the bottleneck because of downstream work.
- Consumer parallelism is capped at the partition count, so size for the **peak number of consumers** you will want.
- Too many partitions cost: more open files, more replication traffic, longer leader elections, more memory in clients (one batch buffer per partition). KRaft raised cluster limits, but per-broker limits (low thousands of partitions per broker) still matter.
- Pick a number with many divisors (12, 24, 48) so consumers balance evenly.

## Choosing keys

| Goal | Key |
|---|---|
| Order per entity | Entity id (order id, account id) |
| Even spread, no ordering need | No key (sticky partitioner) |
| Co-locate for joins in stream processing | The join key, same partition count on both topics |

**Hot partitions** happen when one key dominates (a celebrity user, one big tenant). Options: salt the key (`tenantId + "-" + random(0..n)`) and accept losing strict ordering for that tenant, give the hot tenant its own topic, or use a custom partitioner that spreads known heavy keys.

## Retry and dead letter topics

```mermaid
flowchart LR
  T[orders] --> C[Consumer]
  C -->|ok| D[(DB)]
  C -->|transient fail| R1[orders.retry.1m]
  R1 --> RC[Retry consumer<br/>waits until due]
  RC -->|still failing| DLQ[orders.dlq]
  RC -->|ok| D
  C -->|poison message| DLQ
```

- Do not block a partition forever on one bad record: after N attempts, publish to a **dead letter topic** with headers holding the error, original topic, partition and offset.
- Use **retry topics** with delays for transient errors so the main topic keeps flowing. Note this gives up strict ordering for retried keys.
- Alert on DLQ volume and build a replay tool.
- With **share groups**, the broker can do this for you: since Kafka 4.4 (KIP-1191) it moves records that cannot be processed to a dead letter topic set with the `errors.deadletterqueue.*` group configs. Regular consumer groups still need the pattern above.

## Transactional outbox

The dual write problem: a service updates its database and publishes an event; if it crashes between the two, they disagree.

1. In the same DB transaction as the business change, insert the event into an `outbox` table.
2. A relay reads the outbox and publishes to Kafka, typically with **CDC** (Debezium reading the WAL or binlog), or a poller.
3. Consumers are idempotent because the relay delivers at least once.

## Schemas and evolution

- Use a **schema registry** with Avro, Protobuf or JSON Schema. Producers register the schema; records carry a small schema id.
- Compatibility modes: **backward** (new consumers read old data; default and most common), **forward** (old consumers read new data), **full** (both).
- Safe changes under backward compatibility: add optional fields with defaults, remove fields that had defaults. Breaking: rename a field, change its type, add a required field.

## Event design

- Events describe facts in the past tense (`OrderPlaced`), not commands.
- Fat events (full state) vs thin events (id only, consumer calls back): fat events decouple better but cost bandwidth and leak more data.
- Include an event id, event time, producer, schema version and a correlation id in headers.

## Multi-cluster and DR

| Option | Notes |
|---|---|
| MirrorMaker 2 | Built on Kafka Connect, replicates topics, configs and translated consumer offsets between clusters. Async, so some data loss on failover. |
| Cluster linking (Confluent) | Broker-level byte-for-byte replication, offsets preserved. |
| Stretched cluster across 3 zones | Synchronous, RPO zero, but needs low latency between sites. |

Active-passive is simpler; active-active needs topic naming to avoid loops and consumers that can handle events from both sides.

## Metrics that matter

| Metric | Why |
|---|---|
| `UnderReplicatedPartitions` | Above 0 means replicas lagging; first thing to check |
| `OfflinePartitionsCount` | Partitions with no leader: data unavailable |
| `IsrShrinksPerSec` / `IsrExpandsPerSec` | Flapping replicas |
| Request latency (produce, fetch) p99 | User-visible slowness |
| `RequestHandlerAvgIdlePercent`, network idle | Broker saturation |
| Consumer lag (per group, per partition) | Consumers falling behind |
| Disk usage, page cache hit rate | Capacity and read performance |

## Security

- **Authentication:** mTLS or SASL (SCRAM, OAUTHBEARER, Kerberos).
- **Authorization:** ACLs on topics, groups and transactional ids.
- **Encryption:** TLS in transit (costs zero-copy); at rest via disk encryption.
- **Quotas:** per client byte-rate and request-rate quotas protect the cluster from noisy neighbours.

## Quick check

:::q[mid] How do you handle a poison message that always fails processing?
Catch the failure, retry a bounded number of times for transient errors, then publish the record (with error details and original coordinates in headers) to a dead letter topic and commit past it so the partition keeps moving. Alert on DLQ traffic and provide a way to replay once fixed. Make sure deserialization errors are caught too, for example with an error-handling deserializer.
:::

:::q[senior] How do you reliably publish an event when a database row changes?
Transactional outbox. Write the event into an outbox table in the same transaction as the change, then relay it to Kafka with CDC (Debezium on the WAL) or a poller. This avoids the dual-write race. Delivery is at-least-once, so give events an id and make consumers idempotent.
:::

:::q[senior] One partition has 10 times the traffic of the others. What do you do?
Find the hot key. If ordering for that key is not essential, salt the key across several partitions. If ordering matters, isolate the tenant to its own topic with more partitions and a sub-key, or scale its consumer vertically. Longer term, revisit the key choice. Adding partitions alone does not help because the same key still maps to one partition.
:::
