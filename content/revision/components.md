# Revision: components

The facts and trade-offs interviewers probe for each technology. If you can explain every row, you are ready for the "why did you pick X?" follow-ups.

## Kafka

See the full [Kafka revision sheet](#kafka-revision). Five lines: partitioned, replicated log; ordering only within a partition; `acks=all` plus `min.insync.replicas=2` for durability; consumer groups split partitions, so parallelism ≤ partitions; exactly-once is idempotent producer plus transactions within Kafka, and idempotent sinks outside it.

## Postgres

| Topic | Remember |
|---|---|
| [MVCC](#pg-internals) | Updates write new row versions; VACUUM reclaims; long transactions block cleanup and cause bloat |
| [Indexes](#pg-indexes) | B-tree default; composite index column order follows equality then range; partial and covering indexes; read `EXPLAIN (ANALYZE, BUFFERS)` |
| [Isolation](#pg-transactions) | Default READ COMMITTED; REPEATABLE READ is snapshot isolation; SERIALIZABLE (SSI) needs retries; `SELECT … FOR UPDATE` or conditional updates for counters |
| [Scaling](#pg-scaling) | Read replicas (async lag), connection pooling (PgBouncer), partitioning, then sharding (Citus or app-level) |

## Redis

| Topic | Remember |
|---|---|
| [Core](#redis-core) | Single-threaded command execution, so each command is atomic; Lua or MULTI for multi-step atomicity |
| [Persistence and cluster](#redis-cluster) | RDB snapshots vs AOF; 16,384 hash slots; async replication, so failover can lose acknowledged writes |
| [Patterns](#redis-patterns) | Cache-aside, rate limiting, leaderboards (sorted sets), locks only with fencing tokens |

## Kubernetes

[Architecture](#k8s-architecture): API server plus etcd as the source of truth, controllers reconcile desired to actual state, the scheduler places pods, kubelet runs them. [Workloads](#k8s-workloads): Deployments for stateless, StatefulSets for stable identity and storage; readiness gates traffic, liveness restarts; requests drive scheduling, limits cap usage; HPA scales on metrics; graceful shutdown needs a preStop delay plus SIGTERM handling.

## API gateway

[Gateway](#gateway-page): auth, rate limiting, routing, TLS termination, request shaping. Keep business logic out. Avoid a single shared gateway becoming a deployment bottleneck for all teams.

## Elasticsearch

[Internals](#es-internals): inverted index in immutable Lucene segments; refresh (default 1 s) makes documents searchable, so search is near real time; primary shard count is fixed at index creation; deep pagination with `search_after`. [In designs](#es-design): never the source of truth; sync from the database with CDC; reindex with aliases.

## Cassandra

[Modelling](#cassandra-modeling): design tables per query; partition key spreads data, clustering key orders within a partition; keep partitions bounded. [Consistency and ops](#cassandra-ops): tunable consistency (QUORUM reads plus QUORUM writes overlap); LSM writes are fast, tombstones hurt reads; LWT (Paxos) is slow, use sparingly.

## Flink and Spark

[Flink](#flink-page): true streaming with event time and watermarks; keyed state with checkpoints (Chandy-Lamport style barriers) for exactly-once state; two-phase commit sinks for end-to-end exactly-once. [Spark](#spark-page): batch and micro-batch, with a millisecond real-time mode for stateless jobs since 4.1; narrow vs wide transformations, shuffles are the cost; skew fixed with salting or AQE; broadcast joins for small tables.

## Picking between them

[Datastores compared](#cmp-datastores) and [messaging, service mesh and lakehouse](#cmp-messaging). Rule of thumb: Postgres until a measured reason says otherwise; Kafka when you need replay and many consumers; Redis for hot, small, rebuildable data.
