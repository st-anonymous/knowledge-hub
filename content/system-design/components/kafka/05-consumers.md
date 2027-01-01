# Kafka: consumers and consumer groups

Consumers **pull** batches from brokers and track their position with offsets. A **consumer group** spreads the partitions of a topic across its members so they share the work.

## Group assignment

```mermaid
flowchart LR
  subgraph T[topic orders, 6 partitions]
    p0[p0]
    p1[p1]
    p2[p2]
    p3[p3]
    p4[p4]
    p5[p5]
  end
  subgraph G1[group billing: 3 members]
    c1[c1: p0 p1] 
    c2[c2: p2 p3]
    c3[c3: p4 p5]
  end
  subgraph G2[group search-indexer: 1 member]
    d1[d1: p0..p5]
  end
  T --> G1
  T --> G2
```

Rules:

- Each partition is assigned to **exactly one** member of a group.
- A member can own several partitions.
- More members than partitions means idle members.
- Different groups are fully independent and each get every record.

## The group coordinator

One broker acts as **group coordinator** for each group (chosen by hashing the group id onto a `__consumer_offsets` partition). It tracks membership through heartbeats and stores committed offsets.

### Classic protocol (consumer-driven)

1. Members send `JoinGroup`; the coordinator picks one member as **group leader**.
2. The leader runs the assignor (range, round robin, sticky, cooperative sticky) and sends the plan in `SyncGroup`.
3. Members heartbeat; missing heartbeats for `session.timeout.ms` or not calling `poll()` within `max.poll.interval.ms` gets a member kicked out, which triggers a rebalance.

**Eager rebalancing** revokes every partition from every member, then reassigns: the whole group stops ("stop the world"). **Cooperative (incremental) rebalancing** only moves the partitions that need to move, in two rounds, so other members keep working.

### New protocol (KIP-848, GA in Kafka 4.0)

- Set `group.protocol=consumer`.
- The **broker** computes assignments; there is no group leader and no global sync barrier.
- Members heartbeat and receive their target assignment incrementally.
- Rebalances are faster and far less disruptive, especially in large groups, and the client logic is much simpler.

## Rebalance triggers

- A member joins or leaves (deploys, scale up or down, crash).
- A member misses heartbeats or exceeds `max.poll.interval.ms` (slow processing is the classic cause).
- Partition count of a subscribed topic changes, or a new topic matches a subscribed pattern.

:::tip Reducing rebalance pain
Use cooperative sticky assignment or the new protocol; use **static membership** (`group.instance.id`) so a restarting pod reclaims its partitions without a rebalance within `session.timeout.ms`; keep processing per `poll()` short or lower `max.poll.records`.
:::

## Offsets and commits

The committed offset is the **next** offset to read, stored in `__consumer_offsets`.

| Strategy | How | Risk |
|---|---|---|
| Auto commit | `enable.auto.commit=true`, every `auto.commit.interval.ms` during `poll()` | Commits records not yet processed: crash means loss; or reprocess after a rebalance |
| Commit after processing (sync) | `commitSync()` after the batch is handled | At-least-once; duplicates on crash between processing and commit |
| Commit async | `commitAsync()` with a callback | Faster; a failed commit is not retried in order, so do a final `commitSync()` on shutdown |
| Store offsets with the result | Write offset into the same DB transaction as the output, seek on start | Exactly-once into that store |

```java
consumer.subscribe(List.of("orders"));
while (running) {
    ConsumerRecords<String, String> records = consumer.poll(Duration.ofMillis(500));
    for (ConsumerRecord<String, String> r : records) {
        process(r);                      // must be idempotent for at-least-once
    }
    consumer.commitSync();               // commit after processing
}
```

`auto.offset.reset` decides where a group with no committed offset starts: `latest` (default), `earliest`, or `none` (throw).

## Lag

Lag per partition = log end offset minus committed offset. Growing lag means consumers cannot keep up. Fixes in order: make processing faster (batch writes downstream, async I/O), add consumers up to the partition count, add partitions (with keyed-data caveats), or split work across topics.

## Parallelism beyond partitions

- **Within a consumer:** hand records to a worker pool, but then track per-partition completion and commit only the lowest fully processed offset. Libraries such as Confluent's Parallel Consumer do this, with ordering per key.
- **Share groups (KIP-932):** a queue-style group where many consumers read the same partition and acknowledge records individually. Useful when ordering does not matter and you want more consumers than partitions. Production ready since Kafka 4.2, which also lets a consumer renew its lock on a record that takes long to process (KIP-1222).

## Quick check

:::q[basic] You have 10 partitions and 15 consumers in one group. What happens?
10 consumers get one partition each and 5 sit idle as hot standbys. To use all 15 you need at least 15 partitions (or share groups if ordering is not needed).
:::

:::q[mid] Consumers keep rebalancing every few minutes. How do you debug it?
Check consumer logs for "member left group" with the reason. Most often processing a batch takes longer than `max.poll.interval.ms` (default 5 minutes): lower `max.poll.records`, speed up processing, or raise the interval. Other causes: GC pauses or network issues exceeding `session.timeout.ms`, pods restarting (use static membership), or the eager assignor amplifying each change (switch to cooperative sticky or `group.protocol=consumer`).
:::

:::q[senior] How do you make a consumer process records in parallel but keep per-key order?
Inside each partition, route records to worker queues by hash of key, so a key always goes to the same worker. Track the highest contiguous completed offset per partition and commit that. On rebalance, wait for in-flight work for revoked partitions (or discard and accept reprocessing) before committing. This is what parallel consumer libraries implement.
:::
