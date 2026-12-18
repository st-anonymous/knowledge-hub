# Cassandra: architecture and query-first data modelling

Cassandra (and the compatible ScyllaDB, plus DynamoDB which shares the Dynamo lineage) is the default answer for "huge write volume, simple access patterns, multi-region, always available". Interviewers test two things: whether you can **model tables from queries** (the opposite of relational design), and whether you understand **tunable consistency**.

## Architecture: a leaderless ring

```mermaid
flowchart LR
  C[Client driver: token-aware] --> N1
  subgraph Ring[Token ring, RF 3]
    N1[Node A] --- N2[Node B] --- N3[Node C] --- N4[Node D] --- N5[Node E] --- N1
  end
  N1 -->|replica| N2
  N1 -->|replica| N3
```

- **Partition key → token** (Murmur3 hash) → position on the ring. The next RF nodes (respecting racks/zones with `NetworkTopologyStrategy`) hold replicas. Virtual nodes spread ranges evenly.
- **No leader:** any node can coordinate any request. Nodes learn cluster state via **gossip**; failure detection is local and probabilistic.
- **Multi-datacenter** replication is built in: RF per DC, `LOCAL_QUORUM` keeps latency local.

## Write and read paths (LSM tree)

| Step | Write | Read |
|---|---|---|
| 1 | Append to commit log (durability) | Check memtable |
| 2 | Insert into memtable (sorted, in memory) | Bloom filter per SSTable skips files without the partition |
| 3 | Ack to coordinator | Partition index / summary → offset in the SSTable |
| 4 | Memtable flushed to an immutable **SSTable** | Merge the row versions across SSTables by timestamp (last write wins) |
| 5 | **Compaction** merges SSTables, drops overwritten data and expired tombstones | |

Writes are sequential and cheap, so Cassandra handles very high write throughput. Reads can touch several SSTables, so compaction strategy matters:

| Strategy | Good for |
|---|---|
| Size-tiered (STCS) | Write-heavy, fewer reads; temporary 2× space during compaction |
| Leveled (LCS) | Read-heavy, updates; more I/O for compaction |
| Time-window (TWCS) | Time series with TTL: whole SSTables expire together |
| Unified (UCS, Cassandra 5.0) | Configurable to behave like the others; the newer default direction |

## Data modelling: query first

Rules:
1. **List the queries first**, then build one table per query (denormalise; duplication is normal).
2. **Partition key** decides distribution and which rows live together. Every query must specify it (no scatter-gather).
3. **Clustering columns** sort rows inside a partition and allow range queries on them.
4. Keep partitions bounded: under ~100 MB and ideally under ~100k rows. Unbounded partitions (all events of a device forever) become hot and slow; add a **time bucket** to the partition key.
5. No joins, no ad-hoc filters (`ALLOW FILTERING` is a full scan smell). Secondary indexes only for low-cardinality, partition-restricted, or SAI (Cassandra 5.0) cases.

### Example: messages in a chat app

Query: "latest 50 messages of a conversation, then page backwards".

```sql
CREATE TABLE messages_by_conversation (
  conversation_id uuid,
  bucket          text,        -- e.g. '2027-01' keeps partitions bounded
  message_id      timeuuid,    -- time-ordered, unique
  sender_id       uuid,
  body            text,
  PRIMARY KEY ((conversation_id, bucket), message_id)
) WITH CLUSTERING ORDER BY (message_id DESC)
  AND compaction = {'class': 'TimeWindowCompactionStrategy', 'compaction_window_unit': 'DAYS', 'compaction_window_size': 7};

SELECT * FROM messages_by_conversation
WHERE conversation_id = ? AND bucket = ? AND message_id < ? LIMIT 50;
```

A second query, "conversations of a user ordered by last activity", needs **another table** (`conversations_by_user`), written alongside the message (a logged batch for atomicity across the two tables, or idempotent writes plus repair).

### Example: time series

`PRIMARY KEY ((sensor_id, day), ts)` with TWCS and a TTL: each day is a bounded partition, old data expires by dropping whole SSTables.

## Quick check

:::q[mid] Why can't you query by a column that is not in the primary key?
Data is distributed by partition key and sorted by clustering columns; any other predicate would require scanning every partition on every node. Model a new table keyed by that column, or use a secondary index type designed for it (SAI) with the trade-offs understood, or push that query to a search or analytics store.
:::

:::q[mid] What is a wide partition problem and how do you prevent it?
A partition key with unbounded rows (all events for a popular user) grows to gigabytes: reads slow down, compaction and repair struggle, and one node becomes hot. Prevent with bucketing (add day or month to the partition key, or a hash bucket for very hot keys) and enforce TTLs.
:::

:::q[senior] Model "orders by customer" and "orders by status for operations" in Cassandra.
Two tables. `orders_by_customer ((customer_id), created_at DESC, order_id)` for customer history. For operations, `orders_by_status ((status, day, shard), created_at, order_id)` where `shard` (0–15) spreads hot statuses like `PENDING`; queries fan out to 16 partitions per day. Status changes mean delete from the old status partition and insert into the new one. If operations need flexible filtering, push it to Elasticsearch via CDC instead.
:::
