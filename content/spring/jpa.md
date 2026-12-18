# Spring Data JPA and Hibernate

JPA is where Java services lose most of their database performance. Interviewers ask about the persistence context, the N+1 problem, fetch strategies, optimistic locking, and when to drop down to SQL. Database background: [Postgres indexes and queries](#pg-indexes).

## The persistence context (first-level cache)

```mermaid
stateDiagram-v2
  [*] --> Transient: new Order()
  Transient --> Managed: persist()
  Managed --> Managed: change a field (dirty checking)
  Managed --> Detached: transaction ends / clear()
  Detached --> Managed: merge() returns a managed copy
  Managed --> Removed: remove()
  Removed --> [*]: flush and commit
```

- Within one transaction, each entity is loaded **once** per id; repeated `findById` returns the same instance.
- **Dirty checking:** at flush, Hibernate compares managed entities with their snapshots and issues UPDATEs automatically. No `save()` needed for managed entities.
- **Flush** happens before commit and before queries that might be affected (`FlushMode.AUTO`), so SQL order differs from your code order.
- Large batches: the context grows with every loaded entity; `flush()` + `clear()` every N items, or use a stateless approach.

## N+1 and fetching

```java
List<Order> orders = orderRepo.findByStatus(PENDING);   // 1 query
for (Order o : orders) o.getItems().size();             // + N lazy queries
```

| Fix | How | Caveat |
|---|---|---|
| **Fetch join** | `@Query("select o from Order o join fetch o.items where o.status = :s")` | Joining two collections multiplies rows (cartesian); paging with fetch joins on collections is done in memory (warning HHH90003004) |
| **`@EntityGraph`** | `@EntityGraph(attributePaths = "items")` on the repository method | Same cartesian caveats |
| **Batch fetching** | `hibernate.default_batch_fetch_size=50` | N+1 becomes N/50+1 with `IN (...)`; works with paging; a great global default |
| **DTO projections** | `select new com.x.OrderSummary(o.id, o.total) ...` or interface projections | Read-only, fetches only needed columns; best for list screens |

Default all associations to **LAZY** (`@ManyToOne` is EAGER by default: change it). EAGER cannot be undone per query and causes surprise joins or N+1.

`LazyInitializationException` means you touched a lazy association outside the transaction. The fix is fetching what you need in the query, **not** enabling open-session-in-view (Boot enables `spring.jpa.open-in-view` by default and warns; turn it off so lazy loading cannot leak into the web layer and hold connections).

## Identifiers and batching

- `GenerationType.IDENTITY` (auto-increment) **disables JDBC insert batching** in Hibernate, because the id is known only after each insert. Use `SEQUENCE` with a pooled optimiser (`allocationSize = 50`) for bulk inserts.
- Enable `hibernate.jdbc.batch_size` and `order_inserts`/`order_updates`.
- UUID ids: prefer time-ordered (UUIDv7) for index locality.

## Concurrency control

| Mechanism | How | Use |
|---|---|---|
| **Optimistic** | `@Version` column; UPDATE ... WHERE version = ?; `OptimisticLockException` on conflict | Default for user edits; retry or return 409 |
| Pessimistic | `@Lock(PESSIMISTIC_WRITE)` → `SELECT ... FOR UPDATE` | Hot rows with real contention (inventory, balances) |
| Atomic SQL | `@Modifying @Query("update Stock s set s.qty = s.qty - 1 where s.id = :id and s.qty > 0")` | Counters: no read-modify-write at all |

Note that `@Modifying` queries bypass the persistence context; clear it (`clearAutomatically = true`) to avoid stale entities.

## equals and hashCode for entities

Do not use all fields (lazy collections, changing state). Options: a natural business key that never changes, or the id with care (null before persist: return a constant `hashCode` per class and compare ids only when non-null). Records cannot be entities.

## When to leave JPA

Complex reporting, bulk updates, window functions and heavy reads are often clearer and faster with **jOOQ**, `JdbcClient` (Spring 6.1) or native SQL. Use JPA for aggregate-oriented writes, SQL for read models. That split is a strong senior answer.

## Quick check

:::q[mid] What is the N+1 problem and how do you detect it in production?
Loading N parents with one query, then lazily loading each parent's association with one query per parent. Detect with Hibernate statistics or SQL logging in tests (assert query counts with a library such as datasource-proxy), `pg_stat_statements` showing very high call counts for a simple query, and traces showing many identical spans per request.
:::

:::q[mid] Why does `save()` sometimes issue a SELECT first?
For an entity with an assigned (non-generated) id, Spring Data's `save` cannot tell whether it is new, so it calls `merge`, which selects the row first. Implement `Persistable<ID>` with an `isNew()` flag, or use generated ids, to make it call `persist` directly.
:::

:::q[senior] A list endpoint with pagination takes 3 s and uses 1 GB of heap. You see the HHH90003004 warning. Explain and fix.
A fetch join on a collection combined with paging makes Hibernate load all matching rows and paginate in memory. Fix: page over parent ids first (`select o.id ... order by ... limit`), then fetch those parents with their collections in a second query (`where o.id in :ids` with a fetch join or batch fetching), or use a DTO projection that returns only the list columns. Add the right composite index for the paging query.
:::

:::q[senior] Two admins edit the same product. How do you prevent lost updates end to end?
`@Version` on the entity; the API returns the version as an `ETag`; updates require `If-Match`; the service loads the entity, checks the version matches, applies changes; Hibernate's UPDATE includes `where version = ?`. A conflict returns 412 or 409 with the current state so the client can merge. This works across requests, unlike database locks.
:::
