# Search autocomplete (typeahead)

As the user types, return the top 5–10 completions within ~100 ms. The design splits into an **offline pipeline** that computes popular queries and a **serving layer** that answers prefix lookups from memory, plus personalisation and freshness on top.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Top-k suggestions for a prefix, ranked by popularity | p99 < 100 ms end to end (keystroke to suggestions) |
| Fresh trends appear within minutes to an hour | 100k+ QPS (every keystroke is a request) |
| Filter offensive or blocked terms | Highly available; stale suggestions acceptable |
| Optional personalisation and locale | |

## 2. Estimates

- 50M DAU × 10 searches × ~6 keystrokes (after debouncing) ≈ 3B requests/day ≈ **35k QPS**, peaks ~100k.
- Distinct queries worth suggesting: ~100M after filtering low counts. Storing top-k per prefix for prefixes up to 20 characters fits in tens of GB, sharded.

## 3. Design

```mermaid
flowchart LR
  subgraph Offline[Offline and streaming pipeline]
    L[Search logs] --> K[Kafka]
    K --> AGG[Aggregate counts per query: hourly batch + streaming trends]
    AGG --> F[Filter: blocklist, min count, normalisation]
    F --> B[Build trie with top-k per node, per locale]
    B --> S3[(Snapshots in object storage)]
  end
  subgraph Online[Serving]
    U[Client: debounce 50-100 ms, local cache] --> CDN[CDN or edge cache for short prefixes]
    CDN --> API[Suggest service]
    API --> T[In-memory trie shards]
    API --> P[Personalisation: recent searches]
  end
  S3 --> T
```

### Data structure

A **trie** where each node stores the precomputed **top-k completions** for that prefix. Lookup is O(prefix length) with no traversal of the subtree at query time. Memory is traded for latency. Alternatives: a sorted array of queries with binary search for the prefix range plus a precomputed top-k per prefix stored in a key-value map (`prefix → top-k list`), which shards trivially. See [Tries](#dsa-tries-page).

### Building and updating

- Batch job (hourly or daily) aggregates query counts with time decay, filters, and builds immutable trie snapshots per shard; servers load new snapshots and swap atomically (blue/green in memory).
- **Trending** queries: a streaming job (Flink) counts recent queries in sliding windows and pushes a small "trending overlay" merged at query time.
- Never write to the serving trie per request.

### Sharding

By prefix range (first one or two characters, adjusted for skew: "s" is much bigger than "x"), or by hash of the full prefix when using the key-value form. Replicate each shard for availability and read throughput.

### Latency tricks

- Client: debounce keystrokes, cancel in-flight requests, cache results per prefix, prefetch the next likely prefix.
- Cache the top few thousand short prefixes at the CDN edge (they dominate traffic and are not personalised).
- Personalisation as a small re-rank: merge global top-k with the user's recent searches.

## Follow-up questions

:::q[mid] Why precompute top-k at every trie node?
Without it, each request would traverse the whole subtree under the prefix to find the most popular completions: for a one-letter prefix that is millions of nodes. Precomputing makes lookup O(prefix length) at the cost of memory and offline build time, which is the right trade for a read-heavy, latency-critical path.
:::

:::q[senior] How do you get a breaking news query into suggestions within five minutes?
A streaming path: search events → Kafka → Flink sliding-window counts with a spike detector (current rate vs baseline) → a small trending store (Redis sorted sets per prefix for the affected prefixes) → the suggest service merges trending candidates into the snapshot's top-k with a boost and a safety filter. The batch snapshot still provides the stable base.
:::
