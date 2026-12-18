# Redis: interview question bank

Pages: [Core model](#redis-core), [Persistence and cluster](#redis-cluster), [Patterns](#redis-patterns).

:::q[basic] When would you not use Redis?
As the only store for data you cannot lose (money, orders), for datasets much larger than RAM, for complex queries or joins, or when you need replayable event history. Also when an in-process cache suffices and the network hop is not worth it.
:::

:::q[basic] What is the difference between EXPIRE-based eviction and maxmemory eviction?
TTL expiry removes keys whose time is up (lazily and by sampling). Maxmemory eviction removes keys before they expire when memory is full, according to the policy (LRU, LFU, TTL, or refuse writes).
:::

:::q[mid] How do you make "check then update" atomic in Redis?
Prefer a single command that does both (`SET NX`, `INCR`, `ZADD GT`). Otherwise a Lua script or function, which runs atomically. `WATCH`/`MULTI`/`EXEC` gives optimistic concurrency with retries. In a cluster, all keys must share a slot (hash tags).
:::

:::q[mid] Pipelining vs transactions vs Lua?
Pipelining sends many commands without waiting for each reply: fewer round trips, no atomicity. `MULTI`/`EXEC` guarantees the queued commands run without interleaving, but you cannot use a read result to decide a later command. Lua can read, branch and write atomically, at the cost of blocking the node while it runs.
:::

:::q[mid] How do you find and fix big keys?
`redis-cli --bigkeys` or `--memkeys`, `MEMORY USAGE key`, and slow log entries. Fix by splitting (hash buckets by id modulo, time-bucketed keys), capping (`LTRIM`, `XADD MAXLEN ~`), and deleting with `UNLINK` so freeing memory does not block.
:::

:::q[senior] Design a cache for product pages: 50M products, 100k reads per second, updates a few per second.
Cache-aside in Redis Cluster with TTL of minutes plus jitter, invalidated by CDC events from the product database (Debezium → Kafka → invalidator) so updates propagate within a second. L1 in-process cache (Caffeine, a few seconds) for the hottest products to absorb hot keys. Single-flight on miss to avoid stampede. Negative caching for unknown ids. Size: only the hot set (say 5M × 5 KB = 25 GB) plus replicas. Measure hit ratio, p99 latency and DB QPS.
:::

:::q[senior] Your Redis p99 latency jumped from 1 ms to 80 ms. How do you debug?
`SLOWLOG GET` for slow commands (KEYS, big HGETALL, Lua); `LATENCY DOCTOR`; check for fork events (RDB/AOF rewrite) and THP; CPU saturation of the main thread (`INFO cpu`); swapping; network saturation from big values; a client with huge pipelines; evictions churning. Client side: connection pool exhaustion or GC pauses can look like Redis latency, so compare server-side command latency with client-observed latency.
:::

:::q[senior] Redis is down. What should your service do?
Degrade, not fail: the cache path has a short timeout and a circuit breaker; on open circuit, read from the database with a concurrency limit (bulkhead) so the database is not overwhelmed, and serve stale data from the L1 cache where acceptable. Rate limiting fails open or closed by policy (usually open for user traffic, closed for expensive endpoints). Sessions may require re-login if they lived only in Redis.
:::
