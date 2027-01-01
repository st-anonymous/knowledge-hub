# PostgreSQL: replication, HA, partitioning and sharding

A single well-tuned Postgres node handles far more than most candidates assume: tens of thousands of simple transactions per second and multi-terabyte data. Senior answers scale it in order: **tune and index, pool connections, add read replicas, partition, then shard**, and say what each step costs.

## Replication

```mermaid
flowchart LR
  P[(Primary)] -->|WAL stream| S1[(Sync standby)]
  P -->|WAL stream| S2[(Async replica: reads)]
  P -->|logical decoding| CDC[Debezium to Kafka]
  P -->|WAL archive| A[(Object storage: PITR)]
```

| Kind | How | Use | Caveats |
|---|---|---|---|
| **Physical streaming** | Ships WAL bytes; replica is a byte-identical copy | HA standby, read replicas | Whole cluster only; same major version |
| **Synchronous** | Commit waits for named standby(s) to flush or apply | Zero data loss (RPO 0) | Adds a network round trip to every commit; if the standby dies, commits stall unless you list alternatives (`ANY 1 (s1, s2)`) |
| **Asynchronous** (default) | Commit does not wait | Read scaling, cross-region DR | Failover can lose the last few transactions; replicas lag |
| **Logical** | Decodes WAL into row changes; publish/subscribe per table | Zero-downtime major upgrades, CDC, partial replication | DDL is not replicated; sequences only from PostgreSQL 19; needs primary keys; slots retain WAL if the consumer stops |

:::warn Replication slots can fill the disk
A slot guarantees the primary keeps WAL until the consumer confirms it. A dead CDC connector or replica means WAL piles up until the disk is full and the primary stops. Set `max_slot_wal_keep_size` and alert on slot lag.
:::

### Read replicas and consistency

Reads from an async replica can be stale (replica lag from milliseconds to seconds under load). Patterns:
- **Read your writes:** route a user's reads to the primary for a few seconds after they write, or wait until the replica's replay LSN passes the write's LSN (`pg_last_wal_replay_lsn()`, or the `WAIT FOR LSN` command in PostgreSQL 19).
- **Monotonic reads:** pin a session to one replica.
- Long queries on a replica can conflict with WAL replay (`canceling statement due to conflict with recovery`): `hot_standby_feedback = on` fixes that but bloats the primary.

## High availability

Postgres has no built-in automatic failover. Standard setups:
- **Patroni** with etcd/Consul/Kubernetes for leader election, plus HAProxy or a virtual IP to route to the primary. The consensus store prevents split brain: only the lock holder may be primary.
- **Managed:** RDS/Aurora, Cloud SQL, Azure Flexible Server. Aurora separates compute from a replicated storage layer (six copies across three AZs), so failover is fast and replicas share storage.
- **Fencing:** the old primary must be stopped or demoted before a new one takes writes; `pg_rewind` lets the old primary rejoin as a replica.

RPO and RTO in one sentence: synchronous standby in another AZ gives RPO 0 and RTO under a minute with Patroni; async cross-region replica gives RPO of seconds and RTO of minutes.

## Backups and point-in-time recovery

Base backup (`pg_basebackup`, pgBackRest, or managed snapshots) plus continuous **WAL archiving** lets you restore to any second, for example just before a bad `DELETE`. Test restores regularly; an untested backup is a hope, not a backup.

## Partitioning (inside one node)

Declarative partitioning splits a table into child tables by **range** (time), **list** (region, tenant tier) or **hash**.

| Benefit | Detail |
|---|---|
| Partition pruning | Queries with the partition key touch only relevant partitions |
| Cheap retention | `DROP` or `DETACH` an old partition instead of a huge `DELETE` (no bloat, no vacuum) |
| Smaller indexes per partition | Better cache hit rate, faster vacuum |

Costs: the partition key must be part of every unique constraint and primary key; queries without the key scan all partitions; too many partitions (thousands) slow planning. Use `pg_partman` to create future partitions automatically.

## Sharding (across nodes)

When one primary cannot take the write volume or the data size, split by a **shard key** across clusters.

| Option | Notes |
|---|---|
| **Application-level sharding** | A routing layer maps `tenant_id` → shard (directory table or consistent hashing). Full control; cross-shard queries and transactions are your problem |
| **Citus** | Extension that distributes tables by a column, pushes queries down, co-locates tables with the same distribution key so joins stay local |
| **Distributed SQL** (CockroachDB, YugabyteDB, Spanner) | Postgres-compatible wire protocol, automatic sharding and consensus replication; higher per-write latency, different performance model |

Choosing the shard key: high cardinality, present in nearly every query, keeps a tenant's or user's data together (so most transactions are single-shard), and avoids hot spots (not a timestamp). See [Replication and sharding](#fund-replication-sharding) for resharding strategies.

## Change data capture

Logical decoding (Debezium) turns committed changes into Kafka events in commit order, without dual writes. Combined with the **transactional outbox** table, it gives reliable event publishing. See [Kafka patterns](#kafka-patterns).

## Quick check

:::q[mid] What happens to in-flight transactions when the primary fails over?
Uncommitted transactions are lost and clients get connection errors; they must reconnect (to the new primary through the proxy/DNS) and retry, which is why idempotent writes matter. With async replication, transactions committed on the old primary but not yet shipped are also lost.
:::

:::q[senior] Your write load will grow 10× in a year on a single Postgres. Walk through the plan.
Measure first: which tables and queries dominate (`pg_stat_statements`), WAL volume, CPU vs I/O. Cheap wins: batch writes, remove unused indexes, fix HOT ratio, `synchronous_commit = off` for non-critical data, larger instance with faster disks. Move derived or append-only data (events, logs, metrics) out to Kafka plus a columnar store. Partition the biggest tables by time. If still not enough, shard by tenant or user (Citus or application routing), planned with a directory so tenants can be moved. Mention the operational cost: cross-shard queries, schema migrations on N clusters, rebalancing.
:::

:::q[senior] How do you do a major version upgrade with near-zero downtime?
Logical replication from the old cluster to a new cluster on the new version: copy schema, create publication and subscription, let it catch up, verify, then a short write freeze, wait for zero lag, sync sequences (logical replication covers them only from PostgreSQL 19, with `FOR ALL SEQUENCES`; copy them yourself from older versions), and switch the connection endpoint. Alternatively `pg_upgrade --link` with a short maintenance window, or the managed provider's blue/green deployment.
:::
