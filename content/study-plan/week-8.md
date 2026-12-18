# Week 8: 8 to 14 Feb

**Goal for the week:** the Spring data path (web layer, transactions, JPA) at production depth, three high-frequency HLD case studies, and the harder DP state shapes.

Budget: about 16 hours.

## Spring (about 5 hours)

1. [Spring MVC and REST](#spring-mvc-page): request flow, threading, API design decisions you can defend, HTTP clients with timeouts.
2. [Transactions](#spring-tx-page): propagation, rollback-only trap, outbox. Re-run the mini container from week 7 with these in mind.
3. [Spring Data JPA and Hibernate](#spring-jpa-page): persistence context, N+1 fixes, batching, optimistic locking.

:::tip Tie it to your own work
For each page, find one bug or incident from your own projects that it explains (a slow list endpoint, a duplicate order, a transaction that didn't roll back). Interviewers love real stories told with the right vocabulary.
:::

## HLD (about 6 hours)

Timed 45-minute mocks before reading each page:

| Case study | What it trains |
|---|---|
| [Chat system](#hld-chat) | Persistent connections, per-conversation ordering, offline sync, presence |
| [News feed](#hld-news-feed) | Fan-out on write vs read, the celebrity problem, ranking, stable pagination |
| [Notification system](#hld-notification) | Priority isolation, idempotency, provider failover, campaigns |

## DSA in C++ (about 5 hours)

[DP part 2: advanced state design](#dsa-dp-advanced): solve 8 from the list, at least one per state shape, including 312, 309, 968 and 847. Re-solve two DP part 1 problems from memory.

## Self-check

- Filter vs interceptor vs `@ControllerAdvice`: what goes where?
- Explain `UnexpectedRollbackException` and how to avoid it.
- Why does `@Async` inside a transactional method not see uncommitted data?
- Three fixes for N+1 and when each fails (paging with fetch joins).
- How does a chat client detect and fill a gap in messages?
- Where is the celebrity threshold in your feed design, and what happens at read time?
- How do OTPs stay fast during a 50M-message campaign?
- Why is "which balloon bursts last" the right interval DP state?

## Coming next week

Spring Security, microservices and testing; video streaming, ride hailing and payments; greedy and interval problems.
