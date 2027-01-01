# PostgreSQL: internals that interviews probe

PostgreSQL is the default answer for "which database?" in most system design rounds, so interviewers check whether you know **why** it behaves the way it does under load: MVCC and its cost (bloat, vacuum), the WAL and what a commit actually waits for, and the process model that makes connection pooling mandatory.

:::tip What a senior answer sounds like
Not "Postgres is ACID and supports JSON", but "updates write a new tuple version, so a hot row updated 1,000 times a second produces dead tuples that autovacuum must keep up with; I would check `n_dead_tup` and tune per-table autovacuum, or redesign the hot row."
:::

## Architecture at a glance

```mermaid
flowchart LR
  C[Clients] --> PB[PgBouncer]
  PB --> PM[Postmaster]
  PM --> B1[Backend process]
  PM --> B2[Backend process]
  B1 --> SB[(Shared buffers)]
  B2 --> SB
  SB --> WALB[WAL buffers]
  WALB --> WW[WAL writer] --> WAL[(WAL segments)]
  SB --> CK[Checkpointer and bgwriter] --> DF[(Data files: heap and indexes)]
  WAL --> WS[WAL sender] --> R[(Replica)]
  AV[Autovacuum workers] --> SB
```

| Piece | What it does | Why you mention it |
|---|---|---|
| **Process per connection** | Postmaster forks a backend for each connection (several MB each) | Thousands of connections hurt; use PgBouncer in transaction mode |
| **Shared buffers** | Page cache inside Postgres (8 KB pages); OS page cache sits underneath | Typical sizing about 25% of RAM; double caching is normal |
| **WAL** | Write-ahead log: every change is logged before data pages are flushed | Durability, replication and point-in-time recovery all come from it |
| **Checkpointer** | Periodically flushes dirty pages so WAL before that point can be recycled | Checkpoint spikes cause latency jitter; spread with `checkpoint_completion_target` |
| **Autovacuum** | Removes dead tuples, updates visibility map and statistics, prevents XID wraparound | The most common production problem when it falls behind |

## MVCC: how readers never block writers

Every row version (tuple) carries `xmin` (the transaction that created it) and `xmax` (the one that deleted or updated it). A query sees a tuple if `xmin` committed before its snapshot and `xmax` did not.

```mermaid
flowchart LR
  T1["v1 xmin=100 xmax=205"] --> T2["v2 xmin=205 xmax=0"]
  S1["Snapshot of txn 150: sees v1"] -.-> T1
  S2["Snapshot of txn 300: sees v2"] -.-> T2
```

- `UPDATE` = mark the old tuple's `xmax` + insert a new tuple. There is no in-place update.
- `DELETE` only sets `xmax`. Space is reclaimed later by `VACUUM`.
- **HOT updates** (heap-only tuples): if no indexed column changed and the page has free space, the new version stays on the same page and indexes are not touched. Leaving free space with `fillfactor` (say 80–90) on hot update tables makes this more likely.

:::warn The costs of MVCC
1. **Bloat:** dead tuples occupy pages until vacuum; indexes bloat too. Sequential scans read the dead space.
2. **Long-running transactions** (or an idle-in-transaction session, or a stale replication slot) hold back the "oldest xmin", so vacuum cannot remove anything newer. One forgotten transaction can bloat the whole database.
3. **Transaction ID wraparound:** XIDs are 32-bit. Vacuum must "freeze" old tuples before about 2 billion transactions pass, or Postgres stops accepting writes to protect data. Monitor `age(datfrozenxid)`.
:::

## WAL and what COMMIT waits for

1. The backend writes WAL records into WAL buffers as it modifies pages in shared buffers.
2. On `COMMIT`, it flushes WAL up to its commit record (`fsync`). Data pages are flushed later by the checkpointer and bgwriter.
3. Crash recovery replays WAL from the last checkpoint.

| Setting | Trade-off |
|---|---|
| `synchronous_commit = on` (default) | Commit waits for the local WAL flush |
| `synchronous_commit = off` | Commit returns before the flush; a crash can lose the last ~few hundred ms of commits, but never corrupts. Fine for analytics or metrics writes |
| `synchronous_standby_names` + `remote_apply` / `on` | Commit also waits for a standby: zero data loss failover at the cost of latency |
| Group commit | Concurrent commits share one fsync, which is why throughput scales with concurrency |
| `full_page_writes` | First change to a page after a checkpoint logs the whole page (protects against torn pages), which is why frequent checkpoints inflate WAL |

