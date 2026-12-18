# Scalability and availability

A system **scales** if adding resources increases capacity roughly in proportion. It is **available** if it keeps answering correctly when parts fail. Most design decisions trade one of these against cost, latency or consistency.

## Latency, throughput and load

| Term | Meaning | Measure |
|---|---|---|
| Latency | Time for one request | p50, p95, p99, p99.9 (averages hide the tail) |
| Throughput | Work per unit time | Requests per second, MB/s |
| Utilisation | How busy a resource is | CPU %, connections in use |

Latency climbs sharply as utilisation approaches 100%: queues build up. A rule of thumb is to plan for 60 to 70% peak utilisation so bursts don't push the tail latency over the cliff.

**Tail latency compounds with fan-out.** If a page calls 100 services in parallel and each has a 1% chance of being slow, about 63% of pages hit at least one slow call (1 − 0.99^100). That is why p99 matters more than average in microservice systems.

## Vertical vs horizontal scaling

| | Vertical (scale up) | Horizontal (scale out) |
|---|---|---|
| How | Bigger machine | More machines |
| Pros | No code change, no distribution problems | Near-unlimited, fault tolerant, cheaper commodity nodes |
| Cons | Hard ceiling, single point of failure, expensive at the top | Needs stateless services or partitioned data, network failures |
| Typical use | Databases first, early-stage systems | Stateless app tiers, caches, partitioned stores |

The usual path: make application servers **stateless** (sessions in Redis or tokens), scale them horizontally behind a load balancer, and scale data by read replicas, then caching, then partitioning.

## Availability in numbers

| Availability | Downtime per year | Downtime per month |
|---|---|---|
| 99% ("two nines") | 3.65 days | 7.3 hours |
| 99.9% | 8.8 hours | 43.8 minutes |
| 99.95% | 4.4 hours | 21.9 minutes |
| 99.99% | 52.6 minutes | 4.4 minutes |
| 99.999% | 5.3 minutes | 26 seconds |

- **In series**, availabilities multiply: a request that needs three services at 99.9% each is 99.7% available.
- **In parallel** (redundant copies), failure probabilities multiply: two independent 99% replicas give 1 − 0.01² = 99.99%.

So add redundancy to every component on the critical path, and remove unnecessary synchronous dependencies.

## SLI, SLO, SLA

| Term | Meaning | Example |
|---|---|---|
| SLI (indicator) | A measured value | Share of requests under 300 ms |
| SLO (objective) | The internal target for an SLI | 99.9% of requests under 300 ms over 30 days |
| SLA (agreement) | A contract with consequences | Credits if monthly availability drops below 99.9% |
| Error budget | 1 − SLO | 0.1% of requests may fail; spend it on releases and experiments |

## Techniques for availability

- **Redundancy:** N+1 or N+2 instances, multiple availability zones, replicas for every datastore.
- **Failover:** health checks plus automatic promotion of a standby (active-passive) or traffic spread across all (active-active).
- **Isolation:** bulkheads (separate pools per dependency), cell-based architecture so one failure hits a fraction of users.
- **Graceful degradation:** serve stale cache, hide non-critical features, queue writes for later.
- **Timeouts, retries with backoff and jitter, circuit breakers:** stop slow dependencies from exhausting threads. See [messaging and async patterns](#fund-messaging).
- **Load shedding and rate limiting:** reject early when overloaded instead of failing everything.

## Quick check

:::q[basic] Why are averages a poor latency metric?
A few very slow requests barely move the average but are exactly what users notice and what fan-out amplifies. Percentiles (p95, p99) show the tail. Report latency as percentiles over a time window.
:::

:::q[mid] Three services each with 99.9% availability are called in sequence. What is the end-to-end availability, and how do you improve it?
0.999³ ≈ 99.7%, about 26 hours of downtime a year. Improve by making calls asynchronous where possible, caching or degrading when a dependency fails, adding redundancy to each service, and removing dependencies from the critical path.
:::

:::q[mid] What has to change before an application tier can scale horizontally?
It must be stateless: no in-memory sessions, local files or caches that requests depend on. Move session state to a shared store (Redis) or signed tokens, uploads to object storage, and make background jobs safe to run on any node (with locking or a queue).
:::
