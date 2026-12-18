# Kafka: producers

The producer client does much more than send a message: it serializes, picks a partition, batches, compresses, retries, and (when enabled) deduplicates and orders writes.

## Inside the producer

```mermaid
flowchart LR
  A[send record] --> S[Serializer<br/>key + value]
  S --> P[Partitioner]
  P --> RA[Record accumulator<br/>one batch per partition]
  RA -->|batch full or linger.ms| SND[Sender thread]
  SND -->|ProduceRequest per broker| BR[Brokers]
  BR -->|ack / error| SND
  SND -->|callback / Future| A
```

- `send()` is **asynchronous**: it puts the record in a per-partition batch in the accumulator and returns a `Future`.
- A background **sender thread** drains ready batches, groups them by leader broker and sends one request per broker.
- `buffer.memory` caps the accumulator; when it is full, `send()` blocks up to `max.block.ms`.

## Partitioning

| Situation | Partition chosen |
|---|---|
| Explicit partition given | That partition |
| Key present | `murmur2(key) % numPartitions`: same key, same partition (until the partition count changes) |
| No key | Sticky partitioning: fill a batch for one partition, then switch. Since 3.3 (KIP-794) it also avoids slow brokers |

Custom partitioners are possible, for example to isolate a known hot tenant.

## Batching and throughput knobs

| Config | Default | Effect |
|---|---|---|
| `batch.size` | 16 KB | Max bytes per partition batch. Raise to 64 to 256 KB for throughput. |
| `linger.ms` | 5 ms (since 4.0; was 0) | Wait up to this long to fill a batch. Higher means bigger batches, more latency. |
| `compression.type` | none | `lz4` or `zstd` are the usual picks. Compression is per batch, so it works better with bigger batches. |
| `max.in.flight.requests.per.connection` | 5 | Unacked requests per broker. Above 1 risks reordering unless idempotence is on. |
| `acks` | all (since 3.0) | Durability; see replication. |
| `delivery.timeout.ms` | 120 s | Upper bound on the whole send, retries included. |

:::tip Throughput vs latency in one sentence
Bigger batches (higher `linger.ms`, bigger `batch.size`) plus compression give throughput; small linger and `acks=1` give the lowest latency at a durability cost.
:::

## Retries and ordering

Transient errors (leader moved, not enough replicas, timeouts) are retried automatically until `delivery.timeout.ms`. Without protection, retries cause two problems:

1. **Duplicates:** the broker wrote the batch but the ack got lost; the retry writes it again.
2. **Reordering:** batch 1 fails, batch 2 succeeds, batch 1 retries and lands after batch 2.

## Idempotent producer

Enabled by default since Kafka 3.0 (`enable.idempotence=true`).

- The broker assigns the producer a **producer id (PID)** and an epoch.
- Every batch carries the PID and a **sequence number** per partition.
- The broker keeps the last few sequence numbers per PID and partition. A duplicate sequence is acknowledged but not written again; a gap is rejected with `OUT_OF_ORDER_SEQUENCE_NUMBER`.
- Works with up to 5 in-flight requests while keeping order.

Requirements: `acks=all`, `retries > 0`, `max.in.flight.requests.per.connection <= 5`.

:::note Scope of idempotence
It deduplicates retries **within one producer session and per partition**. If the application restarts and re-sends the same business event, it gets a new PID and Kafka sees a new record. For that you need transactions (with a stable `transactional.id`) or idempotent consumers.
:::

## Sync vs async send

```java
// Fire and handle asynchronously (normal case)
producer.send(new ProducerRecord<>("orders", orderId, json), (meta, ex) -> {
    if (ex != null) log.error("send failed for {}", orderId, ex);
});

// Block for the result (simple but slow: one round trip per record)
RecordMetadata m = producer.send(record).get();
```

Close the producer with `close()` or call `flush()` before shutdown, or batched records still in memory are lost.

## Quick check

:::q[mid] How would you guarantee ordering of events for each customer?
Use the customer id as the key so all their events go to the same partition, and keep the idempotent producer on (default) so retries cannot reorder batches. Do not add partitions later without a migration plan, since that remaps keys.
:::

:::q[mid] Your producer throughput is low. What do you tune?
Increase `linger.ms` (10 to 50 ms) and `batch.size` (64 to 256 KB) so batches fill, enable `lz4` or `zstd` compression, make sure `send()` is async and not followed by `.get()`, check `buffer.memory` is not exhausted (`send()` blocking), and check the topic has enough partitions spread across brokers. Measure with `record-queue-time-avg`, `batch-size-avg` and `request-latency-avg`.
:::

:::q[senior] Can the idempotent producer still produce duplicates?
Yes, across sessions: if the application crashes after sending but before recording that it sent, a restart re-sends with a new producer id. Also if the producer is fenced or the sequence state expires (`transactional.id.expiration.ms` / producer id expiry). End-to-end exactly-once needs transactions or consumer-side deduplication by a business key.
:::
