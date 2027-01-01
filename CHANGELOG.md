# Changelog

## 2026-12-16
- Initial hub: 12-week plan, system design, components, DSA, Java, Spring and AI tracks, revision sheets, mocks and question drill. All pages marked reviewed.

## 2026-12-18
- Study plan: Java moves to weeks 1 to 3 (collections and concurrency, language core and modern Java in week 1; JVM and GC in week 3) so it comes before the LLD case studies, which are written in Java. Playbook and fundamentals move to week 2 with the LLD principles. LLD case studies run weeks 3 to 5. DSA order unchanged.
- Progress sync: a Sync page in the header keeps reviewed marks and drill history in a private GitHub Gist, so they follow you across devices. Merges per item by last change; no backend needed.

## 2026-12-25
- Renamed the site to "Knowledge Hub" (browser tab, header and home page) and added a logo, also used as the tab icon and phone home screen icon.

## 2026-12-28
- Java: 13 new pages. Core: objects and dispatch, strings/numbers/dates, generics in depth, lambdas and streams, exceptions and I/O, reflection and proxies. Internals: collections framework, profiling and incident diagnosis. Concurrency: locks and synchronizers, atomics and lock-free code, virtual threads with scoped values and structured concurrency. Practice: question bank and official references with a reading order.
- Java: all seven existing pages reviewed. They target Java 25, the current LTS, and link to the new pages.
- Java and Spring revision sheet covers the new pages. Study plan weeks 2 and 3 list some of them as optional reading.
- New tested code: `LanguageDemo`, `CollectionsStreamsDemo`, `ConcurrencyToolsDemo`, `StructuredDemo` (uses preview features) and `StringJoinBenchmark` (JMH).

## 2027-01-01
Monthly refresh. Checked against official docs and release notes; only pages marked 2027-01-01 were reviewed in full.
- Kafka: share groups are production ready since 4.2, and have dead letter queues since 4.4; Streams rebalance protocol.
- PostgreSQL: version 19 (`REPACK`, `ON CONFLICT DO SELECT`, `WAIT FOR LSN`, sequence replication, plan advice extensions).
- Redis: `DELEX` for lock release, `INCREX` for rate limiting, LRM eviction policies, atomic slot migration, Azure Managed Redis.
- Kubernetes: HPA scale to zero (beta, on by default in 1.37), in-place pod resize, graceful shutdown default in Spring Boot.
- Elasticsearch, Cassandra, Flink, Spark: DiskBBQ vectors; Cassandra 6.0 alpha status; Flink 2.4; Spark real-time mode and 4.2.
- Comparisons: share groups, and MinIO replaced as the self-hosted object storage example.
- Spring: Boot 4.2, a table of what breaks between 3.5 and 4, a migration question, `RestTemplate` deprecation, Framework 7 resilience annotations, JUnit 6 and Testcontainers 2 in the testing examples.
- AI: current model id and stop reason handling in the structured output example, sampling parameters rejected by current Anthropic models, stateless MCP, pgvector iterative scans.
- Playbook: AI-assisted coding round, with a question.
- Java: no changes; the pages stay on Java 25, the current LTS.
