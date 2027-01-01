# Cassandra: consistency, repair and operations

## Tunable consistency

Each request picks a consistency level (CL): how many replicas must acknowledge.

| CL | Meaning |
|---|---|
| ONE / LOCAL_ONE | One replica (fastest, can read stale) |
| QUORUM | Majority of all replicas across DCs |
| **LOCAL_QUORUM** | Majority in the local DC: the usual production choice |
| EACH_QUORUM | Quorum in every DC (writes only; slow) |
| ALL | Every replica (any node down fails the request) |

**Strong consistency rule:** if `R + W > RF`, every read overlaps the latest write. With RF 3, `LOCAL_QUORUM` writes (2) + `LOCAL_QUORUM` reads (2) = 4 > 3.

:::warn It is still not linearizable everywhere
Conflicts resolve by **last write wins on timestamps** (client or coordinator clocks). Two concurrent writes to the same cell: the higher timestamp wins, the other is silently lost. Clock skew makes this worse. For compare-and-set, use **lightweight transactions** (`INSERT ... IF NOT EXISTS`, `UPDATE ... IF version = ?`), which run Paxos (4 round trips; use sparingly). General multi-partition ACID transactions (CEP-15, built on the Accord protocol) arrive with Cassandra 6.0, which was still in alpha in January 2027, with Accord off by default. Know the name, but do not design around them yet.
:::

## How replicas converge

| Mechanism | What it does |
|---|---|
| **Hinted handoff** | Coordinator stores writes for a down replica and replays them when it returns (for a limited window, default 3 hours) |
| **Read repair** | A read at QUORUM that sees differing replicas writes the newest value back |
| **Anti-entropy repair** | `nodetool repair` (or Reaper) compares Merkle trees per token range and streams differences; must run within `gc_grace_seconds` |

## Tombstones: the classic production problem

Deletes (and TTL expiry, and writing nulls) create **tombstones** that shadow older data until compaction removes them after `gc_grace_seconds` (default 10 days). Problems:
- Queue-like patterns (insert, read, delete) leave partitions full of tombstones; reads scan them and slow down or fail (`TombstoneOverwhelmingException` at 100k).
- If repair does not run within `gc_grace_seconds`, a replica that missed the delete can **resurrect** the data.

Avoid: using Cassandra as a queue, wide deletes in hot partitions, inserting nulls (use unset values in prepared statements). Prefer TTLs with TWCS so whole SSTables drop.

## Operations to know

- **Adding nodes** streams token ranges; vnodes make it smoother. Scale before disks pass ~50% (compaction needs room).
- **Monitoring:** p99 read/write latency per table, pending compactions, dropped mutations, tombstones per read, partition size histograms, GC pauses (JVM; ScyllaDB avoids the JVM with a shard-per-core C++ design).
- **Cassandra 5.0** brought Storage-Attached Indexes (SAI), vector search, trie-based memtables and SSTables, and the unified compaction strategy. It is the current stable line.
- **Cassandra 6.0** (alpha) moves schema and topology changes out of gossip into an ordered log (transactional cluster metadata, CEP-21) and adds built-in automatic repair (CEP-37) next to Accord transactions.

## Cassandra vs alternatives

| Need | Choose |
|---|---|
| Massive writes, simple key access, multi-DC active-active | Cassandra / ScyllaDB |
| Same, fully managed, pay per request | DynamoDB (single-table design, partition and sort keys, GSIs) |
| Relational queries and transactions | PostgreSQL (shard when needed) |
| Strong consistency with SQL across regions | Spanner, CockroachDB, YugabyteDB |
| Analytics over the same data | ClickHouse or Spark over exported data |

## Questions

:::q[basic] What does RF 3 with LOCAL_QUORUM buy you?
Each partition has three copies in the DC; reads and writes need two, so the cluster tolerates one replica down per token range while keeping strongly consistent reads (R + W > RF), and latency stays local.
:::

:::q[mid] Why are Cassandra writes faster than reads?
Writes are a commit log append plus a memtable insert, with no read-before-write and no in-place update. Reads may need to merge versions from the memtable and several SSTables, checking bloom filters and indexes, and resolve tombstones.
:::

:::q[mid] How do you implement "username must be unique" in Cassandra?
A table keyed by username with `INSERT ... IF NOT EXISTS` (lightweight transaction, Paxos). It is slower, so use it only for that claim step; the rest of the profile is written normally. Alternatively, enforce uniqueness in a relational store.
:::

:::q[senior] A table's read latency degrades over weeks, though traffic is flat. What do you check?
Partition sizes (wide partitions growing), tombstones per read (deletes or TTLs in a queue-like pattern), SSTables per read (compaction falling behind or wrong strategy, e.g. STCS for a read-heavy updated table), repair not running (inconsistency causing read repairs), and GC pauses. `nodetool tablestats`, `tablehistograms`, and tracing a sample query show which one.
:::

:::q[senior] Design storage for 1 million IoT devices sending a reading every 10 seconds, kept for 90 days.
100k writes per second, about 8.6 billion rows per day. Table `readings ((device_id, day), ts)` with TWCS by day and TTL of 90 days; RF 3, LOCAL_QUORUM writes or LOCAL_ONE for throughput if a lost reading is acceptable. Size: ~100 bytes per row × 8.6B ≈ 0.9 TB per day raw, ~80 TB for 90 days before compression, times 3 replicas. Downsampled rollups (per minute, per hour) written by a stream job to separate tables for dashboards. Kafka in front to absorb bursts.
:::
