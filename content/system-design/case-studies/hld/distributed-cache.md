# Distributed cache (design Redis / Memcached as a service)

"Design a distributed cache" asks you to build the thing you usually just use: partitioning with consistent hashing, replication, eviction, hot keys and the client library. It overlaps with [Redis](#redis-cluster) and [Caching fundamentals](#fund-caching); this page is the design-from-scratch version.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| `get(key)`, `set(key, value, ttl)`, `delete(key)` | p99 < 1–2 ms within a data centre |
| Values up to ~1 MB | Millions of ops/s; scale horizontally by adding nodes |
| Eviction when full (LRU-like) | Node failure loses at most its share of the cache, briefly |
| Optional: atomic increment, compare-and-set | Rebalancing without a cache-wide miss storm |

## 2. Estimates

- 10M ops/s, 80% reads, average value 2 KB; hot set 2 TB.
- A node with 64 GB usable memory and ~200k ops/s per core-heavy node → **~40 nodes for memory**, ~50+ for throughput with headroom; plus replicas if enabled.

## 3. Design

```mermaid
flowchart LR
  APP[App with cache client: ring cached locally] -->|key hash| N1[Cache node A]
  APP --> N2[Cache node B]
  APP --> N3[Cache node C]
  CFG[(Config service: membership and ring, etcd)] -. watch .-> APP
  CFG -. health .-> N1
  N1 --- R1[Replica A']
```

### Partitioning: consistent hashing

- Hash nodes onto a ring with many **virtual nodes** each (100–200) so load spreads evenly and adding a node moves only ~1/N of keys.
- The client hashes the key, walks clockwise to the owning node. With `hash mod N`, adding one node would remap almost every key: a cache-wide miss storm.
- Alternatives: rendezvous (highest random weight) hashing; fixed slots (Redis Cluster's 16,384) with a slot map, which makes moving data explicit.

### Node internals

- Hash table + **approximate LRU** (sampling) or segmented LRU; memory allocator with slab classes (Memcached) to limit fragmentation.
- Event-loop networking; multi-threaded with sharded locks per hash bucket, or single-threaded per core (shard-per-core).
- TTL with lazy expiry on access plus background sampling.
- The exact data structure design is the [LRU cache LLD](#lld-lru).

### Replication and failure

- Pure cache: no replication needed; a lost node means misses on 1/N keys, absorbed by the database if sized for it.
- For hot or expensive data: primary + replica per partition, async replication, failover via the config service (lease-based leadership to avoid two primaries).
- **Membership and health** live in a consensus store (etcd/ZooKeeper); clients watch for ring changes.

### Hot keys

Detect with sampling in the client or node (top-k with a count-min sketch). Mitigate with client-side L1 caching (short TTL), replicating hot keys to several nodes (key#1..key#n, read a random copy), and request coalescing.

### Client responsibilities

Connection pooling, consistent hashing, timeouts (a cache must fail fast, ~5–20 ms), circuit breaking per node, batching (`multi-get` grouped by node), and **single-flight** on misses to prevent stampedes.

## 4. Consistency with the database

Cache-aside with delete-on-write and TTLs; for stricter needs, CDC-driven invalidation. Versioned values (`set if version greater`) stop stale writes from overwriting newer ones. See [Redis patterns](#redis-patterns) for the failure modes.

## Follow-up questions

:::q[mid] Why consistent hashing instead of modulo?
With `hash mod N`, changing N remaps nearly every key, so scaling or losing a node invalidates almost the whole cache and floods the database. Consistent hashing moves only the keys between the affected ring positions (~1/N), and virtual nodes keep load balanced.
:::

:::q[senior] You add 10 nodes to a 40-node cluster during peak. What happens and how do you make it safe?
About 20% of keys now map to new, empty nodes: those reads miss and hit the database. Make it gradual: add nodes one at a time with warm-up (dual-read: on a miss in the new owner, read the old owner and populate), or migrate slots with data (Redis Cluster-style). Do it off-peak and watch database load.
:::

:::q[senior] Memcached-style (no replication) or Redis-style (replicated) for a cache in front of a sharded database?
If the database can absorb the miss rate of one node's share (1/N of traffic) during a failure, no replication: simpler and cheaper. If one node's loss would overload the database (very hot data or expensive recomputation), replicate, or use multiple independent cache pools per region (Meta's approach) so one failure is absorbed by others.
:::
