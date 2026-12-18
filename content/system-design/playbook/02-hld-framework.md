# HLD framework

A fixed sequence keeps you from drawing boxes before you know what the system must do, and from running out of time before the deep dives where most of the signal is.

## The 45-minute plan

```mermaid
flowchart LR
  A[1. Requirements<br/>5 min] --> B[2. Estimates<br/>3 to 5 min]
  B --> C[3. API and data model<br/>5 to 7 min]
  C --> D[4. High-level design<br/>8 to 10 min]
  D --> E[5. Deep dives<br/>12 to 15 min]
  E --> F[6. Scale, failures, wrap-up<br/>5 min]
```

Spend at most a third of the time before the first diagram, and at least a third on deep dives.

## 1. Requirements (5 min)

Split them, write them down, and confirm with the interviewer.

**Functional:** the 3 to 5 core use cases. Say what is out of scope.

**Non-functional:** the numbers and qualities that shape the design.

| Ask about | Why it matters |
|---|---|
| Users: DAU, peak concurrent | Sizes everything |
| Read vs write ratio | Caching, replicas, CQRS |
| Latency target (p99) | Sync vs async, caching, geography |
| Consistency needs | Strong for money and inventory; eventual for feeds and counters |
| Availability target | Replication, multi-AZ or multi-region |
| Data retention and size | Storage tiering, archival |
| Geography | CDN, regional deployments, data residency |

:::tip Phrase it as a proposal
"I'll assume 100M DAU, read-heavy at about 100:1, p99 under 200 ms for reads, and eventual consistency for counts. Does that match what you have in mind?"
:::

## 2. Estimates (3 to 5 min)

Only the numbers that change a decision: QPS (average and peak), storage per year, bandwidth, and memory for a cache. See [Back-of-envelope estimation](#playbook-estimation). Round aggressively and say what each number implies ("2,000 writes per second fits one Postgres primary; 200,000 reads per second needs a cache").

## 3. API and data model (5 to 7 min)

- **API:** 3 to 6 endpoints for the core use cases, with the important parameters (pagination cursors, idempotency keys).
- **Data model:** the main entities, their keys, and the **access patterns** ("fetch a user's last 50 messages by time"). The access patterns choose the database and the partition key.

```text
POST /v1/urls            {longUrl, customAlias?, expiresAt?}  -> {shortCode}
GET  /{shortCode}        -> 302 Location: longUrl
GET  /v1/urls/{code}/stats?from&to
```

## 4. High-level design (8 to 10 min)

Draw the request path end to end for each core use case: client, edge (CDN, load balancer, API gateway), services, caches, databases, queues, async workers. Walk one request through it out loud.

Keep it simple first. A single service and database that works is better than ten microservices you cannot justify.

## 5. Deep dives (12 to 15 min)

Pick the two or three hardest parts, or ask the interviewer which they want. Typical candidates:

| Problem | Deep-dive topics |
|---|---|
| URL shortener | ID generation, cache hit ratio, hot keys |
| Chat | Connection management, message ordering, offline delivery |
| News feed | Fan-out on write vs read, celebrity users |
| Payments | Idempotency, ledger, reconciliation, exactly-once effects |
| Ride hailing | Geo-indexing, matching, location update rate |

For each: state the options, compare them in a small table or out loud, pick one, and explain what breaks first.

## 6. Scale, failures, wrap-up (5 min)

- **Bottlenecks:** what saturates first at 10x load and how you would fix it.
- **Failures:** a node dies, a zone dies, a dependency is slow. What does the user see?
- **Operations:** key metrics and alerts, deployment and data migration.
- **Summary:** one minute recapping the design and the main trade-offs.

## Reusable building blocks

Most answers are assembled from these. Know each one's trade-offs from the component and fundamentals pages.

| Need | Default choice | Alternative |
|---|---|---|
| Relational data, transactions | PostgreSQL | MySQL |
| Huge write volume, simple key access | Cassandra | DynamoDB |
| Cache, counters, leaderboards, locks | Redis | Memcached for pure cache |
| Async work, event streams | Kafka | SQS or RabbitMQ for simple queues |
| Full-text search | Elasticsearch | Postgres full text for small scale |
| Blobs (images, video) | Object storage plus CDN | |
| Analytics | ClickHouse or a warehouse | |

## Quick check

:::q[basic] Why write non-functional requirements before drawing anything?
They decide the architecture. The same feature at 1,000 users and at 100 million users needs different storage, caching and partitioning; strong vs eventual consistency changes the database and the write path. Without them every design choice is a guess the interviewer can't evaluate.
:::

:::q[mid] The interviewer says "go deeper" on something you didn't plan. What do you do?
Restate what they are asking, list the two or three options with their trade-offs, pick one for this context, and describe how it fails and how you would detect that. If you don't know a detail, reason from first principles out loud rather than guessing a specific product feature.
:::
