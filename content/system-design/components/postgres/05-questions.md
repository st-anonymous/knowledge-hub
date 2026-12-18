# PostgreSQL: interview question bank

Graded questions with model answers. Pages: [Internals](#pg-internals), [Indexes and queries](#pg-indexes), [Transactions and locking](#pg-transactions), [Scaling and HA](#pg-scaling).

## Fundamentals

:::q[basic] Why choose Postgres over MySQL for a new service?
Both are fine; say so. Postgres strengths: richer SQL (CTEs, window functions, `RETURNING`, partial and expression indexes, exclusion constraints), JSONB with GIN indexes, extensions (PostGIS, pgvector, Citus, TimescaleDB), true serializable isolation. MySQL/InnoDB strengths: clustered primary key (range scans by PK are cheap), simpler replication history, very mature at extreme web scale (Vitess). Pick based on team skill and features you need.
:::

:::q[basic] What does ACID mean in Postgres terms?
Atomicity: a transaction's WAL commit record decides all or nothing. Consistency: constraints, foreign keys and triggers hold at commit. Isolation: MVCC snapshots at the chosen level. Durability: commit returns after WAL is flushed (with `synchronous_commit = on`).
:::

:::q[basic] JSONB or separate columns?
Columns for anything you filter, join, constrain or update often; JSONB for sparse, schemaless attributes read as a whole. JSONB loses type checking and statistics per key, and each update rewrites the whole value. A common hybrid: core fields as columns, extensions in JSONB with a GIN index.
:::

## Internals

:::q[mid] Explain MVCC and its main operational cost.
Each update creates a new row version with `xmin`/`xmax`; readers use snapshots so they never block writers. The cost is dead tuples: vacuum must clean them, and long transactions prevent cleanup, causing bloat. Also XID wraparound must be prevented by freezing.
:::

:::q[mid] What is the WAL used for?
Crash recovery (replay since last checkpoint), physical replication (ship WAL), logical decoding (CDC), and point-in-time recovery (archive). Commits are durable once their WAL is flushed; data pages are written lazily.
:::

:::q[mid] Why is UUIDv4 as a primary key a performance problem, and what do you use?
Random keys insert into random B-tree pages, so the working set of the index is the whole index: more cache misses, page splits and WAL (full-page writes). Use a time-ordered id: bigint identity, Snowflake-style ids, or UUIDv7 (`uuidv7()` in PG 18). See [ID generation](#fund-id-generation).
:::

:::q[mid] What is an index-only scan and when does it silently become a normal index scan?
All needed columns are in the index, so the heap is not visited, but only for pages marked all-visible in the visibility map. If vacuum has not run since many updates, Postgres must check the heap for each row (`Heap Fetches` in EXPLAIN), losing the benefit.
:::

## Scenarios

:::q[senior] Design the schema and indexes for a multi-tenant SaaS orders table.
`orders(tenant_id, id, customer_id, status, total_minor, created_at, ...)`, primary key `(tenant_id, id)` so all tenant data clusters logically and shards cleanly later. Indexes: `(tenant_id, created_at DESC)` for listings, `(tenant_id, customer_id, created_at DESC)` for customer history, partial `(tenant_id, created_at) WHERE status = 'PENDING'` for work queues. Row-level security or mandatory `tenant_id` in every query for isolation. Partition by time if retention matters, or by hash of tenant if a few tenants dominate. Keyset pagination everywhere.
:::

:::q[senior] Replica lag spikes to 30 s every night. What are the likely causes?
A big batch job on the primary producing WAL faster than the replica can apply (replay is single-threaded for most work); long queries on the replica holding back replay with `max_standby_streaming_delay`; network saturation from a backup running at the same time; or vacuum on a huge table. Check `pg_stat_replication` (write/flush/replay lag), WAL generation rate, and the replica's conflicts. Fix by batching and throttling the job, moving reports to a separate replica, or scheduling backups away from it.
:::

:::q[senior] You need to delete 2 billion old rows from a live table. How?
Not one `DELETE`: it would run for hours, generate enormous WAL, lock nothing useful, and leave massive bloat. Short term: delete in batches of 10k by primary key range with pauses, monitoring replica lag and vacuum. Better: if the table can be partitioned by time, migrate to partitions and drop old partitions instantly. Alternatively copy the rows to keep into a new table and swap (with a brief lock).
:::

:::q[senior] When is Postgres the wrong choice?
Very high write throughput of simple key-value data across regions (Cassandra/DynamoDB), heavy analytical scans over billions of rows (ClickHouse, BigQuery), full-text relevance search at scale with facets (Elasticsearch), large-scale time series with high cardinality, or global multi-region writes with strong consistency (Spanner/CockroachDB). Even then, Postgres often remains the system of record with these fed by CDC.
:::

:::q[senior] How would you implement a distributed lock with Postgres, and is it a good idea?
Advisory locks (`pg_try_advisory_lock`) or a lock row with `SELECT ... FOR UPDATE NOWAIT` / a lease table with `expires_at` and a fencing token (monotonic version). Fine when the protected work already uses that database, because the lock and the data share one source of truth. For cross-system coordination prefer etcd/ZooKeeper; Redis locks need fencing tokens to be safe. See [Redis patterns](#redis-patterns).
:::
