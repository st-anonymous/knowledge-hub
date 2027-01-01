# Kafka: interview question bank

Graded questions with model answers. Each page also ends with a few quick checks; this bank adds the ones that come up most, plus scenario and design questions. Try answering out loud before opening each one.

## Fundamentals

:::q[basic] What is Kafka and how is it different from a message queue?
Kafka is a distributed, partitioned, replicated append-only log. In a traditional queue a message is removed once a consumer acknowledges it, and the broker tracks delivery per message. In Kafka, records stay for the retention period, consumers track their own offsets, and many consumer groups can read the same data independently and replay it. Ordering is per partition and scale comes from partitions. See [Overview](#kafka-overview).
:::

:::q[basic] What is an offset, and who stores it?
A monotonically increasing position of a record within one partition. Committed consumer offsets are stored by Kafka in the compacted `__consumer_offsets` topic, keyed by group, topic and partition, and managed by the group coordinator. Applications may also store offsets in their own database for exactly-once into that store.
:::

:::q[basic] What role does the key play in a record?
It determines the partition (`murmur2(key) % partitions`), which gives per-key ordering and co-location. It is also the identity used by log compaction. A null key spreads records with the sticky partitioner.
:::

:::q[basic] What is a consumer group?
A set of consumers sharing a group id that divide a topic's partitions among themselves, each partition owned by one member at a time. Different groups each receive all records. The group coordinator manages membership and offsets.
:::

:::q[basic] What is the ISR?
The in-sync replica set: replicas (leader included) caught up with the leader within `replica.lag.time.max.ms`. Only ISR members are eligible for clean leader election, and `acks=all` waits for all ISR members.
:::

## Internals

:::q[mid] Walk me through what happens when a producer sends a record with acks=all.
Serializer turns key and value into bytes; partitioner picks the partition; the record joins a batch in the accumulator. The sender thread sends the batch (with producer id and sequence number) to the partition leader. The leader validates and appends to its active segment in page cache. Followers fetch it; once every ISR member has fetched past it, the high watermark advances and the leader replies. If the ISR is smaller than `min.insync.replicas`, the leader rejects with `NOT_ENOUGH_REPLICAS` and the producer retries until `delivery.timeout.ms`. See [Replication](#kafka-replication).
:::

:::q[mid] What is the high watermark, and how is it different from the log end offset?
LEO is the next offset a particular replica will write, so each replica has its own. The high watermark is the smallest LEO across the ISR, the point up to which data is committed. Consumers read only below the HW; on leader change, followers truncate anything above it that the new leader does not have.
:::

:::q[mid] Explain a consumer group rebalance and why it hurts.
When membership or subscriptions change, partitions are reassigned. With the classic eager protocol, every member revokes all its partitions, rejoins, and waits for a new assignment, so the whole group stops processing, in-flight work may be redone, and caches tied to partitions are lost. Cooperative sticky assignment moves only the partitions that need to move; the KIP-848 protocol (`group.protocol=consumer`, GA in 4.0) moves assignment to the broker and makes it incremental. Static membership avoids rebalances on quick restarts.
:::

:::q[mid] How does Kafka achieve high throughput?
Sequential appends to segment files, heavy use of the OS page cache, zero-copy `sendfile` to the network, end-to-end batching and compression where the broker stores batches as sent, partition-level parallelism across brokers, and no per-message acknowledgement state on the broker. See [Storage internals](#kafka-storage).
:::

:::q[mid] What is log compaction and what is a tombstone?
Compaction is a cleanup policy that keeps at least the latest record for every key and discards older ones, running in the background on closed segments. Offsets are preserved, leaving gaps. A tombstone is a record with a key and null value; it marks the key for deletion and is itself removed after `delete.retention.ms`, so consumers have time to see it.
:::

:::q[mid] What is KRaft?
Kafka's built-in Raft-based metadata quorum that replaced ZooKeeper (ZooKeeper support removed in 4.0). Controllers store metadata as an internal log (`__cluster_metadata`) and brokers replicate it. Benefits: one system to run, fast controller failover, far more partitions per cluster.
:::

## Guarantees

:::q[mid] How do you avoid losing messages end to end?
Producer: `acks=all`, idempotence on, retries with a long enough `delivery.timeout.ms`, handle send callbacks, `flush()` or `close()` on shutdown. Topic: RF 3, `min.insync.replicas=2`, unclean leader election off, replicas across zones. Consumer: disable auto commit or ensure processing finishes before commit; commit after processing. Monitor under-replicated partitions and DLQ.
:::

:::q[mid] What delivery guarantee does a default consumer with auto commit give?
Effectively at-least-once in the common case, because offsets returned by the previous `poll()` are committed during the next `poll()`. But if your code hands records to other threads and returns to `poll()` before they finish, auto commit can commit unprocessed records, and a crash then loses them. Commit manually after processing when it matters.
:::

:::q[senior] Explain how Kafka transactions provide exactly-once in a read-process-write loop.
A producer with a stable `transactional.id` calls `initTransactions()`, which fences older instances by bumping the epoch. For each batch it begins a transaction, writes outputs to any partitions (registered with the transaction coordinator), adds the consumer's offsets with `sendOffsetsToTransaction`, then commits. The coordinator runs a two-phase commit, writing commit markers into every involved partition and the offsets topic. Downstream consumers with `read_committed` see only committed data, up to the last stable offset. All of this only covers Kafka; external effects need idempotency. See [Delivery semantics](#kafka-semantics).
:::

:::q[senior] Can a consumer see messages out of order within a partition?
Not as stored: offsets are read in order. But the producer can write them out of the intended order if retries reorder batches without idempotence, if `max.in.flight.requests.per.connection` is above 5 with idempotence, or if two producers write the same key. The application can also reorder by processing records in parallel threads.
:::

## Scenarios

:::q[mid] Consumer lag is growing steadily. Walk through your diagnosis.
Check if lag is on all partitions or a few. All: consumers are too slow or too few; check processing time per record, downstream latency (DB, HTTP calls), GC, and whether consumers equal partitions. A few: hot keys or a stuck consumer (look for rebalances, exceptions, a poison message being retried). Fixes: batch downstream writes, async I/O, raise `max.poll.records` with care, add consumers up to the partition count, add partitions, or parallelize within a consumer while preserving per-key order.
:::

:::q[mid] A deploy causes a 30 second processing pause every time. Why, and how do you fix it?
Each pod restart leaves and rejoins the group, triggering rebalances; with eager assignment every rolling step stops the whole group. Use static membership (`group.instance.id`) with a session timeout longer than the restart time, cooperative sticky assignment or the new consumer protocol, and graceful shutdown that commits offsets.
:::

:::q[senior] After a broker failure, some acknowledged messages are missing. What could explain it?
`acks=1`, so the leader acknowledged before followers had it. Or `acks=all` with `min.insync.replicas=1` and an ISR that had shrunk to the leader. Or unclean leader election enabled, letting an out-of-sync replica lead. Or consumers committing offsets before processing. Fix the configuration as in the durability recipe and verify with a test that kills brokers.
:::

:::q[senior] You need to add partitions to a topic keyed by user id. What breaks and how do you plan it?
The key to partition mapping changes for most keys, so new events for a user can land in a different partition than older ones; consumers may process the user's new events before old ones still in the old partition. Stateful stream processors with co-partitioned joins break. Options: drain producers, wait for consumers to reach the end, then add partitions and resume; or create a new topic with more partitions, dual write or migrate, and switch consumers at a clean cut over.
:::

## Design questions

:::q[senior] Design a system to process 1 million payment events per second with exactly-once effect.
Clarify: latency, ordering per account, sinks. Ingest to a topic keyed by account id with enough partitions for peak consumer parallelism (say 200+), RF 3 across zones, `min.insync.replicas=2`. Producers idempotent; if events originate from DBs, use outbox plus CDC. Processing in Kafka Streams or Flink with exactly-once, state stores for balances, output to a ledger topic. Sink to the database with idempotent upserts keyed by payment id, or with offsets stored in the same transaction. Retry and DLQ topics for failures. Monitor lag, under-replication and transaction latency. Mention cost: tiered storage for long retention, follower fetching to cut cross-zone traffic.
:::

:::q[senior] Kafka or RabbitMQ for a task queue of image resize jobs?
Jobs are independent, need per-message acks, maybe priorities and delays, and do not need replay. RabbitMQ (or SQS) fits better: competing consumers per message, no partition cap on workers, retries per message. Kafka works if you already run it and want replay or high volume, and share groups (KIP-932, production ready since 4.2, with dead letter queues since 4.4) give you competing consumers and per-message acks, but per-message routing, priorities and delay remain weaker.
:::

:::q[senior] How would you build a delayed message (deliver after 30 minutes) on Kafka?
Kafka has no native delay. Options: tiered delay topics (`delay-5m`, `delay-30m`) whose consumers pause the partition until the head record is due, then forward; a scheduler service that stores pending messages in a DB with an index on due time and publishes when due; or an external scheduler. Note pausing per partition delays everything behind the head, which is fine if all records in a delay topic share the same delay.
:::
