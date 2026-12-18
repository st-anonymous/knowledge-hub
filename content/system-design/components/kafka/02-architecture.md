# Kafka: architecture and KRaft

A Kafka cluster is a set of **brokers** that store partitions, plus a **controller quorum** that owns the metadata. Clients talk directly to the broker that leads the partition they need.

## Cluster layout

```mermaid
flowchart TB
  subgraph CQ[KRaft controller quorum]
    C1[Controller 1<br/>active]
    C2[Controller 2]
    C3[Controller 3]
  end
  subgraph B[Brokers]
    B1[Broker 1<br/>orders-0 L<br/>orders-1 F]
    B2[Broker 2<br/>orders-1 L<br/>orders-2 F]
    B3[Broker 3<br/>orders-2 L<br/>orders-0 F]
  end
  C1 -- metadata log --> B1 & B2 & B3
  Prod[Producer] -->|write orders-0| B1
  Cons[Consumer] -->|fetch orders-1| B2
```

L = leader replica, F = follower replica. Leaders are spread so every broker serves some writes.

## Brokers

- Store partition replicas as directories of segment files on disk.
- Serve produce and fetch requests for partitions they lead (followers can serve reads too, see below).
- Followers continuously **fetch** from leaders to replicate: replication is pull based, just like consumers.
- Any broker can answer a **metadata request**, telling the client which broker leads each partition. Clients cache this and refresh on errors such as `NOT_LEADER_OR_FOLLOWER`.

## The controller and KRaft

The controller decides partition leadership, tracks the ISR, handles broker failures and applies topic or config changes.

**Before (ZooKeeper mode):** one broker was elected controller through ZooKeeper; metadata lived in ZooKeeper. Failover meant the new controller re-read all metadata, slow on big clusters, and partition counts topped out around a couple of hundred thousand.

**Now (KRaft, the only mode since Kafka 4.0):**

- A quorum of controller nodes (usually 3 or 5) runs a Raft variant. One is the **active controller**.
- Metadata is itself a Kafka log, the `__cluster_metadata` topic. Every change is a record.
- Brokers replicate that log and keep metadata in memory, so a controller failover is fast: the standby is already caught up.
- Controllers can be dedicated nodes (recommended in production) or combined with brokers (fine for dev).

:::tip Why the move matters in an interview
KRaft removes a separate distributed system to operate, makes controller failover near instant, and raises the practical partition limit into the millions. It also means one security model and one set of configs.
:::

## Topics and partitions

- A topic is created with a **partition count** and a **replication factor** (RF).
- Partitions can be increased later but never decreased, and increasing them **changes key-to-partition mapping** for keyed data (`hash(key) % n`). Plan the count up front.
- Each partition's replicas are placed on different brokers, and with `broker.rack` set, across racks or availability zones.

## Request flow

**Produce:**

1. Producer fetches metadata, finds the leader for the target partition.
2. Sends a batch to the leader.
3. Leader appends to its local log.
4. Followers fetch the new data; when enough of the ISR has it (per `acks`), the leader responds.

**Fetch:**

1. Consumer asks the leader (or a nearby follower) for records from offset N.
2. Broker returns up to `fetch.max.bytes`, waiting up to `fetch.max.wait.ms` for at least `fetch.min.bytes` to accumulate (long polling).
3. Consumers only see records up to the **high watermark** (data replicated to all in-sync replicas).

## Follower fetching (rack awareness)

With KIP-392, consumers can read from a follower in the same availability zone by setting `client.rack` and a `replica.selector.class` on brokers. This cuts cross-AZ traffic costs, which in the cloud are often larger than compute costs.

## Internal topics worth knowing

| Topic | Purpose |
|---|---|
| `__consumer_offsets` | Committed offsets and group metadata. Compacted. 50 partitions by default. |
| `__transaction_state` | Transaction coordinator state for transactional producers. |
| `__cluster_metadata` | KRaft metadata log. |
| `__share_group_state` | State for share groups (queues for Kafka). |

## Quick check

:::q[mid] What happens when a broker dies?
The controller notices (the broker stops heartbeating to the controller quorum), removes it from the ISR of its partitions, and elects new leaders from the remaining in-sync replicas for every partition it led. It publishes the new leadership in the metadata log; clients get `NOT_LEADER_OR_FOLLOWER` errors, refresh metadata and retry against the new leaders. When the broker returns it catches up as a follower; preferred leader election later moves leadership back to balance load.
:::

:::q[mid] Why did Kafka remove ZooKeeper?
Two systems to deploy, secure and monitor; slow controller failover because the new controller had to load all metadata from ZooKeeper; and a scaling ceiling on partitions. KRaft stores metadata as an internal replicated log with event-driven propagation, so failover is fast and the partition limit is much higher.
:::

:::q[senior] Why can't you reduce the number of partitions of a topic?
Records already live in specific partitions with specific offsets. Removing a partition would mean either deleting data or merging logs, which breaks per-partition ordering and every consumer's offsets. The workaround is to create a new topic with the right count and migrate.
:::
