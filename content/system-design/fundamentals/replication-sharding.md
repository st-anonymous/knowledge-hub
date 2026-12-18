# Replication and sharding

Replication copies the same data to several nodes (availability, read scale, locality). Sharding splits data across nodes (write scale, storage). Real systems use both, and most hard interview follow-ups live where they interact: failover, rebalancing and hot keys.

## Replication topologies

| Topology | Writes go to | Strength | Weakness | Examples |
|---|---|---|---|---|
| Single leader | One leader per shard | Simple, no write conflicts, easy strong consistency | Leader is a write bottleneck; failover complexity | PostgreSQL, MySQL, Kafka partitions, MongoDB |
| Multi-leader | Several leaders (often one per region) | Local writes in each region, survives region loss | Write conflicts need resolution | Multi-region MySQL setups, CouchDB, collaborative editing |
| Leaderless | Any replica; quorum reads and writes | No failover, high availability | Weaker guarantees, read repair and hinted handoff needed | Cassandra, DynamoDB, Riak |

## Sync vs async replication

| | Synchronous | Asynchronous | Semi-sync |
|---|---|---|---|
| Commit waits for | Replica(s) to confirm | Only the leader | At least one replica |
| Data loss on leader failure | None | Recent writes can be lost | Bounded |
| Write latency | Higher (includes slowest replica) | Lowest | Middle |
| Availability | Writes stall if replica is down | Unaffected | Falls back to async if no replica |

PostgreSQL offers `synchronous_commit` with `synchronous_standby_names` (for example `ANY 1 (s1, s2)`) so one of two standbys must confirm: no data loss on a single failure, and one slow standby doesn't stall writes.

## Replication lag problems

- **Read-your-writes violation:** user writes, then reads a stale replica. Fix: read from the leader after a write, or wait for the replica to reach the write's log position.
- **Monotonic reads violation:** consecutive reads hit different replicas and data appears to go backwards. Fix: pin the user to one replica.
- **Consistent prefix violation:** with sharded async replication, an answer appears before the question. Fix: causally related writes go to the same partition.

## Failover and split brain

Automatic failover: detect leader failure (timeout), elect a new leader (most up-to-date replica), reconfigure clients. What goes wrong:

- **Lost writes:** with async replication the new leader lacks the old leader's last writes. If the old leader returns, its extra writes must be discarded, which can collide with IDs already reused (a famous GitHub incident involved reused auto-increment keys leaking into Redis).
- **Split brain:** two nodes both believe they are leader. Prevent with consensus-based election (a majority must agree), leases, and fencing (STONITH, or epoch numbers that the storage layer checks).
- **Timeout tuning:** too short means needless failovers under load; too long means longer outages.

## Quorums (leaderless)

With N replicas, writes wait for W acknowledgements and reads query R replicas. If **W + R > N**, every read overlaps at least one replica with the latest write. Typical: N=3, W=2, R=2.

Caveats a senior should mention: sloppy quorums and hinted handoff break the overlap guarantee during failures; concurrent writes still need conflict resolution; W+R>N is not linearizability without read repair on the read path.

## Sharding strategies

| Strategy | How | Good at | Bad at |
|---|---|---|---|
| Range | Contiguous key ranges per shard | Range scans, time-series queries | Hot spots on sequential keys (timestamps, auto-increment) |
| Hash | hash(key) mod N or hash ranges | Even spread | Range queries scatter to all shards |
| Consistent hashing | Keys and nodes on a ring; key goes to next node clockwise; virtual nodes per server | Adding a node moves only ~1/N of keys | Uneven load without enough virtual nodes |
| Directory / lookup | A service maps key to shard | Full flexibility, easy moves | Extra hop; directory must be highly available |
| Geo or tenant | Shard by region or customer | Data residency, isolation | Uneven tenant sizes |

```mermaid
flowchart LR
  subgraph Ring[Consistent hash ring]
    A((Node A<br/>vnodes A1 A2 A3))
    B((Node B<br/>vnodes B1 B2 B3))
    C((Node C<br/>vnodes C1 C2 C3))
  end
  K1[key user:42] -->|hash, next vnode clockwise| B
  K2[key user:77] --> C
```

## Choosing a shard key

The shard key is the most consequential decision; changing it later means a migration.

1. **Cardinality:** many distinct values, so it can spread.
2. **Even access:** avoid keys where a few values get most traffic.
3. **Query locality:** the most common queries should hit one shard (shard by `user_id` if most queries are per user).
4. **Growth:** avoid monotonic keys with range sharding (all inserts hit the last shard).

**Cross-shard operations** are the price: joins become application-side, transactions need 2PC or sagas, global secondary indexes are either local (scatter-gather reads) or global (asynchronously updated).

## Hot keys and rebalancing

- **Hot keys** (a celebrity, a flash-sale product): split the key with a suffix (`item:123#0..7`) and aggregate on read; cache it in front; or give it a dedicated shard.
- **Rebalancing:** never use `hash mod N` with a changing N (almost every key moves). Use a fixed large number of logical partitions (e.g. 1,024) mapped to nodes, and move whole partitions (Elasticsearch, Kafka, Cassandra vnodes, Redis Cluster's 16,384 slots), or consistent hashing.
- **Resharding live:** dual-write or log-based copy to the new layout, backfill, verify, then switch reads and stop old writes.

## Quick check

:::q[mid] Why is hash(key) mod N a poor sharding function for a growing cluster?
Changing N remaps almost every key (going from 4 to 5 nodes moves about 80%), forcing a near-total data move and cold caches. Use a fixed number of logical partitions assigned to nodes, or consistent hashing, so adding a node moves only about 1/N of the data.
:::

:::q[senior] You shard orders by order_id. Product asks for "all orders for a user, newest first". What now?
That query scatters across every shard. Options: re-shard by user_id (most order queries are per user; order lookups by id then need the user id embedded in the order id, or a lookup table); keep order_id sharding and build a secondary index table sharded by user_id, maintained asynchronously via CDC or events (eventually consistent); or serve the listing from a search or analytics store. Pick based on which access pattern dominates.
:::

:::q[senior] The primary fails with async replication. What data can be lost and how do you limit it?
Writes committed on the primary but not yet shipped to the promoted replica are lost, and if the old primary returns its divergent writes must be discarded. Limit it with semi-synchronous replication (at least one replica confirms each commit), keeping lag low and alerting on it, promoting the most caught-up replica, and making downstream consumers idempotent so replays are safe.
:::

:::q[senior] How would you handle a celebrity's post getting 1M reads per second?
That one key overwhelms its shard. Cache it at several layers (CDN or edge for public content, local in-process cache with short TTL, then Redis), replicate the hot key across several cache nodes with a key suffix and pick one at random on read, and use request coalescing so a cache miss triggers one backend fetch, not thousands.
:::
