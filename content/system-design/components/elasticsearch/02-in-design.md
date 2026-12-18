# Elasticsearch in system design

## Keeping it in sync with the database

Elasticsearch is a **derived store**: the database is the source of truth, and the index is rebuilt from it when needed.

```mermaid
flowchart LR
  APP[Service] -->|write| DB[(PostgreSQL)]
  DB -->|CDC: Debezium| K[Kafka]
  K --> IDX[Indexer consumers]
  IDX -->|bulk upserts, external version| ES[(Elasticsearch)]
  U[Search API] --> ES
  U -->|hydrate details if needed| DB
```

| Approach | Problem |
|---|---|
| Dual write from the service (DB then ES) | Partial failure leaves them inconsistent; ordering issues between concurrent writers |
| **CDC → Kafka → indexer** | Reliable and ordered per key; adds seconds of lag; recommended |
| Periodic batch reindex | Simple; stale for hours; fine as a nightly repair job alongside CDC |

Use **external versioning** (`version_type=external` with the DB row version or the CDC LSN) so an older event processed late cannot overwrite a newer document. Keep a full reindex path; you will need it for mapping changes.

## Relevance basics you should mention

- **Analysers per language:** stemming, stop words, synonyms (search-time synonyms are easier to update).
- **Boosting:** `multi_match` with field weights (`title^3, description`), `function_score` for popularity, recency, distance.
- **Filters vs queries:** filters (`bool.filter`) do not score and are cached; put exact constraints there.
- **Autocomplete:** `search_as_you_type`, edge n-grams, or the completion suggester (fast prefix lookup in memory). See the autocomplete HLD later.
- **Typos:** `fuzziness: AUTO` on match queries.
- **Hybrid search:** BM25 plus vector kNN combined with reciprocal rank fusion, now common for semantic product search and RAG ([RAG](#area-ai)).

## Performance and failure modes

| Problem | Cause | Fix |
|---|---|---|
| Slow aggregations | High-cardinality `terms` aggregations, aggregating on `text` | `keyword` with doc values, composite aggregations with paging, pre-aggregated rollups |
| Heap pressure, circuit breaker errors | Big aggregations, fielddata on text fields, too many shards | Avoid fielddata, fewer and larger shards, heap ≤ ~31 GB (compressed oops) and half of RAM, rest for the OS page cache |
| Mapping explosion | Dynamic mapping on user-supplied JSON keys | Strict or `flattened` mappings, field count limit |
| Deep pagination | `from` + `size` over many pages | `search_after` + point in time |
| Hot shard | Custom routing on a huge tenant, or time-based index where all writes hit today's shard | Routing partitions (`routing_partition_size`), more primaries for the hot index |
| Write rejections (429) | Indexing thread pool queue full | Back off and retry bulk, more data nodes, fewer replicas during load |
| Red cluster | Primary shard unassigned (node loss without replica) | Always ≥ 1 replica in production, snapshots to object storage |

## When not to use it

As the primary database (no transactions, refresh delay, mapping changes need reindexing, historical split-brain and data loss reputation even if much improved), for simple key lookups (use the DB or a cache), or for heavy analytical joins (ClickHouse, a warehouse). For log analytics at very large scale, ClickHouse or Loki can be much cheaper; know the trade-off.

## Questions

:::q[mid] How would you implement search for an e-commerce catalogue with 50M products?
Products in Postgres; CDC to Kafka; indexer builds denormalised product documents (with category path, brand, price, stock flag, popularity) in an index with ~10–20 primary shards (by size) and 1–2 replicas. Query: `bool` with `multi_match` on title/brand/description in `must`, filters for category, price range and in-stock, `function_score` for popularity and margin, facets via `terms` aggregations on keywords. Autocomplete on a separate small index. Cache popular queries at the API layer.
:::

:::q[senior] Search results show a product as in stock for minutes after it sold out. How do you fix it?
The stock flag travels through CDC, Kafka and refresh, so lag adds up, and stock changes very frequently (lots of reindexing). Separate fast-changing fields: keep stock out of the search document or treat it as a coarse filter, and **hydrate** live availability from the inventory service or a cache for the page of results shown. Alternatively update stock with partial updates on a dedicated fast pipeline, accepting the merge cost.
:::

:::q[senior] Elasticsearch vs OpenSearch vs a vector database for semantic search?
Elasticsearch and OpenSearch both offer BM25 plus HNSW vector search and hybrid ranking, which is ideal when you need keyword precision, filters and semantic recall together. A dedicated vector DB is attractive for pure vector workloads at large scale or when you need features like GPU indexing or very high QPS on vectors. Licensing: Elasticsearch returned to an open source licence option (AGPL) in 2024; OpenSearch is Apache 2.0 under the Linux Foundation. Pick based on what the team already operates.
:::

:::q[senior] Logs: 5 TB per day, 30 days retention, search on recent data. Design the storage.
Data streams with daily rollover via ILM, hot tier on SSD for 3–7 days with 1 replica, warm tier with force-merged read-only indices, cold or frozen tier backed by searchable snapshots in object storage for the rest, delete after 30 days. Shards around 30–50 GB. Ship logs via agents → Kafka → ingest. Compare cost with ClickHouse or Loki, which store logs columnar or index only labels.
:::
