# Redis: core model and data structures

Redis is an in-memory data structure server. Interviewers rarely ask "what is Redis"; they ask why it is fast with one thread, which structure fits a use case, what happens when memory runs out, and what you lose when a node dies. This page covers the first three.

:::note Redis, Valkey and licences
In 2024 Redis moved from BSD to source-available licences, and the Linux Foundation forked it as **Valkey** (now used by AWS ElastiCache and others). Redis 8 added AGPLv3 as an option. For interviews they behave the same; mention "Redis or Valkey" if asked about managed options.
:::

## Why it is fast

```mermaid
flowchart LR
  C1[Client] --> EL
  C2[Client] --> EL
  C3[Client] --> EL
  subgraph Node[Redis process]
    IO[I/O threads: read and write sockets] --> EL[Single command thread: event loop]
    EL --> MEM[(In-memory data structures)]
    EL -.-> AOF[AOF and RDB via fork]
  end
```

- **Memory only**: no disk on the read or write path (persistence is asynchronous).
- **Single-threaded command execution**: no locks, no context switches; every command is atomic. Since 6.0, optional I/O threads handle socket reads and writes, but commands still run one at a time.
- **Efficient encodings**: small hashes, lists and sorted sets use compact listpacks; integers are shared; sets of small integers use intsets.
- **Event loop with epoll** multiplexes thousands of connections.

:::warn The consequence
One slow command blocks every client on that node. `KEYS *`, `HGETALL` on a million-field hash, `SMEMBERS` on a huge set, `DEL` of a big key, or a long Lua script stall everything. Use `SCAN`/`HSCAN`, `UNLINK` (frees memory in the background), and keep keys small.
:::

Throughput: roughly 100k+ simple ops per second per core, more with pipelining. Latency: sub-millisecond inside a data centre; the network round trip usually dominates, which is why **pipelining** and **batching** matter.

## Data structures and what each is for

| Type | Key commands | Complexity | Typical use |
|---|---|---|---|
| String | `GET`, `SET key val NX PX 30000`, `INCR`, `MGET` | O(1) | Cache entries, counters, locks, idempotency keys |
| Hash | `HSET`, `HGET`, `HINCRBY` | O(1) per field | Objects (user profile), per-entity counters; field-level TTL since 7.4 |
| List | `LPUSH`, `RPOP`, `BLMOVE`, `LRANGE` | O(1) ends, O(n) middle | Simple queues, recent-items lists (`LTRIM` to cap) |
| Set | `SADD`, `SISMEMBER`, `SINTER` | O(1) membership | Unique visitors (small), tags, friends in common |
| Sorted set | `ZADD`, `ZINCRBY`, `ZRANGE ... BYSCORE`, `ZRANK` | O(log n) | Leaderboards, priority queues, sliding-window rate limits, delayed jobs (score = run time) |
| Stream | `XADD`, `XREADGROUP`, `XACK`, `XAUTOCLAIM` | O(1) append | Lightweight event log with consumer groups and acks |
| Bitmap | `SETBIT`, `BITCOUNT` | O(1) | Daily active flags per user id |
| HyperLogLog | `PFADD`, `PFCOUNT` | O(1), 12 KB | Approximate unique counts (0.81% error) |
| Geo | `GEOADD`, `GEOSEARCH` | O(log n) | Nearby drivers or stores (sorted set with geohash scores) |
| Pub/Sub | `PUBLISH`, `SUBSCRIBE` | O(subscribers) | Fire-and-forget fan-out (no persistence, no replay) |

Sorted sets are implemented as a **skip list plus a hash table**: the hash gives O(1) score lookup by member, the skip list gives ordered range queries and rank in O(log n).

## Expiry and eviction

- **TTL**: expired keys are removed lazily (on access) and by an active sampling cycle, so memory is not freed exactly at expiry.
- **`maxmemory` + policy** decides what happens when memory is full:

| Policy | Behaviour | When |
|---|---|---|
| `noeviction` | Writes fail with OOM error | Redis as a primary store or queue: never silently lose data |
| `allkeys-lru` / `allkeys-lfu` | Evict approximately least recently / least frequently used of all keys | Pure cache (LFU resists one-off scans) |
| `volatile-lru` / `volatile-ttl` | Evict only keys that have a TTL | Mixed cache and persistent data (better: separate instances) |

