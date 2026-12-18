# Week 7: 1 to 7 Feb

**Goal for the week:** close out the component track with stream and batch processing plus quick comparisons, start Spring (container, proxies, Boot), run your first two full HLD case studies end to end, and start dynamic programming.

Budget: about 16 hours. HLD case studies begin; from now on do one full timed HLD per week out loud.

## Components (about 4 hours)

1. [Flink](#flink-page): event time, watermarks, checkpoints, exactly-once.
2. [Spark](#spark-page): stages and shuffles, joins, why jobs are slow.
3. [Datastores compared](#cmp-datastores) and [Messaging, mesh and lake](#cmp-messaging): one level of depth on ClickHouse, MongoDB, RabbitMQ, service mesh and Iceberg.

## Spring (about 3 hours)

1. [Spring Core: container, DI and proxies](#spring-di-page): run the mini container yourself and break it (add a self-invocation, a checked exception) to see why `@Transactional` misbehaves.
2. [Spring Boot internals](#spring-boot-page): auto-configuration conditions, configuration precedence, startup and shutdown.

## HLD (about 4 hours)

Do each as a 45-minute mock using the [HLD framework](#playbook-hld) **before** reading the page, then compare.

| Case study | What it trains |
|---|---|
| [URL shortener](#hld-url-shortener) | Key generation, read-heavy caching, async analytics |
| [Distributed rate limiter](#hld-rate-limiter) | Shared state on the hot path, fail-open vs fail-closed, multi-region |

## DSA in C++ (about 5 hours)

[Dynamic programming, part 1](#dsa-dp-core): solve 10 from the list, at least one per family, including 518 vs 377, 416, 354 and 72.

## Self-check

- What is a watermark and what happens to an event that arrives after it?
- How does Flink recover a job without double-counting state?
- Why is one Spark task taking 3 of the job's 4 hours, and how do you fix it?
- Why does a checked exception not roll back a `@Transactional` method, and what else silently disables it?
- How does Boot decide to create a `DataSource` bean, and how do you replace it?
- How do you generate collision-free, unguessable short codes without a central bottleneck?
- Coin change ways: why does the loop order change the answer?

## Coming next week

Spring MVC, transactions and JPA; the chat, news feed and notification HLDs; DP part 2.
