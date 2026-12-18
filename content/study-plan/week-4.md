# Week 4: 11 to 17 Jan

**Goal for the week:** the component track starts. Be able to defend PostgreSQL and Redis choices in any design, including their failure modes, finish the common LLD prompts, and add graph traversal to your DSA toolkit.

Budget: about 16 hours. Components are the heaviest track from now until late February.

## Components (about 7 hours)

1. **Kafka refresh (1 hour):** read the [revision sheet](#kafka-revision) and answer its ten questions out loud. Open the full page only for the ones you fumble.
2. **PostgreSQL (3.5 hours):** [internals](#pg-internals), [indexes and queries](#pg-indexes), [transactions and locking](#pg-transactions), [scaling and HA](#pg-scaling), then the [question bank](#pg-questions).
3. **Redis (2.5 hours):** [core model](#redis-core), [persistence and cluster](#redis-cluster), [patterns](#redis-patterns), then the [question bank](#redis-questions).

:::tip Make it stick
For each component, write a five-line "when I pick it, when I don't, how it fails, how it scales, the one metric I watch" card from memory. These cards are your revision material in week 11.
:::

## LLD case studies (about 5 hours)

Same drill as week 3: requirements only, 60 minutes of your own design and code, then compare.

| Order | Case study | What it trains |
|---|---|---|
| 1 | [Vending machine](#lld-vending) | State pattern, bounded change-making |
| 2 | [Expense sharing](#lld-splitwise) | Exact money, strategy per split type, net balances |
| 3 | [Movie ticket booking](#lld-movie-booking) | Holds with TTL, lock granularity, payment outside the lock |

**Machine coding drill (Saturday, 90 minutes):** movie booking from scratch, including a concurrency test that proves no double booking.

## DSA in C++ (about 3.5 hours)

1. [Graphs: BFS, DFS, topological sort](#dsa-graphs-page): solve 8 from the list, including 994, 210, 127 and 1293.
2. Re-solve 2 heap and 2 tree problems from week 3 cold.

## Self-check

- Why can one idle transaction bloat a Postgres database, and how do you find it?
- Index for "latest 20 pending orders of a tenant"? Write it.
- How do you prevent a lost update on a stock counter without SERIALIZABLE?
- Is a Redis lock safe for preventing double payment? What is a fencing token?
- Why is the payment call made outside the show lock in movie booking, and what race does that create?
- Why does greedy change-making fail in the vending machine, and what replaces it?
- When do you mark a node visited in BFS, and why?

## Coming next week

Kubernetes and the API gateway, the last three LLD case studies (logger, notification service, snake and ladder), and DSA moves to shortest paths and union-find.
