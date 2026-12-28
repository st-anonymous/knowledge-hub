# Week 2: 28 Dec to 3 Jan

**Goal for the week:** know how design rounds are scored, have senior-level answers for every core distributed-systems concept, learn the LLD principles you will apply from next week, and add two more DSA patterns.

Budget: about 16 hours.

## System design: playbook (about 2 hours)

Read these first; they frame everything else.

1. [Design rounds at SDE2 and SDE3](#playbook-rounds)
2. [HLD framework](#playbook-hld)
3. [LLD and machine coding framework](#playbook-lld)
4. [Back-of-envelope estimation](#playbook-estimation): do the URL shortener estimate yourself before reading the worked one
5. [Signals, mistakes and phrasing](#playbook-signals)

## System design: fundamentals (about 6 hours)

Skim what you know; spend the time on the trade-off tables and the senior questions. For each page, answer the quick-check questions out loud before opening the answers.

| Priority | Page | Focus on |
|---|---|---|
| High | [Consistency and consensus](#fund-consistency) | PACELC, isolation anomalies (write skew), fencing tokens |
| High | [Replication and sharding](#fund-replication-sharding) | Failover data loss, shard key choice, hot keys, resharding |
| High | [Caching and CDNs](#fund-caching) | Cache-aside race, stampede and avalanche fixes |
| High | [Messaging and async patterns](#fund-messaging) | Idempotency, retries with jitter, circuit breakers, backpressure |
| High | [Distributed transactions](#fund-distributed-txn) | Sagas vs 2PC, outbox, idempotency keys |
| Medium | [Choosing a database](#fund-storage-choices) | B-tree vs LSM, keyset pagination |
| Medium | [Rate limiting](#fund-rate-limiting) | Distributed token bucket, fail open vs closed |
| Medium | [ID generation](#fund-id-generation) | Snowflake, UUIDv7, clock skew |
| Medium | [Load balancing](#fund-load-balancing) | L4 vs L7, gRPC balancing, health checks |
| Medium | [Scalability and availability](#fund-scalability) | Tail latency, availability math, SLOs |
| Lower | [Observability](#fund-observability) | Burn-rate alerts, cardinality |
| Lower | [Security basics](#fund-security-basics) | Where AuthZ lives, JWT revocation |

## LLD principles (about 2 hours)

1. [Design patterns for interviews](#lld-patterns): learn the "smell it fixes" column, not definitions.
2. [Concurrency for LLD](#lld-concurrency): the five-step method and the tool table. It applies last week's memory model and executors, and comes up in every case study.

## Java depth (optional, about 2 hours)

These build on week 1 and pair well with the LLD concurrency page. Skip them if the week is full; [the reading order](#java-references-page) shows where they fit later.

1. [Locks and synchronizers](#java-locks-page): conditions, `tryLock`, and how AQS queues threads.
2. [Atomics, CAS and lock-free code](#java-atomics-page): the retry loop, ABA, and `LongAdder`.
3. [The collections framework](#java-collections-page): the choosing table and comparator traps.

## DSA in C++ (about 6 hours)

1. [Binary search and search on the answer](#dsa-bsearch): solve 8 from the list, including 410, 4 and 2141.
2. [Monotonic stack](#dsa-mono-stack): solve 8 from the list, including 84, 85 and 907.
3. Re-solve any week 1 problem you needed a hint for.
4. Optional, about 1.5 hours: [Array techniques](#dsa-array-page) and [stacks, queues and design](#dsa-stacks-page). Solve 41, 31, 224 and 460.

## Self-check

Without notes, five minutes each, out loud:

- How would you keep a cache consistent with Postgres?
- What happens to writes when a Postgres primary fails with async replication?
- How does a checkout saga compensate a failed payment?
- Which concurrency tool would you pick to stop two threads claiming the same parking spot, and why?
- Prove that binary search on the answer works for Split Array Largest Sum.
- Explain how the histogram stack finds both boundaries of each bar in one pass.

## Coming next week

LLD case studies start (parking lot, LRU cache, rate limiter, elevator), Java moves to the JVM and garbage collection, and DSA moves to heaps and trees.
