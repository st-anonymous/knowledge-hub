# Distributed rate limiter

Design a service-wide rate limiter for a public API: per user, per API key and per IP limits, enforced across hundreds of gateway or service instances. The single-node algorithms are in the [rate limiter LLD](#lld-rate-limiter) and [Rate limiting fundamentals](#fund-rate-limiting); this page is about **doing it across machines** without adding latency or a single point of failure.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Limits per key (user, API key, IP, endpoint), e.g. 100 req/min, with bursts | Adds < 2 ms p99 to requests |
| Different tiers (free, pro, enterprise), configurable without deploys | Works across 200 gateway instances and several regions |
| Return 429 with `Retry-After` and `RateLimit-*` headers | Highly available: limiter failure must not take the API down |
| Global quotas (requests per day per account) | Approximate accuracy acceptable for per-second limits; quotas tighter |

## 2. Estimates

- 1M requests/s peak across the fleet, 10M active keys.
- Per key state: token bucket = tokens + timestamp ≈ 32 bytes plus key overhead (~100 bytes) → **~1 GB** in Redis. Small.
- 1M checks/s against Redis: about 10–20 shards with headroom (each shard 100k+ ops/s).

## 3. Where to enforce

```mermaid
flowchart LR
  C[Clients] --> E[Edge / CDN: coarse IP limits, DDoS]
  E --> G[API gateway: per key and tier limits]
  G --> S[Services: per endpoint and per tenant limits, concurrency limits]
  G <--> RL[(Redis cluster: counters)]
  CFG[Limit config service] --> G
```

Enforce as early as possible for cheap rejection (edge, gateway), and keep **concurrency limits** inside services to protect themselves regardless of the request rate.

## 4. Design options

| Option | How | Pros | Cons |
|---|---|---|---|
| **Centralised store** | Each request runs an atomic Lua token bucket in Redis keyed by limit key | Accurate global limits, simple | Network hop per request; Redis is on the critical path |
| **Local only** | Each instance enforces limit / N | No network, no shared state | Wrong when traffic is uneven across instances or N changes |
| **Local + async sync** | Instances count locally and periodically (every 100–500 ms) push deltas and pull global counts | Fast, low Redis load | Can overshoot by up to one sync interval's traffic |
| **Sticky routing** | Route each key to one limiter node (consistent hashing) | Accurate without shared store | Hot keys overload a node; rebalancing |

**Recommended:** a hybrid. Token bucket in Redis via one Lua script for per-key limits (accurate, ~1 ms), sharded by key with hash tags; a local in-memory pre-check that rejects obviously over-limit keys without calling Redis (cached "blocked until T"); and local-only limits as the fallback when Redis is unavailable.

```text
-- token bucket in Lua (KEYS[1] = bucket key; ARGV = capacity, refill_per_ms, now_ms, cost)
local b = redis.call('HMGET', KEYS[1], 'tokens', 'ts')
local tokens = tonumber(b[1]) or tonumber(ARGV[1])
local ts = tonumber(b[2]) or tonumber(ARGV[3])
tokens = math.min(tonumber(ARGV[1]), tokens + (tonumber(ARGV[3]) - ts) * tonumber(ARGV[2]))
local allowed = tokens >= tonumber(ARGV[4])
if allowed then tokens = tokens - tonumber(ARGV[4]) end
redis.call('HSET', KEYS[1], 'tokens', tokens, 'ts', ARGV[3])
redis.call('PEXPIRE', KEYS[1], 120000)
return {allowed and 1 or 0, tokens}
```

Use the **Redis server time** (`TIME`) or a tolerant clock; gateway clocks can skew.

## 5. Deep dives

### Algorithm choice

Token bucket for API limits (allows bursts up to capacity, smooth average). Sliding window counter when the contract says "N per rolling minute". Fixed windows for daily quotas (aligned with billing). Concurrency limits (in-flight requests) for expensive endpoints.

### Multi-region

Options: (1) independent limits per region (limit / regions, simplest, slightly wrong for users who move); (2) local enforcement plus asynchronous cross-region aggregation of counts (CRDT-style counters) with a tolerance; (3) route each account to a home region for limiting. Most APIs choose (1) or (2): exact global per-second limits across regions are rarely worth the latency.

### Failure handling

| Failure | Policy |
|---|---|
| Redis slow or down | Short timeout (a few ms), circuit breaker, then **fail open** to local limits for normal traffic; **fail closed** for abuse-sensitive endpoints (login, OTP) |
| Hot key (one huge customer) | Local pre-aggregation: take tokens in batches (lease 100 tokens at a time per instance) |
| Config errors | Validate and canary limit changes; keep last good config cached |

### Client contract

`429 Too Many Requests` with `Retry-After`, and `RateLimit-Limit`, `RateLimit-Remaining`, `RateLimit-Reset` headers so well-behaved clients back off. Document limits per tier. Charge quota on accepted requests only.

### Adaptive limits and load shedding

Static limits protect fairness; **load shedding** protects the service: drop low-priority traffic when latency or queue depth crosses a threshold, using adaptive concurrency limits (TCP-Vegas-like, Netflix's concurrency-limits library). Mention both.

## 6. Wrap-up

The limiter is a performance-critical, availability-critical path: keep it in-process where possible, make the shared state small and sharded, set explicit fail-open or fail-closed policies, and measure the false-reject rate.

## Follow-up questions

:::q[mid] Why use a Lua script instead of GET then SET?
Two instances can read the same token count concurrently and both allow the request (lost update). The Lua script runs atomically on the Redis node, so the read, refill, decrement and write happen as one step. It also saves round trips.
:::

:::q[senior] Your limiter allows 1,000 req/min per key, but a customer complains they were throttled at 700. Possible causes?
Clock skew between gateways computing refills; uneven distribution with local-only limits (limit / N per instance while their traffic hits a few instances); multiple limits stacking (per IP behind a corporate NAT hitting the IP limit); retries counted as requests; multi-region split dividing the limit; or the limiter failing closed during a Redis blip. Check the limit decision logs, which should record which rule rejected.
:::

:::q[senior] How would you implement "10,000 requests per day per account, billed", exactly?
Not per-request Redis decrements alone: use Redis for fast enforcement but record accepted requests durably (Kafka → aggregator → database) and reconcile; allow a small overshoot at the boundary and settle in billing. Use a fixed daily window aligned to the billing timezone. For exactness at the boundary, reserve tokens in batches from a durable counter (atomic `UPDATE ... SET remaining = remaining - 100 WHERE remaining >= 100`).
:::
