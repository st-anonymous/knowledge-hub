# Redis: patterns and their failure modes

Every HLD round uses Redis somewhere. The senior signal is naming the failure mode of each pattern before the interviewer does. Background on cache strategies is in [Caching and CDNs](#fund-caching).

## Cache-aside, done properly

```mermaid
sequenceDiagram
  participant A as App
  participant R as Redis
  participant D as Database
  A->>R: GET product:42
  R-->>A: miss
  A->>D: SELECT product 42
  D-->>A: row
  A->>R: SET product:42 value EX 300 (plus jitter)
  Note over A,D: On update: write DB, then DEL product:42
```

| Failure mode | What happens | Fix |
|---|---|---|
| **Stale after update** | Write DB, then the cache delete fails or races with a reader that re-populates old data | Delete (not update) after commit; short TTL as a safety net; for strict cases, delete again after a delay or drive invalidation from CDC |
| **Stampede (dogpile)** | A hot key expires and thousands of requests hit the DB at once | Single-flight per key (lock with `SET NX` so one request rebuilds, others wait or serve stale), probabilistic early refresh, or never-expire plus background refresh |
| **Avalanche** | Many keys expire at the same moment (same TTL set at deploy) | Add random jitter to TTLs; warm the cache gradually |
| **Penetration** | Requests for ids that do not exist always miss and hit the DB | Cache negative results briefly; Bloom filter of valid ids |
| **Hot key** | One key's traffic saturates one shard | Local in-process cache with short TTL, key replication with suffixes |

## Distributed lock

```text
SET lock:order:42 <random-token> NX PX 30000     # acquire with a lease
... do work ...
-- release only if we still own it (Lua, atomic)
if redis.call("GET", KEYS[1]) == ARGV[1] then return redis.call("DEL", KEYS[1]) else return 0 end
```

:::warn Why this is not enough for correctness
A process can pause (GC, VM stall) longer than the lease; the lock expires, another process acquires it, and now both act. Failover can also lose the lock key (async replication). **Redlock** (majority of 5 independent nodes) reduces the failover risk but not the pause problem. The fix is a **fencing token**: a monotonically increasing number issued with the lock, and the protected resource rejects writes with an older token. If the resource cannot check tokens, use Redis locks only for efficiency (avoid duplicate work), not for correctness, and use a consensus system (etcd, ZooKeeper) or database constraints when correctness matters.
:::

## Rate limiting

| Algorithm | Redis shape | Trade-off |
|---|---|---|
| Fixed window | `INCR rl:{user}:{minute}` + `EXPIRE` | Simple; allows 2× burst at window edges |
| Sliding window log | Sorted set of timestamps: `ZREMRANGEBYSCORE`, `ZCARD`, `ZADD` in one Lua script | Exact; memory per request |
| Sliding window counter | Two fixed windows weighted by overlap | Close enough, O(1) memory |
| Token bucket | Hash `{tokens, last_refill}` updated in Lua | Allows controlled bursts; the usual production choice |

Run the check-and-update in **one Lua script** so it is atomic. The in-process version with strategies is the [rate limiter LLD](#lld-rate-limiter); the distributed design comes in the HLD case study.

## More patterns

- **Session store:** hash per session with TTL refreshed on access; replicas for reads; sticky sessions not needed.
- **Idempotency keys:** `SET idem:{key} <status> NX EX 86400`; if the set fails, return the stored response. Store the final result in the database if it must survive Redis loss.
- **Leaderboards:** sorted set per board per period; `ZREVRANK` for "my rank"; for millions of players, approximate rank via score buckets.
- **Delayed jobs:** sorted set with score = due time; workers pop due items with `ZRANGEBYSCORE ... LIMIT` + `ZREM` in Lua (or use Streams).
- **Counting uniques:** HyperLogLog per day; `PFMERGE` for a week.
- **Geo search:** `GEOADD drivers lon lat id`, `GEOSEARCH ... BYRADIUS 2 km`; update positions every few seconds.
- **Streams as a queue:** consumer groups with `XREADGROUP`, `XACK`, and `XAUTOCLAIM` for stuck messages; cap with `MAXLEN ~`. Good for modest volume; prefer Kafka for long retention, replay at scale and high throughput.

## Redis in AI applications

Job descriptions for AI platform roles list Redis for these jobs:

| Use | Shape | Watch out for |
|---|---|---|
| **Semantic cache** | Embed the question, find the nearest cached question by vector search, return its answer if it is close enough | A loose threshold returns a wrong answer with confidence. Scope entries by tenant, permissions, model and prompt version, and expire them |
| **Exact cache** | Hash of model, prompt and parameters as the key | Safe but rarely hits for free text. Good for embeddings of unchanged chunks |
| **Vector search** | Redis query engine (HNSW or flat indexes with filters), or vector sets (`VADD`, `VSIM`) since Redis 8 | Vectors live in RAM. See [vector databases](#ai-vector-page) for sizing |
| **Conversation and agent state** | History per session with a TTL, or a [LangGraph checkpointer](#ai-langgraph-page) | Eviction deletes a paused run. Use `noeviction` and persistence, apart from the cache |
| **Token budgets** | Rate limit on tokens rather than requests, per user or tenant | The output size is unknown up front: reserve an estimate, then correct it |

## Redis vs alternatives (one line each)

| Instead of Redis | When |
|---|---|
| Caffeine (in-process) | Per-instance cache with no network hop; combine as an L1 in front of Redis |
| Memcached | Pure cache, multi-threaded, simple strings; no persistence or rich types |
| Kafka | Durable, replayable event log at high throughput |
| etcd / ZooKeeper | Correct leader election and locks (consensus) |
| DynamoDB / Cassandra | Durable key-value at large scale |

## Quick check

:::q[mid] Why delete the cache entry on update instead of writing the new value?
Two concurrent writers can update the cache in a different order than they committed to the database, leaving the older value cached forever. Deleting forces the next reader to load the committed state. A small race still exists (a reader loads old data just before the delete and writes it after), which TTL bounds; CDC-driven invalidation narrows it further.
:::

:::q[senior] Is a Redis lock safe for preventing double charging a customer?
No, not by itself: lease expiry during a pause and failover can let two holders proceed. Prevent double charging with an idempotency key enforced by a unique constraint in the payments database (or the payment provider's idempotency key), and use the Redis lock only to avoid wasted concurrent work.
:::

:::q[senior] Would you put a semantic cache in front of an LLM support bot?
Only for questions whose answer is the same for everyone, such as policy questions. Personal questions ("where is my order") must bypass it. Start with a strict similarity threshold, tune it on labelled question pairs that look alike but need different answers, and clear entries when the source document changes. Report hit rate together with wrong-hit rate, since a cache that answers the wrong question costs more than the tokens it saves.
:::
