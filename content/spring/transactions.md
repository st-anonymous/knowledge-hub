# Spring transactions

`@Transactional` is the most misunderstood annotation in Spring interviews. Know how it works (a proxy plus a transaction manager bound to the thread), what propagation and isolation mean in practice, and the classic bugs: self-invocation, checked exceptions, remote calls inside transactions, and events published before commit. Background on the proxy mechanism: [Spring Core](#spring-di-page). Database side: [Postgres transactions](#pg-transactions).

## How it works

1. The bean is proxied. On entry to a `@Transactional` method, the `TransactionInterceptor` asks the `PlatformTransactionManager` (JPA, JDBC, or R2DBC for reactive) to begin or join a transaction.
2. The connection (or `EntityManager`) is bound to the **current thread** via `TransactionSynchronizationManager`. Repositories called on that thread use it.
3. On return: commit (JPA flushes pending changes first). On a `RuntimeException` or `Error`: roll back. On a checked exception: **commit**, unless `rollbackFor` says otherwise.

Consequence: work done on **another thread** (`@Async`, `CompletableFuture.supplyAsync`, parallel streams) is **not** in the transaction.

## Propagation

| Propagation | Behaviour | Use |
|---|---|---|
| **REQUIRED** (default) | Join existing or start new | Almost everything |
| **REQUIRES_NEW** | Suspend outer, start an independent one (new connection) | Audit log that must persist even if the outer fails; per-item commits in a batch |
| NESTED | Savepoint inside the outer transaction (JDBC only) | Partial rollback of a step |
| SUPPORTS / NOT_SUPPORTED / NEVER / MANDATORY | Run with/without, or assert | Rare; MANDATORY documents "must be called inside a transaction" |

:::warn The silent rollback-only trap
Inner method (REQUIRED, same transaction) throws a runtime exception, the outer method catches it and continues. The shared transaction was already marked **rollback-only**, so the outer commit throws `UnexpectedRollbackException`. Either let the exception propagate, or run the inner work in REQUIRES_NEW if it really is independent.
:::

## Isolation, read-only and timeouts

- `isolation` maps to the database's levels (default: database default, read committed for Postgres).
- `readOnly = true`: hints to the driver and Hibernate (no dirty checking, flush mode manual), and can route to replicas with a routing data source. Good default for query services.
- `timeout`: rolls back long transactions; prevents lock hogging.

## Patterns and anti-patterns

| Do | Don't |
|---|---|
| Keep transactions short and in the service layer | Call remote HTTP services or send emails inside a transaction (holds DB connection and locks; side effects cannot roll back) |
| Use `@TransactionalEventListener(phase = AFTER_COMMIT)` or an **outbox table** for side effects | Publish Kafka events inside the transaction and hope both succeed (dual write) |
| Use `TransactionTemplate` for programmatic boundaries (loops, partial commits) | Put `@Transactional` on private methods or rely on self-invocation |
| Set `rollbackFor = Exception.class` in teams that use checked exceptions | Catch and swallow exceptions inside a transactional method |
| Size the connection pool (HikariCP) to the DB's capacity, not the thread count | Open a transaction per HTTP request for the whole request (open-session-in-view style) |

## The transactional outbox in Spring

```mermaid
sequenceDiagram
  participant S as OrderService
  participant DB as Database
  participant R as Relay (Debezium or poller)
  participant K as Kafka
  S->>DB: BEGIN, insert order, insert outbox event, COMMIT
  R->>DB: read new outbox rows (CDC or SELECT ... FOR UPDATE SKIP LOCKED)
  R->>K: publish event (idempotent producer)
  R->>DB: mark sent (poller) or advance offset (CDC)
```

The order and its event commit atomically; delivery is at least once, so consumers dedupe by event id. See [Kafka patterns](#kafka-patterns).

## Quick check

:::q[mid] Will an @Async method called from a @Transactional method see the uncommitted data?
No. It runs on another thread with its own (or no) transaction and connection; it sees only committed data, and the outer transaction may not have committed yet. If it must run after the data is visible, trigger it from an `AFTER_COMMIT` transactional event listener.
:::

:::q[mid] What does readOnly=true actually do?
Spring sets the connection read-only (driver and DB may optimise, Postgres rejects writes), Hibernate skips dirty checking and snapshot copies for loaded entities (less memory and CPU), and a routing data source can send it to a replica. It does not by itself prevent all writes in every setup; it is a hint plus some enforcement.
:::

:::q[senior] Process 100k records so that each record commits independently and failures don't stop the batch. Design it in Spring.
Outer method not transactional (or read-only to page through ids with keyset pagination). For each chunk, call a separate bean's method with `REQUIRES_NEW` (or `TransactionTemplate`) that processes one record or a small batch and commits; catch and record failures per record into an error table; make processing idempotent so reruns are safe. Or use Spring Batch with chunk-oriented steps, skip and retry policies, and restartable job state.
:::

:::q[senior] Users report duplicate orders when they double-click. The service uses @Transactional. Why doesn't that help?
Two requests run two independent transactions; each checks "no pending order" and inserts, and nothing serialises them. Transactions give atomicity and isolation per transaction, not uniqueness across them. Fix with a unique constraint (idempotency key or a natural key), an upsert, or a lock on a parent row (`SELECT ... FOR UPDATE` on the cart).
:::