## Storage layout

- Each table (the **heap**) and each index is a set of 1 GB segment files of 8 KB pages. Rows are not stored in primary key order (no clustered index; `CLUSTER` is one-off).
- Values larger than about 2 KB are compressed and moved to **TOAST** storage. Wide JSONB documents that are updated often rewrite the whole TOASTed value each time.
- Each table has a **visibility map** (pages with only visible tuples), which enables **index-only scans** and lets vacuum skip pages, and a **free space map**.

## Vacuum and autovacuum

| Command | Does | Locks |
|---|---|---|
| `VACUUM` | Marks dead tuple space reusable, updates visibility map, freezes | No blocking of reads or writes |
| `VACUUM FULL` | Rewrites the table compactly, returns space to the OS | `ACCESS EXCLUSIVE`: blocks everything. Use `REPACK (CONCURRENTLY)` (PostgreSQL 19) or the `pg_repack` extension online instead |
| `ANALYZE` | Refreshes planner statistics | Light |

Autovacuum triggers when dead tuples exceed `autovacuum_vacuum_threshold + scale_factor × rows`. The default scale factor (20%) is far too lazy for a 500M-row table: set a per-table scale factor of 0.01 or a fixed threshold, raise `autovacuum_vacuum_cost_limit`, and add workers for busy databases. PostgreSQL 19 also scores tables to decide which to vacuum first (`pg_stat_autovacuum_scores`) and can vacuum indexes with parallel workers (`autovacuum_max_parallel_workers`).

## Recent versions worth knowing

- **PostgreSQL 17:** incremental backups with `pg_basebackup`, faster vacuum memory handling, logical replication slots that survive failover (failover slots).
- **PostgreSQL 18:** asynchronous I/O for reads, `uuidv7()` for time-ordered UUIDs (better index locality than v4), skip scan on multicolumn B-tree indexes, and virtual generated columns.
- **PostgreSQL 19** (November 2026): `REPACK` replaces `VACUUM FULL` and `CLUSTER`, and its `CONCURRENTLY` option blocks reads and writes only briefly at the end; `INSERT ... ON CONFLICT DO SELECT`; sequences in logical replication; `WAIT FOR LSN` for read-your-writes on a standby; JIT off by default. SQL/PGQ graph queries and `FOR PORTION OF` were in the betas but pulled before release, so older articles that list them are wrong.

Mention version features only when relevant; interviewers care more about mechanisms.

## Quick check

:::q[mid] Why can a single idle transaction cause a production incident?
It holds a snapshot, so the oldest visible XID cannot advance; vacuum cannot remove any tuple deleted after that snapshot. Hot tables bloat, index scans slow down, and eventually wraparound protection kicks in. Fix: `idle_in_transaction_session_timeout`, monitor `pg_stat_activity` for old `xact_start`, and drop abandoned replication slots.
:::

:::q[mid] What is a HOT update and how do you make more updates HOT?
An update whose new version fits on the same page and changes no indexed column, so no index entries are added. Increase HOT ratio by lowering `fillfactor` on frequently updated tables and by not indexing columns that change often (for example `updated_at` or a status that flips constantly, unless queries truly need it).
:::

:::q[senior] Your 2 TB table's disk usage keeps growing although row count is flat. Walk through your investigation.
Check `pg_stat_user_tables` for `n_dead_tup` and `last_autovacuum`; check for old transactions and replication slots holding back xmin (`pg_stat_activity`, `pg_replication_slots`); estimate bloat with `pgstattuple`. Fix the blocker first, then tune per-table autovacuum (lower scale factor, higher cost limit). Reclaim space online with `REPACK (CONCURRENTLY)` on PostgreSQL 19, or `pg_repack` before it. Long-term: partition the table by time so old data is dropped with `DROP PARTITION` instead of `DELETE`.
:::

:::q[senior] Why does Postgres need a connection pooler, and what breaks in transaction pooling mode?
Each connection is a process with its own memory, and contention on shared structures grows with active backends; a few hundred active connections is usually the sweet spot. PgBouncer in transaction mode multiplexes thousands of client connections onto a small pool. What breaks: session state (`SET`, advisory session locks, `LISTEN`, temporary tables, and, before PgBouncer 1.21, named prepared statements). Use `SET LOCAL` inside transactions instead.
:::
