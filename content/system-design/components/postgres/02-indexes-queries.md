# PostgreSQL: indexes and query planning

Most "the database is slow" stories end in one of four places: a missing or wrong index, a bad row estimate, an N+1 pattern from the ORM, or lock contention. This page covers the first three; locking is on the [transactions page](#pg-transactions).

## Index types and when each wins

| Type | Good for | Not for |
|---|---|---|
| **B-tree** (default) | Equality, ranges, `ORDER BY`, prefix `LIKE 'abc%'` (with `text_pattern_ops` or C collation) | Arbitrary substring search, array containment |
| **Hash** | Equality only, slightly smaller | Ranges; rarely worth choosing over B-tree |
| **GIN** | "Contains" on many values per row: JSONB (`@>`), arrays, full-text `tsvector`, trigram (`pg_trgm`) for `LIKE '%abc%'` | Write-heavy columns (GIN updates are expensive; `fastupdate` pending list helps) |
| **GiST / SP-GiST** | Geometry, ranges, nearest neighbour (PostGIS), exclusion constraints | Plain scalar lookups |
| **BRIN** | Huge, naturally ordered tables (time-series by insert time): tiny index of min/max per block range | Randomly ordered columns |
| **pgvector HNSW / IVFFlat** | Vector similarity (extension) | Exact search at small scale (just scan) |

## B-tree design rules seniors use

- **Column order in composite indexes:** equality columns first, then the range or sort column. `(tenant_id, created_at)` serves `WHERE tenant_id = ? ORDER BY created_at DESC LIMIT 20` with no sort.
- **Leftmost prefix:** `(a, b, c)` helps `a`, `a,b`, `a,b,c`. Before PostgreSQL 18 it rarely helps `b` alone; 18 adds skip scan, which helps when `a` has few distinct values.
- **Covering indexes:** `CREATE INDEX ... (customer_id) INCLUDE (status, total)` enables index-only scans (if the visibility map is current, which vacuum maintains).
- **Partial indexes:** `WHERE status = 'PENDING'` indexes only the rows you query, small and hot. Great for queues and soft deletes (`WHERE deleted_at IS NULL`).
- **Expression indexes:** `ON users (lower(email))` to make `WHERE lower(email) = ?` indexable.
- **Every index costs writes:** each insert updates every index; non-HOT updates too. Find unused ones with `pg_stat_user_indexes.idx_scan = 0`.
- **Build online:** `CREATE INDEX CONCURRENTLY` (no write lock, slower, can leave an INVALID index on failure that you must drop).

## How the planner decides

```mermaid
flowchart LR
  Q[SQL] --> P[Parse and rewrite]
  P --> PL[Planner: enumerate plans]
  ST[(pg_statistic: row counts, MCVs, histograms, ndistinct)] --> PL
  PL --> C{Lowest estimated cost}
  C --> EX[Executor]
```

The planner is cost-based: it estimates rows for each step from statistics, then picks scan and join methods.

| Scan | Chosen when |
|---|---|
| Seq scan | Large fraction of the table, or small table |
| Index scan | Few rows, random heap access acceptable |
| Index-only scan | All needed columns in the index and pages all-visible |
| Bitmap heap scan | Medium selectivity, or combining two indexes with AND/OR |

| Join | Good when |
|---|---|
| Nested loop | Outer side small, inner side has an index |
| Hash join | Larger unsorted inputs, equality join, hash fits in `work_mem` |
| Merge join | Both inputs already sorted on the join key |

## Reading EXPLAIN like a senior

Always use `EXPLAIN (ANALYZE, BUFFERS)` on a realistic dataset.

1. **Compare estimated rows with actual rows.** A 100× miss is the root cause of most bad plans (nested loop chosen for what turns out to be a million rows).
2. **Look at `Buffers: shared hit/read`.** Reads mean disk or OS cache; high hit counts still mean lots of work.
3. **Look for `Sort Method: external merge`** (spilling to disk: raise `work_mem` for that query) and `Rows Removed by Filter` (an index that does not match the predicate).
4. **Fix the estimate before forcing the plan:** `ANALYZE`, raise the statistics target for skewed columns, or add **extended statistics** (`CREATE STATISTICS ... (dependencies, ndistinct)`) for correlated columns like `city` and `zip`. Core Postgres had no planner hints for years; PostgreSQL 19 ships the `pg_plan_advice` and `pg_stash_advice` extensions to pin a plan. Treat them as an emergency tool, not the first fix.

:::warn Classic traps
- **Function or cast on the column** (`WHERE date(created_at) = ...`, or comparing `varchar` with a `numeric` parameter): the index cannot be used. Rewrite as a range or add an expression index.
- **Leading wildcard** `LIKE '%term'`: needs a trigram GIN index or a search engine.
- **OFFSET pagination**: `OFFSET 100000` reads and discards 100k rows. Use keyset pagination: `WHERE (created_at, id) < (?, ?) ORDER BY created_at DESC, id DESC LIMIT 20`.
- **`NOT IN` with NULLs** returns nothing; use `NOT EXISTS`.
- **Generic plans for prepared statements:** after five executions Postgres may switch to a generic plan that ignores the parameter's skew. `plan_cache_mode = force_custom_plan` for that statement is the fix.
:::

## N+1 and the ORM

The ORM loads 50 orders, then lazily issues one query per order for its items: 51 round trips. Detect with `pg_stat_statements` (high `calls`, tiny `mean_exec_time`) or Hibernate statistics. Fix with a join fetch, `@EntityGraph`, or batch fetching (`IN (...)` with 50 ids). See [Spring Data JPA](#spring-jpa-page).

## Tools you name in an incident

- `pg_stat_statements`: top queries by total time; the first thing to look at.
- `auto_explain`: logs plans of slow queries automatically.
- `pg_stat_user_tables` / `pg_stat_user_indexes`: seq scans on big tables, unused indexes.
- `pg_locks` joined with `pg_stat_activity`: who blocks whom.

## Quick check

:::q[mid] Index on (status, created_at) or (created_at, status) for "latest 20 PENDING orders"?
`(status, created_at)`: equality first, then the sort column, so Postgres seeks to `PENDING` and reads the newest 20 in order, no sort. Even better, a partial index `ON orders (created_at) WHERE status = 'PENDING'` if that is the hot query.
:::

:::q[mid] The query uses an index in staging but a seq scan in production. Why?
Different data distribution and statistics: in production the predicate may match a large fraction of rows (so a seq scan is genuinely cheaper), statistics may be stale, or the parameter type differs and prevents index use. Compare `EXPLAIN (ANALYZE, BUFFERS)` in both, check estimated vs actual rows, run `ANALYZE`.
:::

:::q[senior] A dashboard query on a 300M-row events table takes 40 s. What options do you consider, cheapest first?
(1) Right index (composite or covering) and keyset pagination; (2) fix estimates with `ANALYZE` / extended statistics; (3) partition by time so the query prunes to recent partitions; (4) BRIN on the timestamp if data arrives in order; (5) a materialised rollup table refreshed incrementally; (6) move analytics to a columnar store (ClickHouse) fed by CDC. Say which you would try first and how you would measure.
:::

:::q[senior] When does adding an index make the system slower?
Write-heavy tables: every insert and non-HOT update must maintain every index, adding WAL and I/O; an index on a frequently changing column also prevents HOT updates and increases bloat. Unused indexes also consume cache that the working set needs. Measure write latency and `idx_scan` before and after.
:::
