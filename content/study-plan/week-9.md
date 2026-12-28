# Week 9: 15 to 21 Feb

**Goal for the week:** finish the Spring track (security, microservices, testing), do three HLDs that stress media pipelines, geospatial matching and money correctness, and close the DSA pattern list with greedy and intervals.

Budget: about 16 hours. After this week, every core track except AI is complete; weeks 10 to 12 add AI and shift to revision and mocks.

## Spring (about 5 hours)

1. [Spring Security](#spring-security-page): filter chain, resource server with JWT, object-level authorisation, CSRF vs CORS.
2. [Microservice patterns](#spring-micro-page): boundaries, sagas and outbox, resilience patterns. Prepare a two-minute answer to "monolith or microservices?" for your current company.
3. [Testing Spring services](#spring-testing-page): Testcontainers, testing concurrency, retries and N+1.

## HLD (about 6 hours)

Timed 45-minute mocks before reading:

| Case study | What it trains |
|---|---|
| [Video streaming](#hld-video) | Upload and transcoding pipeline, adaptive bitrate, CDN economics |
| [Ride hailing](#hld-ride-hailing) | Geo indexing, atomic driver claims, trip state machine, surge |
| [Payment system](#hld-payments) | Idempotency at every hop, UNKNOWN state, double-entry ledger, reconciliation |

:::warn Payments is the one to over-prepare
Payments-style questions (wallets, ledgers, refunds, idempotency) show up in many MNC interviews, including for teams outside payments. Make sure you can draw the state machine and the ledger table from memory.
:::

## DSA in C++ (about 5 hours)

1. [Greedy and intervals](#dsa-greedy-page): solve 8 from the list, including 435, 253, 1235 and 630.
2. Mixed review: 4 random problems from earlier pattern pages, timed at 25 minutes each.
3. Optional, about 1.5 hours: [Range queries](#dsa-range-page). Write a Fenwick tree from memory, then solve 307 and 315.

## Self-check

- Walk through what happens between an HTTP request with a bearer token and your controller.
- Why do microservices need sagas, and what does a compensating action look like for payment?
- What does a timeout from the PSP mean, and what must you never do next?
- How do you guarantee a driver is never assigned two trips?
- Why is HLS split into short segments?
- Prove why sorting by end time is right for interval scheduling.

## Coming next week

The AI track starts (LLM basics, prompting, RAG, vector databases in Python), plus the distributed cache and autocomplete HLDs, and the last DSA topics: bits, math and linked lists.
