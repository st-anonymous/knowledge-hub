# Rate limiting

Rate limiting protects a service from overload and abuse, and enforces fairness between tenants. Senior discussion covers algorithm choice, distributed enforcement with low latency, and what clients see when they are limited.

## Algorithms

| Algorithm | How | Burst behaviour | Memory | Notes |
|---|---|---|---|---|
| Token bucket | Bucket of capacity B refills at rate r; each request takes a token | Allows bursts up to B | 2 numbers per key | Most common (AWS, Stripe); easy to reason about |
| Leaky bucket | Requests queue and drain at a fixed rate | Smooths to constant rate | Queue per key | Good for shaping outbound traffic |
| Fixed window counter | Count per calendar window (per minute) | Up to 2x at window edges | 1 counter | Simplest; edge burst problem |
| Sliding window log | Store each request timestamp, count those in the last window | Exact | O(requests) per key | Accurate but memory heavy |
| Sliding window counter | Weighted mix of current and previous window counts | Approximate, smooth | 2 counters | Good accuracy for low cost (Cloudflare uses this) |

```text
Sliding window counter estimate at 15s into the current minute:
count = current_window_count + previous_window_count * (45/60)
```

## Token bucket, lazily refilled

No timer per key: compute tokens on each request.

```java
synchronized boolean tryAcquire() {
    long now = System.nanoTime();
    double refill = (now - lastRefillNanos) / 1e9 * ratePerSec;
    tokens = Math.min(capacity, tokens + refill);
    lastRefillNanos = now;
    if (tokens >= 1) { tokens -= 1; return true; }
    return false;
}
```

## Where to enforce

| Layer | Limits | Notes |
|---|---|---|
| Edge / CDN / WAF | Per IP, bot protection | Stops attacks before they reach you |
| API gateway | Per API key, per user, per route | Main place for business quotas |
| Service | Per downstream dependency, concurrency limits | Protects the service itself |
| Client-side | Self-throttling, backoff on 429 | Good citizens reduce load |

## Distributed rate limiting

With many gateway instances, each must see a shared count.

- **Central store (Redis):** atomic increment with expiry, or a Lua script implementing token bucket so check and update are one atomic step. Adds a network hop per request (sub-millisecond in-region).
- **Local limits with sync:** each instance enforces limit/N locally and periodically syncs counts; cheaper, approximate, uneven if traffic is unbalanced.
- **Sticky routing by key:** route a tenant to the same instance so local counting is exact; breaks on rebalancing.

Failure policy is a product decision: if Redis is down, **fail open** (allow, risk overload) or **fail closed** (deny, risk outage). Most public APIs fail open with a local fallback limiter.

```lua
-- Fixed window in Redis, atomic: KEYS[1]=key, ARGV[1]=limit, ARGV[2]=window seconds
local n = redis.call('INCR', KEYS[1])
if n == 1 then redis.call('EXPIRE', KEYS[1], ARGV[2]) end
if n > tonumber(ARGV[1]) then return 0 end
return 1
```

## The client contract

- Respond `429 Too Many Requests` with `Retry-After`.
- Expose quota headers, for example `RateLimit-Limit`, `RateLimit-Remaining`, `RateLimit-Reset` (IETF draft standard) or the common `X-RateLimit-*` variants.
- Document limits per plan; different limits per endpoint cost (a search costs more than a read).

## Adaptive limits and load shedding

Static limits don't know the server's health. **Concurrency limits** that adapt to observed latency (Netflix's concurrency-limits library, TCP-like AIMD) and **priority-based shedding** (drop low-priority traffic first, keep checkout) protect better under real overload.

## Quick check

:::q[mid] Why does a fixed window counter allow double the limit?
A client can send the full limit at the very end of one window and again at the start of the next, so 2x the limit passes in a short span around the boundary. Sliding window counters or token buckets avoid this.
:::

:::q[senior] Design rate limiting for an API gateway with 50 instances and 1M API keys.
Token bucket per key in Redis (sharded Redis Cluster by key), implemented as a Lua script so refill, check and decrement are atomic. Gateway instances call Redis per request (sub-millisecond) and keep a small local cache to absorb very hot keys, accepting slight over-admission. Limits and plans come from a config service cached locally. If Redis is unavailable, fail open with a conservative local limiter. Return 429 with Retry-After and quota headers. Monitor rejections per key to detect abuse and misconfigured clients.
:::

:::q[senior] Rate limiting vs load shedding: what is the difference?
Rate limiting enforces a per-client quota regardless of server health (fairness, abuse, business plans). Load shedding drops work based on the server's current capacity to stay alive under overload, ideally by priority. You need both: limits stop one client from hogging, shedding protects the system when total demand exceeds capacity.
:::
