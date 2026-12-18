# Kafka: replication and durability

Every partition has one **leader** and zero or more **followers**. All writes go to the leader. Followers fetch from it to stay up to date. Durability comes from how many replicas must have a record before the producer is told it is safe.

## Key terms

| Term | Meaning |
|---|---|
| Replication factor (RF) | Total copies of the partition, leader included. 3 is the production norm. |
| ISR (in-sync replicas) | Replicas that are caught up with the leader within `replica.lag.time.max.ms` (default 30s). Leader is always in the ISR. |
| LEO (log end offset) | The next offset a replica will write. Each replica has its own. |
| High watermark (HW) | The highest offset replicated to every ISR member. Consumers can only read below it. |
| Leader epoch | A number that increases with each new leader, used to truncate divergent logs safely. |

## How the high watermark moves

```mermaid
sequenceDiagram
  participant P as Producer
  participant L as Leader
  participant F1 as Follower 1
  participant F2 as Follower 2
  P->>L: produce offset 10 (acks=all)
  L->>L: append, LEO=11
  F1->>L: fetch from 10
  L-->>F1: record 10
  F2->>L: fetch from 10
  L-->>F2: record 10
  F1->>L: fetch from 11 (proves it has 10)
  F2->>L: fetch from 11
  L->>L: HW = 11
  L-->>P: ack
```

The leader learns a follower has a record when the follower asks for the *next* offset. Once every ISR member has it, the high watermark advances and the record becomes visible to consumers and acknowledged to `acks=all` producers.

## acks and min.insync.replicas

| Producer `acks` | Leader responds when | Can lose data? |
|---|---|---|
| `0` | Never waits; fire and forget | Yes, easily |
| `1` | Leader has written to its log | Yes, if leader dies before followers copy |
| `all` (`-1`) | All current ISR members have it | Only if fewer than `min.insync.replicas` are in sync, and that case is refused |

`min.insync.replicas` (topic or broker setting) is the floor: with `acks=all`, if the ISR shrinks below it, the leader rejects writes with `NOT_ENOUGH_REPLICAS`. The standard durable setup:

```properties
# topic / broker
replication.factor=3
min.insync.replicas=2
unclean.leader.election.enable=false
# producer
acks=all
enable.idempotence=true
```

This tolerates one broker down with writes still flowing, and never acknowledges a write that lives on only one machine.

:::warn A common trap
`acks=all` alone is not enough. With `min.insync.replicas=1`, the ISR can shrink to just the leader, and "all" then means one copy. Always pair `acks=all` with `min.insync.replicas` of at least 2.
:::

## Leader election

- When a leader fails, the controller picks a new leader **from the ISR**, so no acknowledged data is lost.
- **Unclean leader election** (`unclean.leader.election.enable=true`) lets an out-of-sync replica become leader if no ISR member is alive. Availability goes up, but acknowledged records can be lost. Off by default.
- **Preferred leader election** moves leadership back to the first replica in the assignment list so leaders stay balanced across brokers (`auto.leader.rebalance.enable`).
- **Eligible leader replicas (KIP-966)** in Kafka 4.x tighten this further: the controller tracks replicas known to hold all committed data even if they briefly dropped out of the ISR, reducing the cases where a choice must be unclean.

## Log truncation and leader epochs

If an old leader comes back with records that the new leader never received, those records were never committed (they were above the HW). The returning replica asks the new leader for the end offset of its last known epoch and **truncates** its log to that point, then fetches forward. Leader epochs replaced the older high-watermark-based truncation, which could lose or diverge data in rare double-failure cases.

## Placement

- Set `broker.rack` so replicas of a partition land in different racks or availability zones. Losing a zone then loses one replica, not all of them.
- With RF=3 across 3 AZs and `min.insync.replicas=2`, the cluster survives a full AZ outage without data loss and keeps accepting writes.

## Quick check

:::q[mid] A producer uses acks=all, RF=3, min.insync.replicas=2. Two brokers die. What happens?
The ISR shrinks to 1, below `min.insync.replicas`. Produce requests fail with `NOT_ENOUGH_REPLICAS` (the producer retries until `delivery.timeout.ms`). Consumers can still read data already committed. Writes resume when a replica catches up and rejoins the ISR. Kafka chooses consistency over availability here, by design.
:::

:::q[mid] Why can consumers not read past the high watermark?
Records above it are not yet on every ISR member. If the leader failed now, the new leader might not have them and they would be truncated. Letting consumers see them would mean consumers acting on data that later disappears.
:::

:::q[senior] What causes a replica to fall out of the ISR, and why does it matter?
A follower that has not caught up to the leader's LEO within `replica.lag.time.max.ms` is removed. Causes: slow disk, GC pauses, network saturation, a broker overloaded with too many partitions, or a very large burst. Frequent ISR shrink and expand ("flapping") means `acks=all` latency spikes and risk of falling below `min.insync.replicas`. Watch `UnderReplicatedPartitions` and `IsrShrinksPerSec`.
:::
