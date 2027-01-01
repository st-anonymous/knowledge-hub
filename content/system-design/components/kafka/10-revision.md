# Kafka: one-page revision sheet

Read this the night before an interview. Each line links back to the page that explains it.

## Numbers and defaults to remember

| Thing | Value |
|---|---|
| Producer `acks` default | `all` (since Kafka 3.0), with `enable.idempotence=true` |
| Durable setup | RF 3, `min.insync.replicas=2`, `acks=all` → survives 1 broker loss without losing acknowledged writes |
| Partitions per broker | Thousands are fine with KRaft; plan for consumer parallelism, not broker count |
| Consumer parallelism | At most one consumer per partition in a group |
| Ordering | Per partition only; same key → same partition (until partition count changes) |
| Retention | Time or size per topic; or compaction (latest value per key) |
| Max message size | About 1 MB default; send references for large payloads |
| ZooKeeper | Removed in Kafka 4.0; KRaft (Raft-based controller quorum) only |

## The five mechanisms

1. **Log:** partition = append-only segments + offset and time indexes, page cache and zero-copy reads. [Storage](#kafka-storage)
2. **Replication:** leader per partition, followers fetch, ISR, high watermark; unclean election trades loss for availability. [Replication](#kafka-replication)
3. **Producer:** batching (`linger.ms`, `batch.size`), compression, idempotence (producer id + sequence), `delivery.timeout.ms`. [Producers](#kafka-producers)
4. **Consumer group:** coordinator assigns partitions; cooperative rebalancing; the new consumer protocol (KIP-848) moves assignment to the broker; commit after processing. [Consumers](#kafka-consumers)
5. **Exactly-once:** idempotent producer + transactions + `read_committed`, end-to-end only for Kafka-to-Kafka; external sinks need idempotent writes. [Semantics](#kafka-semantics)

## Decision rules

- **Need ordering per entity?** Key by entity id. Need global ordering? One partition (and accept the throughput limit).
- **Partition count?** max(target throughput / per-partition throughput for producer and consumer) with headroom; changing later reshuffles keys.
- **Consumer lag growing?** Scale consumers up to partition count, then optimise processing (batch, async I/O), then add partitions.
- **Poison message?** Retry topic(s) with backoff, then a dead letter topic; never block the partition forever. [Patterns](#kafka-patterns)
- **DB and Kafka must agree?** Transactional outbox + CDC, not dual writes.
- **Queue semantics needed** (per-message ack, competing consumers beyond partition count)? Kafka share groups (KIP-932, production ready since 4.2) or RabbitMQ/SQS.

## Ten questions to answer in 60 seconds each

1. What happens on `acks=all` when ISR shrinks below `min.insync.replicas`?
2. How does an idempotent producer prevent duplicates on retry?
3. Why can adding partitions break ordering guarantees?
4. What triggers a rebalance and how do you reduce its impact?
5. At-least-once vs exactly-once: what does your consumer code look like for each?
6. How does log compaction decide what to delete, and what is a tombstone?
7. Why is Kafka fast despite writing to disk?
8. How would you design retries without blocking a partition?
9. How do you size a cluster for 1 GB/s ingress with 7 days retention and RF 3? (Disk ≈ 1 GB/s × 604,800 s × 3 ≈ 1.8 PB, before compression)
10. When would you choose RabbitMQ or Pulsar instead?

Full answers: [question bank](#kafka-questions).
