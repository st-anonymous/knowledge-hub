# Kafka: storage internals

Each partition replica is a directory on disk: `orders-3/`. Inside, the log is split into **segments** so old data can be deleted or compacted a file at a time.

## Segment files

```
orders-3/
  00000000000000000000.log        # record batches
  00000000000000000000.index      # offset -> byte position (sparse)
  00000000000000000000.timeindex  # timestamp -> offset (sparse)
  00000000000005367851.log        # next segment, named by its base offset
  00000000000005367851.index
  00000000000005367851.timeindex
  00000000000005367851.snapshot   # producer state for idempotence
  leader-epoch-checkpoint
```

- Only the newest, **active segment** is written to.
- A segment rolls when it reaches `segment.bytes` (1 GB default) or `segment.ms` (7 days).
- The `.index` is **sparse**: an entry every `index.interval.bytes` (4 KB). To find offset N, binary search the segment file names, binary search the index for the nearest lower entry, then scan forward a few KB. Index files are memory mapped.
- The `.timeindex` serves `offsetsForTimes()` lookups, for "replay from 9:00".

## Record batch format

Records are stored in **batches** with one header (base offset, producer id, epoch, base sequence, transactional and control flags, CRC, compression codec) and records that hold deltas for offset and timestamp. The broker stores a producer's compressed batch as is and validates it without decompressing in the common case. Consumers decompress.

## Retention

| Policy | Config | Behaviour |
|---|---|---|
| Time | `retention.ms` (7 days) | Delete closed segments whose newest record is older than this |
| Size | `retention.bytes` (unlimited) | Delete oldest segments when the partition exceeds this |
| Compaction | `cleanup.policy=compact` | Keep at least the latest record for each key |
| Both | `cleanup.policy=compact,delete` | Compact, and also drop by time or size |

Deletion is whole segments only, so data can live slightly longer than the retention setting.

## Log compaction

Compaction keeps the **last value per key**, turning a topic into a durable changelog or snapshot of a table.

```mermaid
flowchart LR
  subgraph Bef[Before]
    a1[k1=A] --- b1[k2=X] --- a2[k1=B] --- c1[k3=P] --- b2[k2=null] --- a3[k1=C]
  end
  subgraph Aft[After compaction]
    c1x[k3=P] --- b2x[k2=null tombstone] --- a3x[k1=C]
  end
  Bef --> Aft
```

- The log has a **clean** part (already compacted) and a **dirty** head. The cleaner thread builds a key to latest offset map of the dirty part and rewrites older segments, dropping overwritten records.
- Offsets never change; compacted logs just have gaps.
- A record with a **null value is a tombstone**: it deletes the key, and the tombstone itself is removed after `delete.retention.ms`.
- The active segment is never compacted. `min.compaction.lag.ms` and `max.compaction.lag.ms` bound how soon and how late a record can be compacted.

Uses: `__consumer_offsets`, Kafka Streams state store changelogs, CDC topics, configuration and reference data that services load at startup.

## Tiered storage (KIP-405)

Production ready since Kafka 3.9. Closed segments are copied to object storage (S3, GCS, Azure Blob) and deleted locally after `local.retention.ms`; reads of old data are served from the remote tier.

- Brokers become lighter: local disks hold only the recent hot data.
- Long retention (months, years) gets cheap.
- Rebalancing and broker replacement are faster because less data moves.
- Older data reads are slower; compacted topics are not supported.

## Why it is fast, in detail

1. **Page cache:** Kafka writes to the OS page cache and lets the kernel flush. Consumers that keep up read from memory. Durability comes from replication, not from `fsync` on every write (`flush.messages` is effectively off by default).
2. **Zero-copy:** for plaintext connections, `FileChannel.transferTo` (`sendfile`) sends bytes from page cache to the NIC without copying to user space. TLS breaks this, since the broker must encrypt.
3. **Sequential access:** appends and sequential reads on large files are fast even on HDDs.
4. **Batch everything:** network requests, disk writes and compression all work on batches.
5. **No per-message state on the broker:** consumers track offsets, so the broker has no per-message acknowledgement bookkeeping.

## Quick check

:::q[mid] How does Kafka find the record at a given offset quickly?
Segment files are named by base offset, so a binary search over segment names finds the right segment. Its sparse `.index` (memory mapped) is binary searched for the nearest lower offset and gives a byte position, and the broker scans forward from there. It is a few KB of reading at most.
:::

:::q[mid] When would you use a compacted topic?
When consumers need the current state per key rather than full history: user profiles, account settings, the latest price per product, Kafka Streams state store changelogs, or CDC streams that a new service bootstraps from. A new consumer reads the whole compacted topic and gets one value per key.
:::

:::q[senior] Kafka does not fsync each write. Is that unsafe?
It relies on replication instead: with `acks=all` and `min.insync.replicas=2`, a record is acknowledged only once it is in the page cache of at least two brokers, ideally in different zones. Losing it requires those machines to lose power at the same moment, before the kernel flushes. That is an accepted trade-off for throughput; you can force flushing with `flush.messages` or `flush.ms` but it costs a lot of performance.
:::
