# Back-of-envelope estimation

Estimation exists to make decisions: one database or many, cache or not, how many servers. Round hard, state assumptions, and always end each number with what it implies.

## Numbers to know

### Time and rate conversions

| Fact | Value |
|---|---|
| Seconds in a day | 86,400, round to **100,000** (1e5) |
| 1M requests per day | about **12 per second** |
| 100M requests per day | about **1,200 per second** |
| 1B requests per day | about **12,000 per second** |
| Peak vs average | Assume **2x to 5x** average for peak |

### Sizes

| Item | Rough size |
|---|---|
| UUID / ID | 16 bytes (as text, 36) |
| Short text row (user, URL mapping) | 0.5 to 1 KB with overhead |
| Tweet-length post with metadata | about 1 KB |
| Image, compressed | 200 KB to 2 MB |
| 1 minute of 1080p video | about 50 to 100 MB |

### Powers of two

| | Bytes |
|---|---|
| KB | 10^3 |
| MB | 10^6 |
| GB | 10^9 |
| TB | 10^12 |
| PB | 10^15 |

### Latency (orders of magnitude)

| Operation | Approximate time |
|---|---|
| Main memory reference | 100 ns |
| Read 1 MB sequentially from memory | about 10 µs |
| SSD random read | 100 µs |
| Round trip within a data centre | 0.5 ms |
| Read 1 MB sequentially from SSD | about 1 ms |
| Round trip between continents | 100 to 150 ms |

These are the classic "latency numbers every programmer should know", updated loosely for modern hardware; treat them as orders of magnitude.

### Rough capacity of common parts

Real numbers depend heavily on hardware, payload and query shape. Use these as starting points and say so.

| Component | Rough capacity per node |
|---|---|
| Stateless app server (simple API) | 1,000 to 10,000 requests per second |
| PostgreSQL primary, simple indexed writes | a few thousand to 10,000+ writes per second |
| Redis | 100,000+ simple operations per second |
| Kafka broker | tens to hundreds of MB/s |

## A worked example: URL shortener

**Assumptions:** 100M new URLs per month, read to write ratio 100:1, keep URLs for 5 years, 500 bytes per record.

1. **Writes:** 100M / month ≈ 3.3M / day ≈ **40 per second** average, about 200 at peak. *One database primary handles this easily.*
2. **Reads:** 100 × 40 = **4,000 per second** average, about 20,000 at peak. *Cache the hot mappings; a few app servers.*
3. **Storage:** 100M × 12 × 5 = 6B records × 500 B = **3 TB** over 5 years. *Fits one large instance, but shard or use a KV store for headroom.*
4. **Cache:** most reads hit recent URLs. Cache 20% of the last 30 days: 20% × 100M = 20M × 500 B = **10 GB**. *Fits in one Redis node; replicate for availability.*
5. **Key length:** 6B URLs; base62 with 7 characters gives 62^7 ≈ **3.5 trillion**. *7 characters is plenty.*

:::tip Say the implication every time
"Forty writes per second is trivial; the read path is where the design effort goes."
:::

## Quick check

:::q[basic] How many requests per second is 500 million requests a day?
500M / 100,000 ≈ 5,000 per second on average; plan for 10,000 to 25,000 at peak.
:::

:::q[mid] You estimate 50 TB of data per year. What does that change in your design?
It rules out a single relational node long term: plan for sharding or a distributed store, put old data on cheaper tiers (object storage, tiered Kafka, archival), and think about retention and compaction. It also affects backups and replication bandwidth.
:::
