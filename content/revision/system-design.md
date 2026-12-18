# Revision: system design

One page to read the evening before an HLD or LLD round. Each line links to the full page.

## The 45-minute HLD script

| Minutes | Do | Say out loud |
|---|---|---|
| 0 to 5 | Functional and non-functional requirements, out of scope | "Which of these matter most: latency, consistency, cost?" |
| 5 to 10 | Estimates: QPS, storage, bandwidth, read/write ratio | "That is about 10k reads per second, so one database is fine for writes but reads need a cache" |
| 10 to 15 | API and data model | Entities, keys, access patterns |
| 15 to 30 | High-level diagram, then the request path end to end | Name every box's job and its failure mode |
| 30 to 40 | Two deep dives the interviewer picks, or the riskiest part | Trade-offs, numbers, alternatives rejected |
| 40 to 45 | Bottlenecks, failure, monitoring, what you would do next | "If this grows 10×, the first thing to break is…" |

Full version: [HLD playbook](#playbook-hld). LLD version: [LLD playbook](#playbook-lld).

## Numbers to know

| Thing | Rough value |
|---|---|
| Main memory reference | 100 ns |
| SSD random read | 100 µs |
| Same-datacentre round trip | 0.5 ms |
| Cross-region round trip | 50 to 150 ms |
| One Postgres node | 5k to 20k simple writes/s, more reads; tens of TB with care |
| One Redis node | 100k+ ops/s |
| One Kafka partition | 10 MB/s or so write; a cluster: GB/s |
| Seconds in a day | 86,400 ≈ 10^5 |
| 1M requests per day | ≈ 12 per second |

More in [estimation](#playbook-estimation).

## Fundamentals in one line each

- [Scalability](#fund-scalability): stateless services behind a load balancer; scale state by replication (reads) and sharding (writes).
- [Consistency](#fund-consistency): CAP is about partitions; PACELC adds latency vs consistency in normal operation. Pick per operation, not per system.
- [Replication and sharding](#fund-replication-sharding): leader-follower for simplicity, quorum (R + W > N) for availability; shard by a key that spreads load and keeps queries local.
- [Caching](#fund-caching): cache-aside by default; TTL plus invalidation on write; protect against stampede (request coalescing, jittered TTL) and hot keys.
- [Load balancing](#fund-load-balancing): L4 vs L7; least-connections or power of two choices; health checks and connection draining.
- [Messaging](#fund-messaging): queues for work distribution, logs ([Kafka](#kafka-revision)) for event streams and replay; at-least-once plus idempotent consumers.
- [Distributed transactions](#fund-distributed-txn): avoid 2PC across services; use sagas with compensation and the outbox pattern.
- [Rate limiting](#fund-rate-limiting): token bucket for bursts, sliding window for accuracy; enforce at the gateway with a shared store.
- [ID generation](#fund-id-generation): Snowflake-style (time, machine, sequence) for sortable IDs; UUIDv7 when coordination is not possible.
- [Storage choices](#fund-storage-choices): relational by default; wide-column for huge write-heavy key access; search engine for text; object storage for blobs.
- [Observability](#fund-observability): RED for services, USE for resources, traces across hops, SLOs with error budgets.
- [Security](#fund-security-basics): authn at the edge, authz at the resource, least privilege, encrypt in transit and at rest, audit.

## Case studies: the one idea each

| Design | The idea that carries it |
|---|---|
| [URL shortener](#hld-url-shortener) | Pre-generated or counter-based keys, base62, cache the hot redirects |
| [Rate limiter](#hld-rate-limiter) | Token bucket in Redis with an atomic script, fail open or closed by policy |
| [Chat](#hld-chat) | Persistent connections via a gateway, per-conversation ordering, store then fan out |
| [News feed](#hld-news-feed) | Hybrid fan-out: push for normal users, pull for celebrities |
| [Notifications](#hld-notification) | Priority queues per channel, dedup keys, user preferences, retries with backoff |
| [Video streaming](#hld-video) | Chunked upload, parallel transcoding, HLS segments, CDN does the heavy lifting |
| [Ride hailing](#hld-ride-hailing) | Geo index (H3 or geohash) of driver locations, atomic claim of a driver |
| [Payments](#hld-payments) | Idempotency keys at every hop, state machine with UNKNOWN, double-entry ledger, reconciliation |
| [Distributed cache](#hld-distributed-cache) | Consistent hashing with virtual nodes, replication, eviction, hot-key handling |
| [Autocomplete](#hld-autocomplete) | Offline-built trie with top-k at each node, served from memory and edge caches |
| [Web crawler](#hld-web-crawler) | Frontier with per-host queues for politeness, Bloom filter for seen URLs |
| [Ticket booking](#hld-ticket-booking) | Waiting room plus conditional update on the seat row; holds expire by timestamp |
| [GenAI assistant](#ai-system-design-page) | Hybrid retrieval, scoped tools, evals as release gates |

## LLD reminders

- Start with entities and responsibilities, then interfaces, then patterns. Name the pattern only when it solves a problem you have.
- Concurrency is where LLD rounds are won: say which state is shared and how it is protected ([concurrency for LLD](#lld-concurrency)).
- Patterns used across the case studies: Strategy (pricing, splitting, eviction), State (vending machine, elevator, booking), Observer (notifications), Factory (vehicles, notifiers), Chain of responsibility (logger handlers).
