# Week 6: 25 to 31 Jan

**Goal for the week:** add the two remaining "big data store" components (Elasticsearch and Cassandra), consolidate the first five weeks, and finish backtracking and tries. This is a lighter week by design: use the spare hours to catch up.

Budget: about 13 hours, plus catch-up.

## Components (about 6 hours)

1. **Elasticsearch (3 hours):** [how search works inside](#es-internals), then [Elasticsearch in system design](#es-design). Focus on refresh, shards, CDC sync and when not to use it.
2. **Cassandra (3 hours):** [architecture and query-first modelling](#cassandra-modeling), then [consistency, repair and operations](#cassandra-ops). Model the chat and IoT examples yourself before reading the answer.

:::tip Build a comparison card
After this week you have read Postgres, Redis, Kafka, Elasticsearch and Cassandra. Write one table from memory: data model, consistency, scaling unit, failure mode, one-line "pick it when". You will use it in every HLD round.
:::

## Consolidation (about 3 hours)

- Re-answer the [Kafka](#kafka-questions), [PostgreSQL](#pg-questions) and [Redis](#redis-questions) question banks, only the senior ones, out loud. Mark the ones you fumbled and reread their pages.
- Redo one LLD from weeks 3 to 5 that felt weakest, timed.

## DSA in C++ (about 4 hours)

1. [Backtracking](#dsa-backtracking-page): solve 6 from the list, including 47, 40, 51 and 698.
2. [Tries](#dsa-tries-page): solve 5 from the list, including 212, 421 and 1268.
3. Optional, about 1.5 hours: [String algorithms](#dsa-strings-page). Write KMP from memory, then solve 214 and 1044.

## Self-check

- Why is a newly indexed document not searchable for a second? What would you do if a user must see it right away?
- How do you change a field's mapping on a live 2 TB index?
- Model "latest messages in a conversation" in Cassandra. What keeps partitions bounded?
- Why are tombstones dangerous, and how does `gc_grace_seconds` relate to repair?
- What is the duplicate-skipping rule for subsets with duplicates, and why is it different for permutations?

## Coming next week

Streaming and batch processing (Flink, Spark) and the comparison pages, Spring Core and Boot internals, the first HLD case studies (URL shortener, distributed rate limiter), and dynamic programming begins.
