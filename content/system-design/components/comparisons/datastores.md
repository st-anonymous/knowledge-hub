# Datastores compared: ClickHouse, MongoDB and the rest

Not every component needs a deep dive. For these you need one level of depth: what it is, the one mechanism that explains its behaviour, when to pick it, and what to say when an interviewer pushes back.

## ClickHouse (columnar OLAP)

**Mechanism:** columnar storage in the **MergeTree** family: data is written in immutable sorted parts (by the `ORDER BY` key), merged in the background, compressed per column, and scanned with vectorised execution. A sparse primary index (one entry per 8,192 rows) skips granules. Result: scanning billions of rows per second for aggregations.

| Good at | Weak at |
|---|---|
| Aggregations over billions of events (dashboards, product analytics, observability) | Point updates and deletes (they are mutations or lightweight deletes, eventually applied) |
| High ingest in batches (thousands of rows per insert) | Many tiny inserts (use async inserts or buffer through Kafka) |
| Compression (10× is common) | Transactions, joins of two huge tables (improving, but design to avoid) |

Design notes: choose `ORDER BY` for your most common filters (for example `(tenant_id, event_date, event_type)`); `PARTITION BY` month for retention; **materialised views** for incremental rollups at insert time; `ReplacingMergeTree` for upsert-like dedupe (eventually); ingest via the Kafka engine or a consumer with batching. Alternatives: Apache Pinot and Druid (real-time, user-facing analytics with upserts), BigQuery/Snowflake (managed warehouses).

:::q[mid] Why not run the analytics dashboard on Postgres?
Row storage reads whole rows for every scan, so aggregating 3 columns over 1 billion rows reads all columns from disk, and MVCC and indexes add overhead. A columnar engine reads only the needed columns, compressed, with vectorised execution: often 100× faster. Keep Postgres as the system of record and feed ClickHouse via CDC or Kafka.
:::

## MongoDB (document store)

**Mechanism:** JSON-like documents (BSON) in collections, WiredTiger storage engine (B-tree, document-level concurrency, compression), replica sets with a Raft-like election (one primary), and sharding by a shard key into chunks balanced across shards. Multi-document ACID transactions exist (since 4.0/4.2) but cost more than single-document writes.

| Good at | Weak at |
|---|---|
| Aggregates read and written as a whole (a product with variants, a user profile) | Many-to-many relationships and ad-hoc joins (`$lookup` exists but is not the model) |
| Flexible, evolving schemas | Cross-document invariants at high throughput |
| Horizontal scale with a good shard key | A bad shard key (monotonic ids → hot shard; low cardinality → jumbo chunks) |

Consistency knobs: write concern (`w: majority`) and read concern (`majority`, `linearizable`), read preference for secondaries. The interview trap: "schemaless" still needs a schema discipline (validation rules, versioned documents).

:::q[mid] MongoDB or Postgres with JSONB?
If most data is relational with a few flexible attributes, Postgres with JSONB columns. If the domain is naturally documents (each read and write touches one aggregate), schemas evolve fast, and you expect to shard early, MongoDB. Team experience often decides.
:::

## Choosing a store: the master table

| Need | First choice | Why |
|---|---|---|
| System of record with transactions | **PostgreSQL** | Constraints, ACID, mature tooling |
| Cache, counters, ephemeral coordination | **Redis** | In-memory, atomic operations |
| Event log, async integration, replay | **Kafka** | Durable partitioned log |
| Full-text search, faceting | **Elasticsearch / OpenSearch** | Inverted index, relevance |
| Massive writes, simple access, multi-DC | **Cassandra / ScyllaDB / DynamoDB** | Leaderless or managed partitioned KV |
| Analytics over billions of rows | **ClickHouse / warehouse** | Columnar, vectorised |
| Document aggregates, flexible schema | **MongoDB** | Document model |
| Files, images, backups, data lake | **S3-compatible object storage** | Cheap, durable, unlimited |
| Vectors for semantic search | **pgvector, OpenSearch, or a vector DB** | ANN indexes |
| Graph traversals (fraud rings, social) | **Neo4j / graph engines** | Index-free adjacency |

See [Choosing a database](#fund-storage-choices) for the decision process.
