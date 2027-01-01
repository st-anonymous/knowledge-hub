# Flink: stream processing

Flink is the standard answer for stateful, low-latency stream processing: real-time aggregations, fraud detection, enrichment and streaming ETL. Interviewers want three concepts explained crisply: **event time and watermarks**, **keyed state with checkpoints**, and **exactly-once end to end**.

## Where it fits

```mermaid
flowchart LR
  K1[Kafka: raw events] --> F[Flink job: parse, key by, window, join, state]
  DB[(DB via CDC)] --> F
  F --> K2[Kafka: derived events]
  F --> OLAP[(ClickHouse / Pinot)]
  F --> S3[(Iceberg on S3)]
  F -.checkpoints.-> CK[(Object storage)]
```

| Engine | Model | Pick when |
|---|---|---|
| **Flink** | True streaming, per-event, rich state and event time | Low latency (ms to s), complex stateful logic, large state |
| Kafka Streams | Library inside your service, state in RocksDB + changelog topics | Kafka-to-Kafka processing owned by an application team, no cluster to run |
| Spark Structured Streaming | Micro-batches; real-time mode (Spark 4.1+) for stateless Kafka pipelines | Team already on Spark, seconds of latency fine, shared batch and streaming code |

## Runtime in one table

| Piece | Role |
|---|---|
| JobManager | Schedules the job graph, coordinates checkpoints and recovery (HA via Kubernetes or ZooKeeper) |
| TaskManagers | Run parallel subtasks in slots; operators chained to avoid serialisation |
| Parallelism | Each operator runs N parallel instances; `keyBy` repartitions by key (network shuffle) |
| State backend | Heap (fast, limited by memory) or **RocksDB** (state larger than memory, incremental checkpoints) |
| Deployment | Kubernetes operator in application mode is the common production setup |

## Event time and watermarks

- **Processing time:** when the machine sees the event. Simple, but results change with lag and replays.
- **Event time:** the timestamp inside the event. Correct and reproducible, but events arrive **out of order**.
- A **watermark** with value T asserts "no more events with timestamp ≤ T are expected". When the watermark passes a window's end, the window fires.
- Typical strategy: bounded out-of-orderness (watermark = max seen timestamp − 5 s).
- **Late events** (after the watermark): drop, send to a side output, or allow lateness (`allowedLateness`) to update results.
- **Idle partitions** hold back the watermark (minimum across inputs); use `withIdleness`.

| Window | Example |
|---|---|
| Tumbling | Orders per minute |
| Sliding | Average latency over 5 min, every 30 s |
| Session | User activity with a 30 min inactivity gap |
| Global + custom trigger | Count-based or custom logic |

## State and checkpoints

Keyed state (`ValueState`, `MapState`, `ListState`) is partitioned by key and lives with the operator. Flink takes **asynchronous distributed snapshots** (Chandy-Lamport style): the JobManager injects **checkpoint barriers** into the sources; each operator snapshots its state when barriers from all inputs arrive; source offsets are stored in the same checkpoint. On failure, the job restarts from the last completed checkpoint and the sources rewind to the stored offsets, so state and input position stay consistent.

- **Savepoints** are manually triggered checkpoints for upgrades, rescaling and migrations (keep operator UIDs stable).
- **Unaligned checkpoints** help under backpressure (barriers overtake buffered data).
- State **TTL** keeps per-key state from growing forever.

## Exactly-once end to end

Inside Flink, checkpoints give exactly-once **state**. End to end needs the sink to cooperate:
- **Transactional sinks** (Kafka sink with two-phase commit): write in a transaction, commit when the checkpoint completes. Consumers must use `read_committed`, and output is visible only at checkpoint intervals (latency trade-off).
- **Idempotent sinks:** upserts by key into a database or key-value store; replays overwrite with the same value.

## Backpressure

A slow operator fills network buffers; upstream slows down automatically (credit-based flow control) instead of crashing. Symptoms: growing Kafka consumer lag, high `backPressuredTimeMsPerSecond` in the UI. Fix the slow operator (async I/O for lookups, more parallelism, avoid data skew on hot keys with pre-aggregation or salting).

## Flink SQL

Much streaming ETL is now written in Flink SQL: windowed aggregations, temporal joins against changelog tables (CDC), and `MATCH_RECOGNIZE` for patterns. Mention it as the productivity path; the DataStream API for custom logic.

**Versions:** Flink 2.0 (2025) removed the old DataSet API (batch now runs on DataStream or SQL) and introduced disaggregated state, where the ForSt backend keeps state in object storage so large jobs rescale and recover faster. Flink 2.4 came out in December 2026. Check upgrades for changed defaults: in 2.4, `CAST(bytes AS STRING)` fails on invalid UTF-8 instead of passing it through.

## Questions

:::q[mid] Why do you need watermarks?
With event time and out-of-order data, the system must decide when a window is complete. The watermark is that progress signal: it trades latency (wait longer) for completeness (fewer late events). Without it, windows would either never close or close too early.
:::

:::q[mid] What happens when a TaskManager dies?
The JobManager cancels the job's tasks, restarts them (on new slots), restores all operator state from the latest completed checkpoint, and rewinds sources to the checkpointed offsets. Events processed after that checkpoint are replayed, so sinks must be transactional or idempotent to avoid duplicates.
:::

:::q[senior] Design real-time fraud detection: flag a card with more than 5 transactions in 1 minute across 3+ countries.
Kafka topic of transactions keyed by card id; Flink job with event-time watermarks (bounded out-of-orderness of a few seconds), `keyBy(cardId)`, keyed state holding recent transactions (MapState of timestamp → country, with TTL of 1–2 minutes) or a sliding window; on each event, evict old entries and evaluate rules; emit alerts to a Kafka topic consumed by the decision service. Enrich with card profile via async I/O and a cache. RocksDB state, checkpoints every 10–30 s, exactly-once Kafka sink or idempotent alert ids. Late events go to a side output for offline review.
:::

:::q[senior] One key (a huge merchant) makes one subtask the bottleneck. Fixes?
Data skew. Two-phase aggregation: add a random salt to the key, pre-aggregate per (key, salt) in parallel, then aggregate per key. Or local pre-aggregation before the shuffle (mini-batch in Flink SQL). If logic must be per key and serial, isolate the hot key into its own pipeline.
:::
