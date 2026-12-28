# Week 3: 4 to 10 Jan

**Goal for the week:** be able to take any common LLD prompt from requirements to running, thread-safe Java in 60 to 90 minutes, explain JVM memory and GC from an incident point of view, and get fluent with heaps and tree recursion.

Budget: about 15 hours. The LLD track is heavier this week because machine coding and LLD rounds weigh most at SDE2, and with Java done you can spend the time on design rather than syntax.

## LLD case studies (about 7 hours)

Re-read the [LLD and machine coding framework](#playbook-lld) first. For each case study: read only the requirements, then **design and code it yourself in a timed 60-minute session** before reading the solution. Compare structure, not line by line.

| Order | Case study | What it trains |
|---|---|---|
| 1 | [Parking lot](#parking-requirements) (refresher) | Entities, strategies, atomic spot claims |
| 2 | [LRU cache](#lld-lru) | Data structure design, why ReadWriteLock fails, LFU follow-up |
| 3 | [Rate limiter](#lld-rate-limiter) | Strategy plus factory, injectable clock, contention testing |
| 4 | [Elevator system](#lld-elevator) | State modelling, scheduling trade-offs, actor-style concurrency |

**Machine coding drill (Saturday, 90 minutes):** build the rate limiter from scratch in your IDE with a driver and tests, without looking. Then diff against the page.

## Java: JVM and GC (about 3 hours)

1. [JVM memory, class loading and JIT](#java-jvm-page): memory areas, container sizing, warm-up, the diagnostic tool table.
2. [Garbage collection](#java-gc-page): G1 vs ZGC, reading symptoms, tuning order.
3. Practise one incident story out loud: "pod OOMKilled with a healthy heap".
4. Optional, about 1 hour: [Profiling, benchmarking and incidents](#java-profiling-page), then a first pass through the [Java question bank](#java-questions-page).

## DSA in C++ (about 5 hours)

1. [Heaps and top-k](#dsa-heaps-topk): solve 8 from the list, including 295, 23 and 502.
2. [Trees and BST](#dsa-trees-bst): solve 8 from the list, including 124, 297 and 437.
3. Re-solve two binary-search-on-answer problems from week 2 without notes.
4. Optional, about 1 hour: [Sorting algorithms](#dsa-sorting-page). Write merge sort and quicksort from memory, then solve 315.

## Self-check

- Why does a ReadWriteLock not help an LRU cache, and what does Caffeine do instead?
- How would you test that a rate limiter never over-admits under concurrency?
- Why might a Java pod be OOMKilled with the heap at 60%?
- When would you pick ZGC over G1?
- State the recursion contract for max path sum in one sentence.

## Coming next week

Components start in depth: a Kafka refresher, then PostgreSQL and Redis. LLD continues with vending machine, expense sharing and movie booking, and DSA starts graphs.
