# PostgreSQL: transactions, isolation and locking

SDE2/SDE3 interviews test whether you can pick the right isolation level and locking approach for a real bug (double booking, lost update, negative balance) and explain what Postgres does differently from the textbook.

## Isolation levels in Postgres

| Level | Postgres behaviour | Anomalies still possible |
|---|---|---|
| Read uncommitted | Same as read committed (Postgres never shows dirty data) | Same as read committed |
| **Read committed** (default) | Each **statement** sees a fresh snapshot | Non-repeatable reads, lost updates with read-modify-write in the app, write skew |
| **Repeatable read** | One snapshot for the whole **transaction** (snapshot isolation). A concurrent update to a row you then try to update fails with a serialization error | Write skew |
| **Serializable** | Snapshot isolation plus SSI: detects dangerous read/write dependency cycles and aborts one transaction | None; you must retry on `40001` |

:::tip The one-liner
"Postgres repeatable read is snapshot isolation, which prevents lost updates on the same row but not write skew across rows. For invariants that span rows I either lock explicitly with `SELECT ... FOR UPDATE`, add a constraint, or use serializable with a retry loop."
:::

## The anomalies with concrete examples

```mermaid
sequenceDiagram
  participant A as Txn A
  participant DB as Postgres
  participant B as Txn B
  A->>DB: SELECT balance (100)
  B->>DB: SELECT balance (100)
  A->>DB: UPDATE balance = 100 - 30
  B->>DB: UPDATE balance = 100 - 50
  Note over DB: Read committed: B overwrites A, balance 50 (lost update)
```

**Lost update** fixes, best first:
1. Do it atomically in SQL: `UPDATE accounts SET balance = balance - 30 WHERE id = ? AND balance >= 30` and check the row count.
2. Pessimistic: `SELECT ... FOR UPDATE` then update.
3. Optimistic: `version` column, `UPDATE ... WHERE id = ? AND version = ?`, retry on 0 rows (JPA `@Version`).
4. Repeatable read: the second update gets a serialization error; retry.

**Write skew:** two on-call doctors both check "at least one other doctor is on call" and both go off call. Each updates a different row, so row locks do not conflict and snapshot isolation allows it. Fixes: serializable, or lock the set you read (`SELECT ... FROM doctors WHERE shift = ? FOR UPDATE`), or materialise the conflict into a single row you both update.

**Phantoms / double booking:** "no booking overlaps this time range" checked then inserted. Best fix: an **exclusion constraint**: `EXCLUDE USING gist (room_id WITH =, during WITH &&)`. The database enforces it for every writer.

## Row locks

| Clause | Blocks | Use |
|---|---|---|
| `FOR UPDATE` | Other `FOR UPDATE`, updates, deletes | Read-then-modify |
| `FOR NO KEY UPDATE` | Like above but allows `FOR KEY SHARE` (foreign key checks) | What plain `UPDATE` takes on non-key columns |
| `FOR SHARE` | Writers | Ensure a row is not changed while you read |
| `SKIP LOCKED` | Skips locked rows instead of waiting | **Job queues**: workers each grab different rows |
| `NOWAIT` | Errors immediately | Fail fast UX |

```sql
-- A simple, correct job queue on Postgres
WITH next AS (
  SELECT id FROM jobs
  WHERE status = 'READY' AND run_at <= now()
  ORDER BY run_at
  FOR UPDATE SKIP LOCKED
  LIMIT 10
)
UPDATE jobs SET status = 'RUNNING', locked_at = now()
FROM next WHERE jobs.id = next.id
RETURNING jobs.*;
```

## Table locks and migrations

DDL takes heavy locks. `ALTER TABLE ... ADD COLUMN ... DEFAULT` is instant since PG 11, but many changes still need `ACCESS EXCLUSIVE`. The real danger is the **lock queue**: the ALTER waits behind a long-running query, and every new query queues behind the ALTER, so the table freezes.

Safe migration habits:
- `SET lock_timeout = '2s'` on migrations and retry.
- `CREATE INDEX CONCURRENTLY`.
- Add constraints as `NOT VALID`, then `VALIDATE CONSTRAINT` separately (weaker lock).
- Expand and contract: add new column, dual write, backfill in batches, switch reads, drop old column later.

## Deadlocks

Postgres detects deadlocks after `deadlock_timeout` (1 s) and aborts one transaction. Prevent them by locking rows in a consistent order (for example, sort account ids before transferring), keeping transactions short, and never calling remote services inside a transaction.

## Advisory locks

`pg_advisory_xact_lock(key)` is an application-defined mutex held until the transaction ends. Useful for "only one instance runs this cron" or serialising work per tenant without a lock table. Not usable across PgBouncer transaction pooling if you use session-level variants.

## Quick check

:::q[mid] Two requests decrement the same stock row. How do you make it safe without SERIALIZABLE?
Single atomic statement: `UPDATE stock SET qty = qty - 1 WHERE sku = ? AND qty > 0`, check the affected row count. No read-modify-write in the application, no explicit lock needed, works at read committed.
:::

:::q[mid] Why is "SELECT then INSERT if not exists" unsafe, and what do you use?
Two transactions can both see "not exists" and both insert. Use a unique constraint plus `INSERT ... ON CONFLICT DO NOTHING / DO UPDATE` (upsert), which is atomic. For "get or create", PostgreSQL 19 adds `ON CONFLICT DO SELECT ... RETURNING`, which returns the existing row; before that, `DO NOTHING` returns no row and you select again.
:::

:::q[senior] You run payments at serializable. Throughput drops and you see many 40001 errors. What do you do?
Serialization failures are expected; confirm the app retries the whole transaction with backoff. Then reduce conflicts: keep transactions short, mark read-only transactions `READ ONLY` (and `DEFERRABLE` for long reports), add indexes so SSI tracks fewer pages (predicate locks on a seq scan cover the whole table), and move hot invariants to atomic statements or constraints so most transactions can run at read committed.
:::

:::q[senior] Design a multi-worker job queue on Postgres. When would you move off Postgres?
`FOR UPDATE SKIP LOCKED` with a partial index on ready jobs, a lease (`locked_at` + timeout) so crashed workers' jobs are retried, idempotent handlers, and batch claiming. It is fine for thousands of jobs per second with one database. Move to Kafka or a dedicated queue when you need fan-out to many consumers, replay, ordering by key at high volume, or when queue churn causes vacuum pressure on the main database.
:::
