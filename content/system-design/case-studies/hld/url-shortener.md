# URL shortener

The classic warm-up HLD. Because everyone knows the basic answer, the bar is in the deep dives: **key generation without collisions or coordination bottlenecks**, **a read path that survives a viral link**, and **analytics that do not slow down redirects**. Follows the [HLD framework](#playbook-hld).

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Create a short link for a long URL (optional custom alias, expiry) | Redirect p99 < 50 ms globally |
| Redirect short → long | 99.99% availability for redirects (creation can be less) |
| Basic analytics: clicks per link over time, referrer, country | Links never collide; never point to the wrong URL |
| Delete or disable abusive links | Durable: a created link works for years |

Clarify: read/write ratio (assume 100:1), whether the same long URL should return the same short code (usually no, per user), and whether links are guessable (privacy: avoid sequential codes for private links).

## 2. Estimates

- 100M new links per month ≈ **40 writes/s** average, peak ~400/s.
- 100:1 reads → **4k redirects/s** average, peaks of 40k+/s, viral links far higher on single keys.
- Storage: 100M × 12 months × 5 years = 6B links × ~500 bytes ≈ **3 TB**. Fits a sharded KV store or a partitioned relational DB.
- Code length: base62 with 7 characters = 62^7 ≈ **3.5 trillion** codes, plenty for 6B.

## 3. API and data model

```text
POST /api/links        {longUrl, customAlias?, expiresAt?}  → 201 {code, shortUrl}
GET  /{code}           → 301/302 Location: longUrl  (or 404/410)
GET  /api/links/{code}/stats?from&to&granularity
DELETE /api/links/{code}
```

`links(code PK, long_url, owner_id, created_at, expires_at, status)`; an index on `owner_id` for "my links". Click events go to a separate analytics store.

**301 vs 302:** 301 (permanent) lets browsers cache the redirect, which cuts load but hides repeat clicks from analytics and makes later edits impossible for cached clients. Most shorteners use **302** (or 307) for control and analytics, with CDN caching on their side.

## 4. High-level design

```mermaid
flowchart LR
  U[User] --> CDN[CDN / edge]
  CDN -->|miss| RS[Redirect service]
  RS --> C[(Redis cache)]
  RS -->|miss| DB[(Links store)]
  RS -->|click event, async| K[Kafka]
  K --> AGG[Stream aggregator] --> OLAP[(ClickHouse)]
  A[Creator] --> API[Link API] --> KG[Key generator]
  API --> DB
  API --> SAFE[Safe-browsing check]
```

Write path: validate and normalise the URL, check abuse lists, get a code, insert with a uniqueness guarantee, return. Read path: edge → cache → DB, respond with a redirect, emit a click event asynchronously.

## 5. Deep dives

### Key generation

| Approach | How | Trade-offs |
|---|---|---|
| Hash the URL (MD5/SHA) and take 7 chars | Deterministic | Collisions must be detected and resolved (retry with salt); same URL → same code across users (privacy) |
| **Counter + base62** | Unique id → base62 | No collisions; sequential codes are guessable (scramble with a bijective permutation, e.g. multiply by a large odd number modulo 62^7, or Feistel) |
| **Range allocation** | Each API node leases a block of 1M ids from a coordinator (DB row or ZooKeeper) and allocates locally | No per-request coordination; a crash wastes part of a block (harmless) |
| Snowflake-style ids | Time + machine + sequence | 64-bit ids give ~11 base62 chars; longer codes |
| Random 7 chars + insert-if-absent | Random, unguessable | Collision probability rises as the space fills; retry on conflict (cheap at 6B / 3.5T) |

Recommended answer: **range allocation + base62 + a reversible scramble** for public links (no collisions, no hot coordinator), or **random + conditional insert** when unguessability matters most. Custom aliases go through the same conditional insert (`INSERT ... IF NOT EXISTS` or a unique constraint). See [ID generation](#fund-id-generation).

### Read path at scale

- **Caching:** the working set follows a power law. Redis with LRU/LFU holding the hot 20% (~600 GB at full scale is too much; the hot set of recent and popular links is much smaller). Cache negative lookups briefly to stop scans for random codes.
- **CDN/edge caching** of redirects with short TTLs (minutes) absorbs viral spikes on single keys; this also solves the hot key problem for Redis.
- **Store:** key-value access by code → DynamoDB/Cassandra (partition by code) or Postgres partitioned by hash of code. Reads at 40k/s mostly hit cache.
- **Multi-region:** redirect service and read replicas in each region; writes go to a home region (40/s is tiny) or a multi-region store; new links may take a second to appear elsewhere, mitigated by reading through to the home region on a miss.

### Analytics without slowing redirects

The redirect handler publishes a click event (code, timestamp, IP-derived country, user agent, referrer) to Kafka **fire-and-forget with a local buffer**, never blocking the response. A Flink or consumer job aggregates per code per minute into ClickHouse; raw events land in object storage for reprocessing. Deduplicate bot traffic with user-agent filters and rate heuristics. See [Flink](#flink-page).

### Abuse and safety

Check new URLs against safe-browsing lists and internal blocklists, rate limit creation per user and IP ([rate limiter HLD](#hld-rate-limiter)), allow disabling a code (status flag checked on redirect; purge from cache and CDN), and show an interstitial for flagged links.

## 6. Scale, failures, wrap-up

| Failure | Behaviour |
|---|---|
| Redis down | Fall back to DB with a concurrency limit; CDN still serves hot links |
| Key coordinator down | Nodes keep allocating from their leased ranges for hours |
| Kafka down | Click events buffered locally then dropped with a metric; redirects unaffected |
| DB region outage | Redirects for cached links continue; creation fails over to another region |

## Follow-up questions

:::q[mid] How do you handle link expiry?
Store `expires_at`; the redirect service checks it on read (return 410) and sets cache TTL to min(default, time to expiry). A background job or store TTL (DynamoDB/Cassandra TTL) deletes expired rows later. Do not reuse expired codes for a long time (old links in the wild would point somewhere new).
:::

:::q[senior] How would you make codes unguessable but still collision-free with a counter?
Apply a keyed bijective permutation to the counter value before base62 encoding: a small Feistel network over the 41-bit space (62^7 < 2^42), or multiplication by a secret odd constant modulo 2^k followed by cycle-walking into the valid range. Bijective means no collisions; keyed means codes are not sequential. Not cryptographically strong, but enough against enumeration; add rate limits on 404s.
:::

:::q[senior] One link goes viral at 500k redirects per second. What breaks first and what do you do?
The single cache key's shard and the redirect service instances in the hot region. CDN caching of the redirect response with a short TTL absorbs nearly all of it; at the application layer, an in-process L1 cache in each redirect instance for hot codes; analytics events batched locally and sampled if Kafka lags. Prove it with the click events: counts may be estimated from sampled events with a multiplier.
:::
