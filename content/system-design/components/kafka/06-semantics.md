# Kafka: delivery semantics and transactions

"Exactly once" is the most misunderstood Kafka topic in interviews. Be precise about **where** the guarantee holds: producer to broker, within Kafka (read-process-write), or end to end into an external system.

## The three semantics

| Semantic | Producer side | Consumer side | Result on failure |
|---|---|---|---|
| At most once | `acks=0` or no retries | Commit offset **before** processing | Records can be lost, never duplicated |
| At least once | `acks=all`, retries | Commit offset **after** processing | Nothing lost, duplicates possible |
| Exactly once | Idempotent + transactional producer | `isolation.level=read_committed`, offsets committed in the transaction | Each input affects the output once |

At-least-once with **idempotent processing** is the default answer for most real systems; it is simpler and works with any sink.

## Where duplicates come from

```mermaid
sequenceDiagram
  participant C as Consumer
  participant DB as Database
  participant K as Kafka
  C->>K: poll (offset 41..50)
  C->>DB: write results 41..50
  Note over C: crash before commit
  C->>K: restart, committed offset still 41
  C->>DB: write results 41..50 again
```

The fix is either to make the write idempotent (upsert by a natural key, or store processed ids) or to commit the offset atomically with the output.

## Transactions

A transactional producer can write to **several partitions and commit consumer offsets** as one atomic unit.

```java
props.put("transactional.id", "payments-processor-1"); // stable per instance
producer.initTransactions();

while (true) {
    ConsumerRecords<String, String> recs = consumer.poll(Duration.ofMillis(200));
    producer.beginTransaction();
    try {
        for (var r : recs) producer.send(new ProducerRecord<>("payments-out", r.key(), transform(r.value())));
        producer.sendOffsetsToTransaction(nextOffsets(recs), consumer.groupMetadata());
        producer.commitTransaction();
    } catch (ProducerFencedException e) {
        producer.close(); break;              // a newer instance took over
    } catch (KafkaException e) {
        producer.abortTransaction();          // rewind consumer to last committed offsets
    }
}
```

### How it works

1. **Transaction coordinator:** a broker (chosen by hashing `transactional.id` onto `__transaction_state`) tracks the transaction.
2. `initTransactions()` registers the id and bumps its **epoch**, fencing any older producer with the same id (zombie fencing).
3. As the producer writes to a new partition, it tells the coordinator, which records the partition in the transaction.
4. Records are written to the partitions immediately but marked as part of an open transaction.
5. On commit, the coordinator writes PREPARE_COMMIT, then writes **commit markers** into every involved partition, then COMPLETE. Abort writes abort markers.
6. Consumers with `isolation.level=read_committed` only read up to the **last stable offset** (LSO) and skip records from aborted transactions.

:::warn Limits
Exactly-once covers **Kafka to Kafka**. The moment you write to an external database or call an API, Kafka cannot roll that back. For external sinks use idempotent writes, or store the offset in the same database transaction as the result.
:::

KIP-890 (Kafka 4.0) hardened transactions on the server side: the broker verifies that a partition is part of an ongoing transaction before accepting a transactional write, closing the "hanging transaction" class of bugs, and bumps the epoch on every transaction.

## Kafka Streams

Setting `processing.guarantee=exactly_once_v2` in Kafka Streams wires all of this up: one transactional producer per stream thread, state store changelogs and output in the same transaction, offsets committed atomically. Since Kafka 4.2, Streams applications can also use a broker-side rebalance protocol (KIP-1071), the Streams counterpart of KIP-848.

## Patterns for external side effects

- **Idempotent consumer:** keep a table of processed message ids (or use a unique constraint on a business key) and skip repeats.
- **Upserts:** design writes so that repeating them gives the same state (`INSERT ... ON CONFLICT DO UPDATE`).
- **Offset in the sink:** store `(topic, partition, offset)` in the same transaction as the data; on startup `seek()` to stored offsets and ignore Kafka's committed ones.
- **Transactional outbox** for the opposite direction (DB to Kafka); see the patterns page.

## Quick check

:::q[mid] Is exactly-once delivery possible?
Exactly-once **delivery** over a network is not, but exactly-once **processing** is: the effect of each record is applied once. Kafka gets there with idempotent producers (no duplicate writes on retry), transactions (atomic writes across partitions plus offset commit) and read_committed consumers. Outside Kafka you get the same effect with idempotent or transactional sinks.
:::

:::q[senior] What is zombie fencing and why is it needed?
If an instance stalls (GC pause, network partition), the group may give its partitions to a new instance. When the old one wakes it could still try to write and commit. With a stable `transactional.id`, the new instance's `initTransactions()` bumps the epoch; the coordinator then rejects the old producer with `ProducerFencedException`, so its writes can't commit. Since KIP-447 the consumer group generation is also checked when committing offsets in a transaction, so one transactional id per instance (not per partition) is enough.
:::

:::q[senior] What does read_committed cost?
Consumers can't read past the last stable offset, so one long-open transaction blocks consumption of everything after it in that partition, even committed records from other producers. Keep transactions short (`transaction.timeout.ms`) and monitor the gap between LSO and high watermark.
:::
