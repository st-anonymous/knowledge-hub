# Elasticsearch: how search works inside

Elasticsearch (and its fork OpenSearch) appears in designs for search, autocomplete, log analytics and product catalogues. Interviewers probe whether you understand the inverted index, why writes become visible only after a refresh, how shards and replicas trade off, and why it should not be your system of record.

## Core model

| Concept | Meaning |
|---|---|
| Index | A logical collection of documents with a mapping (schema) |
| Document | A JSON object with an id |
| Shard | A Lucene index; an Elasticsearch index is split into N primary shards, each with replicas |
| Segment | Immutable file set inside a shard, created on refresh and merged in the background |
| Mapping | Field types and analysers: `text` (analysed, full-text) vs `keyword` (exact, aggregations, sorting) |

## The inverted index

```mermaid
flowchart LR
  D1["Doc 1: Red running shoes"] --> AN[Analyzer: tokenise, lowercase, stem]
  D2["Doc 2: Running jacket"] --> AN
  AN --> T1["red: 1"]
  AN --> T2["run: 1, 2"]
  AN --> T3["shoe: 1"]
  AN --> T4["jacket: 2"]
```

For each term, a **postings list** of document ids (with frequencies and positions). A query is analysed the same way, postings lists are intersected or unioned, and documents are scored with **BM25** (term frequency with saturation, inverse document frequency, length normalisation).

Other per-field structures: **doc values** (columnar, on disk) for sorting and aggregations; **BKD trees** for numbers, dates and geo points; **HNSW graphs** for dense vectors (kNN search). Elasticsearch 9 also offers **DiskBBQ**, a cluster-based index of quantised vectors that reads from disk, so it needs far less RAM than HNSW.

## The write path

```mermaid
sequenceDiagram
  participant C as Client
  participant P as Primary shard
  participant R as Replica shard
  C->>P: index doc (routed by hash of _routing, default id)
  P->>P: write to in-memory buffer + translog
  P->>R: replicate operation
  R-->>P: ack
  P-->>C: ack (durable via translog, not yet searchable)
  Note over P,R: refresh (default 1 s): buffer becomes a new searchable segment
  Note over P,R: flush: Lucene commit, translog trimmed
  Note over P,R: merge: small segments combined, deleted docs purged
```

- **Near real-time:** a document is searchable after the next refresh (default every second, only on indices that received a search recently). `GET` by id is real-time.
- **Updates are delete + reindex:** segments are immutable, so an update marks the old doc deleted and writes a new one. Frequent updates to the same docs cost merges.
- **Durability:** the translog is fsynced per request by default (`index.translog.durability: request`).
- **Bulk indexing tips:** use the `_bulk` API (5–15 MB batches), raise `refresh_interval` (say 30 s or -1 during a full reindex), set replicas to 0 during the initial load and add them after.

## The read path: query then fetch

1. The coordinating node sends the query to one copy (primary or replica) of every shard.
2. **Query phase:** each shard returns the top `from + size` doc ids and scores.
3. The coordinator merges and picks the global top results.
4. **Fetch phase:** it fetches those documents from the shards that hold them.

Consequences: deep pagination (`from: 100000`) makes every shard return 100k hits, so it is capped (`index.max_result_window`, 10,000). Use `search_after` with a point-in-time for deep paging and scroll-like exports.

## Sharding and sizing

- Primary shard count is fixed at index creation (changing needs `_split`/`_shrink` or reindex). Replicas can change any time.
- Guideline: shards of **10–50 GB**; avoid thousands of tiny shards (each has memory and cluster-state overhead).
- Replicas give read throughput and HA; every write goes to every copy.
- **Time-based data** (logs, events): one index per day or week behind an alias or data stream, with **ILM** to roll over by size or age and move indices through hot → warm → cold → delete tiers.
- **Custom routing** (`routing=tenant_id`) puts a tenant's docs on one shard, so queries hit one shard instead of all. Watch for hot shards with big tenants.

## Cluster roles

Master-eligible nodes (cluster state, quorum-based election; run 3 dedicated), data nodes (hot/warm/cold tiers), coordinating-only nodes for heavy aggregations, ingest nodes for pipelines. Split brain is prevented by the voting configuration (majority quorum) since 7.x.

## Quick check

:::q[mid] Why is a document not found by search immediately after indexing?
It is in the indexing buffer and translog but not yet in a searchable segment; that happens at the next refresh (default 1 s). Use `refresh=wait_for` on the write if the caller must read it back via search, or `GET` by id, which is real-time. Do not force refresh on every write: it creates tiny segments and hurts throughput.
:::

:::q[mid] text vs keyword?
`text` is analysed into tokens for full-text matching and scoring; you cannot sort or aggregate it efficiently. `keyword` is stored as one exact value for filters, sorting and aggregations. Many fields use both via multi-fields (`title` as text, `title.raw` as keyword).
:::

:::q[senior] How do you change the mapping of a field in a 2 TB index without downtime?
Mappings of existing fields cannot change in place. Create a new index with the new mapping, reindex (the `_reindex` API, or replay from the source of truth, which is preferable), dual-write new changes to both during the backfill (or catch up from a CDC stream by timestamp), then atomically switch an **alias** from old to new and delete the old index later. Applications always use the alias.
:::
