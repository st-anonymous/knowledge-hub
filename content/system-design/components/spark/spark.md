# Spark: batch and large-scale data processing

Spark is the default engine for large batch ETL, feature engineering and lakehouse processing. Backend interviews ask how a job executes (stages and shuffles), why jobs are slow (skew, spills, small files), and when to use Spark vs Flink vs a SQL warehouse.

## Execution model

```mermaid
flowchart LR
  D[Driver: plans the job] --> DAG[Logical plan → Catalyst optimiser → physical plan]
  DAG --> S1[Stage 1: narrow ops, read and filter]
  S1 -->|shuffle: groupBy, join| S2[Stage 2]
  S2 --> E1[Executors run tasks, one per partition]
```

- **Lazy evaluation:** transformations build a plan; an action (`count`, `write`) runs it.
- **Narrow** transformations (`map`, `filter`) stay in one stage. **Wide** ones (`groupBy`, `join`, `repartition`) need a **shuffle**: data is written to disk, sent across the network and read by the next stage. Shuffles dominate cost.
- One **task** per partition per stage. Too few partitions = idle cores; too many tiny ones = scheduling overhead.
- **Catalyst** optimises DataFrame/SQL plans (predicate pushdown, column pruning, join reordering); **Tungsten** uses compact binary rows and code generation. Prefer DataFrames/SQL over RDDs.
- **Adaptive Query Execution (AQE)**, on by default since Spark 3.2: re-plans at stage boundaries using real statistics (coalesces small shuffle partitions, switches to broadcast joins, splits skewed partitions).
- **Spark 4.0** (2025): ANSI SQL mode by default, a `VARIANT` type for semi-structured data, Spark Connect as the client-server API, and Python data source APIs.
- **Spark 4.1 and 4.2** (4.2 is the current line): real-time mode for streaming (below), declarative pipelines with automatic CDC upserts, a SQL `CHANGES` clause for row-level changes, geospatial types, Arrow-based Python UDFs by default, and Java 25 support.

## Joins

| Strategy | When |
|---|---|
| **Broadcast hash join** | One side small (default threshold 10 MB, often raised to a few hundred MB): ship it to every executor, no shuffle of the big side |
| Sort-merge join | Both sides large: shuffle both by key, sort, merge |
| Shuffle hash join | Medium side fits in memory per partition |
| Bucketed / storage-partitioned join | Both tables pre-bucketed on the key: avoid the shuffle entirely |

## Why is my job slow?

| Symptom | Cause | Fix |
|---|---|---|
| One task runs 50× longer than others | **Data skew** on a join or group key (null keys, a giant customer) | AQE skew join, salting the hot key, handle nulls separately, broadcast the small side |
| Spill to disk, OOM in executors | Partitions too large for memory | More shuffle partitions, fewer cores per executor, avoid `collect()` and wide rows |
| Thousands of tiny output files | Too many partitions at write | `coalesce` before write, table compaction (Iceberg/Delta `OPTIMIZE`) |
| Reading far more data than needed | No partition pruning, row-based formats | Columnar Parquet/ORC, partition by date, predicate pushdown, Z-order or clustering |
| Driver OOM | `collect()` of big data, huge broadcast, too many tasks | Write results out, limit broadcast size |
| Repeated computation | DataFrame reused by several actions | `cache()`/`persist()` the reused intermediate (and unpersist) |

## Lakehouse context

Spark usually reads and writes **open table formats** on object storage: **Apache Iceberg**, Delta Lake or Hudi. They add ACID commits, schema evolution, time travel and hidden partitioning on top of Parquet files, so many engines (Spark, Flink, Trino, warehouses) share the same tables.

## Structured Streaming

The same DataFrame API over an unbounded table, executed as micro-batches (100 ms to minutes). Checkpointing stores offsets and state; exactly-once with idempotent or transactional sinks. Good when latency of seconds is fine and the team already writes Spark; Flink for lower latency and heavy state.

**Real-time mode** (`Trigger.RealTime`, since Spark 4.1) keeps long-running tasks instead of launching one batch after another, which brings latency down to milliseconds. In Spark 4.2 it is stateless only (no aggregations, deduplication or stream-stream joins), reads only from Kafka and needs `update` output mode. The Kafka sink is at-least-once. So "Spark cannot do low latency" is outdated, but Flink is still the answer for low latency **with** state.

## Questions

:::q[mid] What triggers a shuffle and why is it expensive?
Wide transformations that need rows with the same key together: `groupBy`, `join` (non-broadcast), `distinct`, `repartition`, window functions with partitioning. Every row is serialised, written to local disk, transferred over the network and deserialised, and the stage boundary blocks until all map tasks finish.
:::

:::q[mid] `repartition` vs `coalesce`?
`repartition(n)` does a full shuffle to exactly n balanced partitions (or by key). `coalesce(n)` only merges existing partitions without a shuffle, so it is cheap but can leave unbalanced partitions and reduce parallelism upstream if placed early. Use coalesce to reduce output files at the end.
:::

:::q[senior] A daily join of 2 TB orders with 50 GB customers takes 4 hours, with one task taking 3 of them. Fix it.
Classic skew: some customer ids (guest checkout null id, a marketplace account) dominate. Check the task metrics and key distribution. Enable AQE skew join handling; filter null keys and process them separately; salt the hot keys (append 0..N to the key on the big side, explode the small side N times); consider broadcasting the customer table after projecting only needed columns (50 GB may shrink to a few GB). Also verify partition pruning on orders by date.
:::

:::q[senior] Spark, Flink or a warehouse (BigQuery, Snowflake) for a new analytics pipeline?
Warehouse SQL if the transformations are SQL-shaped and data fits the vendor model: least operational work. Spark for heavy custom transformations, ML feature pipelines, and open-format lakehouses at large scale. Flink when results must be continuous with low latency or need large keyed state. Many stacks use Flink or Kafka for real time and Spark or the warehouse for batch, sharing Iceberg tables.
:::
