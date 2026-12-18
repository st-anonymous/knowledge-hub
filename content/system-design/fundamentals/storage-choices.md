# Choosing a database

"Which database?" is answered from **access patterns, consistency needs and scale**, not from popularity. A senior answer names the deciding query, the storage engine behaviour behind the choice, and the operational cost.

## Decide from the access pattern

| If the dominant need is | Lean towards | Why |
|---|---|---|
| Transactions across rows, joins, constraints | PostgreSQL / MySQL | ACID, mature, flexible queries |
| Key lookups at massive write scale, multi-region | Cassandra, DynamoDB, ScyllaDB | Partitioned, leaderless or managed, LSM writes |
| Flexible documents, nested data per entity | MongoDB, Postgres JSONB | Schema flexibility; JSONB is often enough |
| Low-latency cache, counters, leaderboards, rate limits | Redis | In-memory data structures |
| Full-text search, relevance, faceting | Elasticsearch, OpenSearch | Inverted index |
| Analytics over billions of rows | ClickHouse, BigQuery, Snowflake, Druid | Columnar, vectorised scans |
| Time series metrics | Prometheus, TimescaleDB, InfluxDB, ClickHouse | Time-partitioned, compression |
| Relationships many hops deep | Neo4j, or recursive CTEs at small scale | Graph traversal |
| Blobs: images, video, backups | S3-compatible object storage | Cheap, durable, CDN friendly |
| Vector similarity | pgvector, a vector DB | ANN indexes |

Start with PostgreSQL unless a requirement rules it out; it covers relational, JSON, full text and vectors at moderate scale. Add specialised stores for specific access patterns, fed by CDC or events.

## Storage engines: B-tree vs LSM tree

| | B-tree (Postgres, MySQL InnoDB) | LSM tree (Cassandra, RocksDB, ScyllaDB) |
|---|---|---|
| Write path | Update pages in place (plus WAL) | Append to memtable and WAL, flush sorted SSTables, compact in background |
| Writes | Random I/O, write amplification from page writes | Sequential, high throughput |
| Reads | Predictable, one tree descent | May check several SSTables; Bloom filters help |
| Space | Fragmentation | Compaction reclaims; temporary space overhead |
| Best for | Read-heavy, transactional | Write-heavy, append-like |

## Indexing essentials a senior is expected to know

- **Composite index order matters:** an index on `(user_id, created_at)` serves `WHERE user_id = ? ORDER BY created_at DESC` without sorting; it doesn't serve `WHERE created_at > ?` alone.
- **Covering indexes** (`INCLUDE` in Postgres) avoid heap lookups.
- **Selectivity:** an index on a boolean column rarely helps; partial indexes (`WHERE status = 'PENDING'`) do.
- **Write cost:** each index slows inserts and updates; Postgres HOT updates only work when no indexed column changes.
- **Pagination:** `OFFSET 100000` scans and discards rows; use keyset pagination (`WHERE (created_at, id) < (?, ?) ORDER BY created_at DESC, id DESC LIMIT 50`).

## SQL vs NoSQL, honestly

| Claim | Reality |
|---|---|
| "NoSQL scales, SQL doesn't" | Postgres and MySQL scale far with replicas, partitioning and sharding (Citus, Vitess); NoSQL makes horizontal scale the default |
| "NoSQL is schemaless" | The schema moves into the application and every reader must handle every version |
| "SQL can't do flexible data" | JSONB with GIN indexes handles a lot |
| "NoSQL has no transactions" | DynamoDB and MongoDB support multi-item transactions with limits |

The real trade-off in wide-column stores like Cassandra: **you design tables per query**. Data is denormalised and duplicated, partition keys must spread load and bound partition size, and ad-hoc queries are hard.

## Polyglot persistence and its cost

Using several stores means keeping them in sync (CDC, outbox), more operational burden, and eventual consistency between them. Name a source of truth for each piece of data, and treat other stores as derived views that can be rebuilt.

## Quick check

:::q[mid] When would you choose Cassandra over PostgreSQL?
When the workload is very write-heavy with simple key-based access patterns known up front, the data volume or write rate exceeds what a sharded relational setup handles comfortably, and you need multi-region writes with high availability. You give up joins, ad-hoc queries and easy multi-row transactions, and you must model tables per query.
:::

:::q[senior] A table with 500M rows serves a paginated list by user, and page 2,000 is slow. Why, and how do you fix it?
Offset pagination makes the database read and discard all earlier rows. Switch to keyset (cursor) pagination with an index on `(user_id, created_at, id)`: the query seeks directly to the cursor position, so every page costs the same. Return an opaque cursor to clients instead of page numbers.
:::

:::q[senior] Why are LSM trees good for writes, and what do you pay on reads?
Writes go to an in-memory memtable and a sequential log, then flush as sorted immutable files, so there's no random I/O on the write path. Reads may need to check the memtable and several SSTables (mitigated by Bloom filters and compaction), and background compaction consumes I/O and causes write amplification. Tuning the compaction strategy (size-tiered vs leveled) trades write amplification against read and space amplification.
:::
