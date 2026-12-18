# Caching and CDNs

Caching is easy to add and hard to get right. Senior answers focus on invalidation, consistency between cache and database, and what happens when the cache misbehaves: stampedes, hot keys, cold starts and outages.

## Where caches live

| Layer | Example | Latency | Notes |
|---|---|---|---|
| Client / browser | HTTP cache, service worker | 0 | Controlled by `Cache-Control`, `ETag` |
| CDN / edge | CloudFront, Akamai, Fastly | Close to user | Static assets, public API responses, video segments |
| Reverse proxy | Nginx, Varnish | In front of app | Full-page and response caching |
| In-process | Caffeine, Guava | Nanoseconds | Per instance, so inconsistent across instances |
| Distributed | Redis, Memcached | Sub-millisecond in-DC | Shared by all instances |
| Database | Buffer pool, query cache | Inside the DB | Not a substitute for the above |

## Read and write patterns

| Pattern | How it works | Pros | Cons |
|---|---|---|---|
| Cache-aside (lazy) | App reads cache; on miss reads DB and fills cache | Simple, only caches what is used | First request slow; race can store stale data |
| Read-through | Cache library loads from DB on miss | Cleaner app code | Same staleness issues |
| Write-through | Write to cache and DB synchronously | Cache always warm | Write latency; caches data never read |
| Write-behind (write-back) | Write to cache, flush to DB asynchronously | Fast writes, batching | Data loss if cache dies before flush |
| Write-around | Write to DB only, cache filled on read | Avoids caching write-only data | Recent writes miss the cache |

**Default answer:** cache-aside with **delete on write** (not update), plus a TTL as a safety net.

## The stale-data race in cache-aside

```mermaid
sequenceDiagram
  participant R as Reader
  participant W as Writer
  participant C as Cache
  participant D as Database
  R->>C: get k (miss)
  R->>D: read k = v1
  W->>D: write k = v2
  W->>C: delete k
  R->>C: set k = v1 (stale, stays until TTL)
```

Mitigations: short TTLs; **delayed double delete** (delete again a few hundred ms after the write); versioned values with compare-and-set; or update the cache from the database's change stream (CDC), which orders updates correctly. Updating the cache on write instead of deleting makes the race worse with concurrent writers.

## Eviction policies

| Policy | Keeps | Good for |
|---|---|---|
| LRU | Recently used | General purpose |
| LFU | Frequently used | Stable popularity skew |
| TTL-based | Fresh items | Data with natural expiry |
| W-TinyLFU (Caffeine) | Frequency with recency window | Best hit ratio in practice for in-process |

Redis offers `allkeys-lru`, `allkeys-lfu`, `volatile-*` variants and `noeviction`. Set `maxmemory` and a policy explicitly.

## Failure modes and fixes

| Problem | What happens | Fix |
|---|---|---|
| Cache stampede (dogpile) | A hot key expires; thousands of requests hit the DB at once | Request coalescing (one loader per key, others wait), lock or lease on refill, early probabilistic refresh, stale-while-revalidate |
| Cache penetration | Requests for keys that don't exist always miss and hit the DB | Cache negative results briefly; Bloom filter of valid keys |
| Cache avalanche | Many keys expire at the same moment, or the cache cluster dies | Add jitter to TTLs; replicate the cache; circuit-break to protect the DB; warm caches before cutover |
| Hot key | One key overloads one cache node | Local in-process cache in front; replicate the key with suffixes; read from replicas |
| Big keys | Large values block Redis (single-threaded command execution) | Split values, compress, avoid `KEYS` and huge `HGETALL` |

## Cache consistency choices

- **TTL only:** simplest; staleness up to the TTL. Fine for catalogs, profiles, feeds.
- **Invalidate on write:** delete on every write path; must cover every writer (batch jobs too).
- **CDC-driven invalidation:** a consumer of the DB change log deletes or updates keys; catches every writer, ordered.
- **No caching:** for data that must be exactly right (balances, inventory decrements). Cache reads for display, never for the decision.

## CDN specifics

- Cache key = URL plus selected headers; strip cookies and tracking query params for cacheable content.
- **Versioned URLs** (`app.3f2a1c.js`) let you set long TTLs and never invalidate.
- Purges are slow and rate limited; design to not need them.
- `stale-while-revalidate` and `stale-if-error` keep serving during origin trouble.
- Origin shield (a mid-tier cache) protects the origin from many edge misses at once.

## Quick check

:::q[mid] Should you update or delete the cache entry when the database changes?
Delete. Updating with concurrent writers can leave the cache holding an older value than the database, depending on which update reaches the cache last. Deleting means the next read reloads the current value. Keep a TTL as a backstop for missed deletes.
:::

:::q[senior] A popular key expires and the database falls over. Walk through your fix.
That is a stampede. Short term: request coalescing so only one request per key reloads while others wait or get the stale value; serve stale-while-revalidate. Longer term: refresh hot keys before expiry (probabilistic early expiration), add TTL jitter, keep a local in-process cache layer for the hottest keys, and protect the database with a circuit breaker and connection limits so it degrades instead of collapsing.
:::

:::q[senior] Your Redis cluster goes down. What happens to the system?
If the design assumed the cache is always there, all traffic falls through to the database and it collapses. A resilient design treats the cache as optional: circuit breaker around cache calls, rate limiting or load shedding on the DB path, a small in-process cache for the hottest keys, replicated Redis with automatic failover, and gradual warm-up when it returns. Capacity plan the database for some level of cache-miss traffic.
:::

:::q[senior] How would you cache data that differs per user, such as a personalised feed?
Cache the shared building blocks (post bodies, user profiles) by id in a distributed cache, and the per-user structure (list of post ids) separately with a shorter TTL or event-driven updates. Assemble on read. Don't cache fully rendered per-user pages at the CDN unless keyed safely; leaking one user's data via a shared cache key is a real incident class.
:::