LRU is approximated by sampling a few keys (`maxmemory-samples`), not a true global LRU list. Compare with the exact [LRU cache LLD](#lld-lru).

## Atomicity tools

| Tool | Guarantees | Caveat |
|---|---|---|
| Single command | Atomic | Prefer commands that do the whole job (`SET NX PX`, `INCR`, `ZADD GT`) |
| `MULTI`/`EXEC` | Queued commands run together, no interleaving | No rollback; cannot branch on a read inside the transaction |
| `WATCH` + `MULTI` | Optimistic check-and-set; `EXEC` fails if a watched key changed | Retry loop under contention |
| Lua script / Functions (`EVAL`, `FCALL`) | Whole script runs atomically, can branch on reads | Blocks the node while it runs; in a cluster all keys must be in one slot |

## Lua scripting

A script runs inside Redis as one atomic step, so a read, a decision and a write cannot interleave with another client. It also turns several round trips into one.

```lua
-- fixed-window limiter. KEYS[1] = counter, ARGV[1] = window seconds, ARGV[2] = limit
local n = redis.call('INCR', KEYS[1])
if n == 1 then redis.call('EXPIRE', KEYS[1], ARGV[1]) end
return n <= tonumber(ARGV[2]) and 1 or 0
```

Run it with `EVAL "<script>" 1 rl:42 60 100`: the `1` is the number of keys, then come the keys, then the arguments. `KEYS` and `ARGV` count from 1, and arguments arrive as strings. Lock release is in [Patterns](#redis-patterns); a token bucket is in the [rate limiter case study](#hld-rate-limiter).

| Topic | What to know |
|---|---|
| `EVALSHA` | Runs a cached script by SHA1, saving bandwidth. The cache is volatile (lost on restart, failover or `SCRIPT FLUSH`), so on `NOSCRIPT` load it again or fall back to `EVAL`. Inside a pipeline use plain `EVAL` |
| Errors | `redis.call` raises and stops the script; `redis.pcall` returns the error so the script can handle it |
| No rollback | Writes made before a runtime error stay. Validate first, write last |
| Blocking | Nothing else runs meanwhile, so keep scripts short and loops bounded. `SCRIPT KILL` works only if the script has not written yet |
| Keys | Pass every key through `KEYS`, never build names inside the script. In a cluster they must share a slot: use [hash tags](#redis-cluster) |
| Functions (Redis 7+) | `FUNCTION LOAD` and `FCALL`: named libraries that are persisted and replicated with the data, so there is no `NOSCRIPT` handling. In a cluster, load them on every master yourself |

From Spring, `StringRedisTemplate.execute(new DefaultRedisScript<>(lua, Long.class), keys, args...)` tries `EVALSHA` and falls back to `EVAL`. A template with JSON or JDK serializers would encode string arguments and break `tonumber`.

## Quick check

:::q[mid] Why is Redis single-threaded, and is that a scalability limit?
Command execution is single-threaded to avoid locking and keep every command atomic; the bottleneck is usually network and memory, not CPU. One node is bounded by one core for commands, so you scale out with Redis Cluster (more shards) or read replicas, and use I/O threads to offload socket work.
:::

:::q[mid] Which structure for a top-100 leaderboard updated 50k times per second?
A sorted set: `ZINCRBY board delta user` and `ZREVRANGE board 0 99 WITHSCORES`. Both O(log n). For very hot boards, shard by time window (daily keys) and aggregate, or batch increments in the app for a few hundred milliseconds.
:::

:::q[senior] Memory usage keeps growing although you set TTLs. What do you check?
Keys without TTL (`INFO keyspace` shows keys vs expires; scan a sample with `OBJECT` and `TTL`); big keys (`redis-cli --bigkeys`, `MEMORY USAGE`); fragmentation (`mem_fragmentation_ratio` above 1.5: enable `activedefrag`); client output buffers from slow pub/sub subscribers or replicas; the replication backlog; and copy-on-write memory during RDB/AOF rewrite forks.
:::

:::q[mid] A Lua script fails halfway through. What happens to the writes it already made?
They stay. Atomic here means isolated (no other command interleaves), not all-or-nothing. Check types, balances and arguments before the first write, and use `redis.pcall` where you want to handle an error and compensate inside the script.
:::
