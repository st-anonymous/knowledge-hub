# Redis: persistence, replication and cluster

What you lose when a Redis node dies, and how Redis Cluster routes keys, are the two questions that separate "used Redis as a cache" from "operated Redis".

## Persistence

| Mode | How | Data loss on crash | Cost |
|---|---|---|---|
| None | Pure cache | Everything | None |
| **RDB snapshots** | `fork()`, child writes a compact point-in-time file | Everything since the last snapshot (minutes) | Fork latency and copy-on-write memory on big instances |
| **AOF** | Append every write command; `appendfsync everysec` (default) or `always` | About 1 s with `everysec`; near zero with `always` (much slower) | Larger files, periodic rewrite (fork again) |
| RDB + AOF | Since 7.0, multi-part AOF with an RDB base | Same as AOF | Recommended when Redis holds data you care about |

:::warn The fork problem
A 50 GB instance forks for every snapshot or rewrite. Fork time grows with memory (page tables), and every page written during the snapshot is copied, so memory can nearly double under heavy writes. Keep instances moderate (tens of GB), disable transparent huge pages, and leave headroom.
:::

## Replication

- Asynchronous primary → replica. The primary keeps a **replication backlog**; a briefly disconnected replica does a partial resync, otherwise a full resync (RDB transfer).
- `WAIT n timeout` blocks until n replicas acknowledged the writes. It reduces but does not eliminate loss: it is not a consensus protocol.
- Replicas serve reads, but reads can be stale.

## Sentinel (HA without sharding)

Sentinel processes monitor a primary, agree by quorum that it is down, elect a leader sentinel that promotes a replica, and tell clients the new address. Acknowledged writes on the old primary that never reached the replica are lost. During a partition the old primary can keep accepting writes from clients on its side; `min-replicas-to-write` limits that window.

## Redis Cluster (sharding)

```mermaid
flowchart LR
  CL[Smart client: slot map cached] -->|"slot 0-5460"| A[Primary A]
  CL -->|"slot 5461-10922"| B[Primary B]
  CL -->|"slot 10923-16383"| C[Primary C]
  A --- A1[Replica A1]
  B --- B1[Replica B1]
  C --- C1[Replica C1]
```

- **16,384 hash slots**: `slot = CRC16(key) mod 16384`. Each primary owns a range of slots.
- Clients cache the slot map. A wrong node answers `MOVED` (update the map) or `ASK` (slot is migrating, ask the other node once).
- **Multi-key commands, transactions and Lua scripts must touch keys in one slot.** Use **hash tags**: `{user:42}:cart` and `{user:42}:profile` hash only the part in braces, so they share a slot.
- Nodes gossip on a cluster bus; if a majority of primaries see a primary as failed, its replica is promoted.
- Resharding moves slots online. Classically this goes key by key, with `ASK` redirects meanwhile. Redis 8.4 added atomic slot migration (`CLUSTER MIGRATION`), which moves whole slots with their data, and `redis-cli --cluster reshard` uses it since 8.10.

:::tip Hot keys
Sharding does not help a single hot key: all traffic for it hits one primary. Fixes: client-side (near) caching with short TTL or Redis client-side caching (`CLIENT TRACKING`), replicate the key under N suffixes and read a random one, or split the value (counters split into N sub-counters summed on read).
:::

## Consistency summary

Redis (and Redis Cluster) is **AP-leaning with asynchronous replication**: acknowledged writes can be lost on failover, and a partitioned minority primary can accept writes that are later discarded. Do not use it as the only copy of money or inventory. Use it as a cache, a rate-limit counter, a session store or an ephemeral coordinator, with the durable truth in a database.

## Managed options

ElastiCache/MemoryDB (MemoryDB adds a durable multi-AZ transaction log, so acknowledged writes survive), Azure Managed Redis (the successor to Azure Cache for Redis, which is being retired), GCP Memorystore, Redis Cloud. Mention MemoryDB when an interviewer wants Redis speed with durability.

## Quick check

:::q[mid] Why does MGET fail in Redis Cluster, and how do you fix it?
The keys hash to different slots, possibly on different nodes, and Redis Cluster rejects cross-slot multi-key commands (`CROSSSLOT`). Use hash tags so related keys share a slot, or let the client split the request per node and merge (many clients do this for `MGET`).
:::

:::q[senior] You must not lose a rate-limit counter update, but also need sub-millisecond latency. Thoughts?
Challenge the requirement: rate limits tolerate approximate counts, so losing a second of increments on failover is acceptable and AOF `everysec` plus replicas is fine. If the counter is really financial (credits, quotas that bill), keep the source of truth in a durable store and use Redis as a fast pre-check, or use MemoryDB, which persists to a multi-AZ log before acknowledging.
:::

:::q[senior] A cluster node fails during a peak. Walk through what clients experience.
Requests for its slots fail or time out until the cluster marks it failed (`cluster-node-timeout`, default 15 s) and promotes a replica. Clients then get `MOVED` and refresh their slot map. Writes acknowledged by the old primary but not replicated are lost. Mitigate with lower node timeouts (risk of false failovers), client retries with backoff, and circuit breakers so the app degrades to the database rather than piling up threads.
:::
