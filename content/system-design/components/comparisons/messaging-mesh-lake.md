# Messaging, service mesh and the data lake compared

## RabbitMQ vs Kafka vs managed queues

| | Kafka | RabbitMQ | SQS (and similar) |
|---|---|---|---|
| Model | Partitioned, replayable log; consumers track offsets | Broker routes messages via exchanges to queues; deleted on ack | Managed queue, per-message visibility timeout |
| Ordering | Per partition | Per queue (single consumer) | FIFO queues per message group |
| Replay | Yes, within retention | No (streams feature adds log-like queues) | No |
| Routing | By key to partition | Rich: direct, topic patterns, headers, fan-out | Simple; SNS for fan-out |
| Per-message features | Limited (retry topics) | Acks, priorities, TTL, dead-lettering, delayed delivery | Delays, DLQ, visibility timeouts |
| Throughput | Very high (GB/s per cluster) | Moderate (tens of thousands msg/s per node typical) | Effectively unlimited, per-request cost |
| Pick when | Event streaming, CDC, many independent consumers, replay | Task queues with complex routing and per-message semantics | You want zero operations on AWS |

RabbitMQ **quorum queues** (Raft-replicated) are the durable default today; classic mirrored queues are gone. Kafka's **share groups** (production ready since 4.2) bring queue-like per-message consumption to Kafka. Pulsar separates serving (brokers) from storage (BookKeeper), with native multi-tenancy and geo-replication.

:::q[mid] When would you pick RabbitMQ over Kafka?
For work queues where each message is a task with its own retry, delay, priority and dead-lettering, with flexible routing rules, moderate volume, and no need to replay history. Kafka when events are facts many consumers read independently, at high volume, with replay and ordering by key.
:::

## Service mesh

A mesh moves network concerns out of application code into proxies managed by a control plane.

| Concern | Without mesh | With mesh |
|---|---|---|
| mTLS between services | Each service configures certs | Automatic identity (SPIFFE) and rotation |
| Retries, timeouts, circuit breaking | Libraries (Resilience4j) per language | Proxy policy, uniform across languages |
| Traffic splitting, canaries | Custom routing | Declarative weights |
| Telemetry | Instrument every service | Golden metrics and traces from proxies |

Options: **Istio** (Envoy sidecars, or **ambient mode** with per-node ztunnel for L4 plus optional waypoint proxies for L7, which avoids a sidecar per pod), **Linkerd** (lightweight Rust proxy), Cilium (eBPF-based). Costs: extra latency per hop (sub-millisecond to a few ms), resource overhead, operational complexity, and debugging another layer. Retries in both the mesh and the app multiply: configure them in one place.

:::q[senior] Your company has 30 Java services and wants mTLS and canary releases. Mesh or libraries?
With one language and Spring, libraries plus the platform (Spring Cloud Gateway for canaries at the edge, cert-manager for certificates) can work, but mTLS everywhere and consistent policy are much easier with a mesh, and Istio ambient reduces the sidecar cost. Recommend a mesh if there is a platform team to own it; otherwise start with a gateway and libraries and revisit.
:::

## Object storage, data lakes and Iceberg

- **Object storage** (S3, GCS, Azure Blob; self-hosted options such as Ceph, since the open source MinIO repository is no longer maintained): flat key → object, very high durability (11 nines), cheap, unlimited, strong read-after-write consistency on S3 since 2020, high per-request latency (tens of ms). Good for files, media, backups and the data lake. Not a filesystem: no atomic rename of directories, listing is slow, and small objects are costly per request.
- **Patterns:** pre-signed URLs for direct client upload and download, multipart upload for big files, lifecycle rules to move objects to colder tiers, versioning and object lock for protection.
- **Data lake → lakehouse:** raw Parquet files on S3 lacked transactions and schema management. **Apache Iceberg** (and Delta Lake, Hudi) add a metadata layer: snapshots for ACID commits and time travel, schema and partition evolution, hidden partitioning, and file-level statistics for pruning. Engines (Spark, Flink, Trino, Snowflake, BigQuery, ClickHouse) read the same tables.

:::q[mid] Why not just write Parquet files into S3 folders?
Concurrent writers can corrupt or half-publish a dataset, readers can see partial writes, schema changes break readers, and query engines must list many files. Iceberg makes each commit an atomic metadata swap, tracks files and statistics in manifests (no listing), and supports schema evolution and time travel.
:::

:::q[senior] Design storage for user-uploaded videos and images.
Clients upload directly to object storage with pre-signed URLs (multipart for large files); an upload-complete event (S3 notification → queue) triggers processing (thumbnails, transcoding) whose outputs are also stored in object storage; metadata lives in a database; delivery via CDN with signed URLs; lifecycle policies move old originals to infrequent-access or archive tiers. See the video streaming HLD.
:::
