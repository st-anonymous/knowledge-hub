# ID generation

Every design that creates records at scale needs unique IDs without a single bottleneck. The senior trade-offs are uniqueness without coordination, sortability by time, index friendliness, size, and what IDs leak.

## Options compared

| Approach | Size | Sortable by time | Coordination | Index friendly | Leaks |
|---|---|---|---|---|---|
| DB auto-increment | 64-bit | Yes | Single writer | Yes | Volume, enumeration |
| UUIDv4 (random) | 128-bit | No | None | Poor: random inserts fragment B-trees | Nothing |
| UUIDv7 (RFC 9562, 2024) | 128-bit | Yes (ms timestamp prefix) | None | Good | Creation time |
| ULID | 128-bit | Yes | None | Good | Creation time |
| Snowflake-style | 64-bit | Yes (roughly) | Worker id assignment | Good | Time, worker, volume per ms |
| Ticket server / segment allocation | 64-bit | Roughly | Central, but batched | Good | Volume |
| Hash of content | Varies | No | None | Poor | Nothing; deduplicates |

## Snowflake layout

```text
| 1 bit sign | 41 bits ms since custom epoch | 10 bits machine id | 12 bits sequence |
```

- 41 bits of milliseconds is about 69 years from the chosen epoch.
- 10 bits = 1,024 workers; 12 bits = 4,096 IDs per millisecond per worker.
- **Clock going backwards** (NTP adjustment) can create duplicates: refuse to generate (wait) until the clock passes the last timestamp, or keep a logical clock.
- **Machine id assignment** needs coordination once at startup (ZooKeeper/etcd lease, Kubernetes StatefulSet ordinal, or a database row).

## Segment (range) allocation

A central table hands out ranges: a service grabs IDs 1,000,001 to 1,001,000 in one transaction and serves them from memory. Fetch the next segment asynchronously when the current one is 10 to 20% used (double buffering) so there is no pause. Meituan's Leaf popularised this. A restart wastes the rest of a segment, which is fine.

## Short codes (URL shorteners, invite codes)

| Approach | How | Notes |
|---|---|---|
| Base62 of a counter | Encode a unique 64-bit id in base62 | 7 chars cover 62^7 ≈ 3.5 trillion; sequential codes are guessable, so shuffle with a bijective scramble (e.g. a Feistel cipher on the id) |
| Random | Generate random 7 chars, insert with unique constraint, retry on collision | Simple; collision rate grows as the space fills |
| Hash of URL | First 7 chars of a hash | Same URL gives same code; collisions need handling |

## Database considerations

- Random 128-bit primary keys (UUIDv4) in a B-tree insert all over the index, causing page splits and poor cache locality; time-ordered IDs (UUIDv7, Snowflake) insert at the right edge.
- In **InnoDB** the primary key is the clustered index and every secondary index stores it, so a large random PK bloats everything.
- Time-ordered keys concentrate inserts: fine on one node, but with **range sharding** they create a hot last shard; hash-shard them instead.

## Quick check

:::q[mid] Why might UUIDv4 primary keys slow down inserts in PostgreSQL or MySQL?
Random values land anywhere in the B-tree, so each insert touches a random leaf page: more page splits, more pages that must be in memory, more write amplification. Time-ordered IDs like UUIDv7 or Snowflake append near the right edge of the index, keeping the working set small.
:::

:::q[senior] Design an ID service for 500,000 IDs per second across regions with no single point of failure.
Snowflake-style 64-bit IDs generated in-process by each service instance (no network hop): bits for time, region and worker id, and sequence. Worker ids leased from etcd at startup and renewed; refuse to start without one. Handle clock regression by waiting or failing loudly; monitor clock skew. 4,096 per ms per worker gives far more than 500k/s across a modest fleet. If IDs must be strictly increasing globally, that's a different (much harder) requirement: challenge it.
:::
