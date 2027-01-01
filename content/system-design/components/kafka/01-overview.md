# Kafka: overview and when to use it

Kafka is a **distributed, partitioned, replicated commit log**. Producers append records to the end of a log; consumers read the log sequentially and track their own position (offset). Records are not deleted when read: they stay until a retention policy removes them. Almost every Kafka interview answer follows from that one idea.

:::tip The one-line answer
"Kafka is a durable, replayable, horizontally scalable log. Ordering is per partition, parallelism is per partition, and consumers own their read position."
:::

## The log abstraction

```mermaid
flowchart LR
  P1[Producer A] --> L
  P2[Producer B] --> L
  subgraph L[Partition 0 of topic orders]
    direction LR
    o0[0] --- o1[1] --- o2[2] --- o3[3] --- o4[4] --- o5[5] --- o6[6 ← next write]
  end
  L --> C1[Consumer group billing<br/>offset 3]
  L --> C2[Consumer group analytics<br/>offset 6]
```

- **Append-only:** writes go to the tail, so disk access is sequential and fast.
- **Immutable records:** a record at offset 3 is always the same record.
- **Independent readers:** each consumer group keeps its own offset. Billing can be behind analytics without either knowing about the other.
- **Replay:** reset an offset and re-read history. This is what makes Kafka different from a classic queue.

## Core vocabulary

| Term | Meaning |
|---|---|
| Record (message) | Key, value, headers, timestamp. Key drives partitioning. |
| Topic | A named stream of records, split into partitions. |
| Partition | An ordered, append-only log. The unit of ordering, parallelism and replication. |
| Offset | Position of a record within one partition. Monotonic, per partition. |
| Broker | A server that stores partitions and serves reads and writes. |
| Controller | Manages cluster metadata: leaders, ISR, topic configs. In KRaft mode a quorum of controllers. |
| Replica | A copy of a partition on a broker. One is the leader, the rest follow. |
| Consumer group | A set of consumers sharing the work of reading a topic. Each partition goes to exactly one member. |
| Lag | Latest offset minus committed offset: how far behind a group is. |

## Why Kafka is fast

1. **Sequential I/O** on append-only segment files.
2. **OS page cache** instead of a JVM heap cache: recently written data is usually read straight from memory.
3. **Zero-copy** (`sendfile`) moves bytes from page cache to the socket without copying through user space (not when TLS is on).
4. **Batching and compression** end to end: producers batch, brokers store batches as is, consumers fetch batches.
5. **Partitioning** spreads load across brokers and disks.

## When to use Kafka

- Event streaming between services (event-driven architecture, CQRS, event sourcing).
- High-throughput ingestion: logs, metrics, clickstream, IoT, CDC from databases.
- Decoupling producers from many independent consumers that read at their own pace.
- Stream processing pipelines (Kafka Streams, Flink, Spark consume from it).
- A buffer that absorbs bursts in front of slower systems.

## When not to use it

- **Request/response or RPC:** use HTTP or gRPC.
- **Per-message routing, priorities, delayed delivery:** a broker like RabbitMQ does this natively.
- **Very many tiny queues** (one per user): partitions are not cheap enough for millions of them.
- **Small scale with simple needs:** a managed queue (SQS) or Postgres-backed queue is less to operate.
- **Random access lookups by key:** Kafka is not a database. Compacted topics help, but you query a store built from them.

## Kafka vs other systems

| | Kafka | RabbitMQ | AWS SQS | Pulsar |
|---|---|---|---|---|
| Model | Log, pull | Queue/exchange, push | Queue, pull | Log + queue, separated storage |
| Retention after read | Yes, time/size based | No, acked messages are removed | No | Yes |
| Replay | Yes | No (streams plugin aside) | No | Yes |
| Ordering | Per partition | Per queue (single consumer) | FIFO queues only | Per partition |
| Throughput | Very high | Moderate to high | High, managed | Very high |
| Routing features | Minimal | Rich (exchanges, bindings) | Minimal | Moderate |

:::note Version notes (Kafka 4.x)
Kafka 4.0 (2025) removed ZooKeeper entirely: clusters run in **KRaft** mode. 4.0 also made the new consumer group protocol (KIP-848) generally available. **Share groups** (KIP-932, "queues for Kafka"), which let several consumers read the same partition with per-record acknowledgement, became production ready in 4.2 (early 2026). Kafka 4.4 (October 2026) added dead letter queues for share groups. Tiered storage (KIP-405) has been production ready since 3.9.
:::

## Quick check

:::q[basic] Why does Kafka keep messages after they are consumed?
Because consumers track their own offsets, the broker does not need to know who has read what. Keeping data allows many independent consumer groups, replay after bugs, and new consumers that start from the beginning. Retention is controlled by time (`retention.ms`), size (`retention.bytes`) or compaction.
:::

:::q[basic] What is the unit of parallelism in Kafka?
The partition. Within a consumer group, one partition is read by at most one consumer, so a topic with 12 partitions can be consumed by at most 12 consumers in one group in parallel. Extra consumers sit idle.
:::

:::q[mid] Does Kafka guarantee global ordering across a topic?
No. Ordering is guaranteed only within a partition. For global order you would need one partition, which caps throughput at one consumer. In practice, pick a key (order id, user id) so that everything which must be ordered lands in the same partition.
:::
