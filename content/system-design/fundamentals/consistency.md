# Consistency and consensus

At senior level the question is never "what is CAP" but "which data in this system needs which guarantee, and what does each guarantee cost in latency and availability". Be ready to pick a model per data type and defend it.

## CAP, stated precisely

During a **network partition**, a replicated system must choose between **consistency** (every read sees the latest write, i.e. linearizability) and **availability** (every request to a non-failed node gets a response). Without a partition you can have both.

Common mistakes to avoid in an interview:

- CAP is not "pick two of three": partitions are not optional in a distributed system, so the real choice is C or A **when partitioned**.
- CAP's C is linearizability, not the C in ACID.
- Most systems are not purely CP or AP; they are tunable per operation (Cassandra consistency levels, DynamoDB strongly consistent reads, Kafka `acks`).

## PACELC: the everyday trade-off

**If Partitioned, choose A or C; Else, choose Latency or Consistency.** Partitions are rare; the latency cost of consistency is paid on every request.

| System | P: A or C | E: L or C | Why |
|---|---|---|---|
| DynamoDB, Cassandra (default) | A | L | Async replication, quorum tunable |
| PostgreSQL with sync replica | C | C | Commit waits for the standby |
| MongoDB (majority writes and reads) | C | C | Majority acknowledgement |
| Spanner | C | C | TrueTime commit wait trades latency for external consistency |
| Kafka with `acks=all`, `min.insync.replicas=2` | C | C | Refuses writes rather than lose them |

## Consistency models, strongest to weakest

| Model | Guarantee | Cost | Use it for |
|---|---|---|---|
| Linearizable | Every operation appears instant at one point between call and return; everyone sees the same order | Coordination on every op; unavailable in partitions | Locks, leader election, unique usernames, balances |
| Sequential | One global order consistent with each client's order, not tied to real time | Still needs coordination | Rarely chosen explicitly |
| Causal | Causally related writes seen in order by everyone; concurrent ones may differ | Track dependencies (vector clocks); available in partitions | Comments and replies, collaborative apps |
| Read-your-writes | A client always sees its own writes | Sticky sessions or read from leader after write | Profile edits, settings |
| Monotonic reads | A client never sees time go backwards | Pin a client to a replica | Feeds, timelines |
| Eventual | Replicas converge if writes stop | Cheapest; conflicts must be resolved | Counters, likes, caches, analytics |

:::tip Senior move
Split the data model by consistency need. In an e-commerce system: inventory decrement and payment are linearizable (single leader, transaction); product catalog and reviews are eventual (cached, replicated); the user's own cart is read-your-writes.
:::

## Isolation levels (single database)

Interviewers often mix distributed consistency with transaction isolation. Know the anomalies each level allows:

| Level | Dirty read | Non-repeatable read | Phantom | Write skew | Notes |
|---|---|---|---|---|---|
| Read committed | No | Yes | Yes | Yes | Postgres default |
| Repeatable read / snapshot | No | No | No in Postgres (snapshot) | Yes | MySQL InnoDB default is repeatable read |
| Serializable | No | No | No | No | Postgres uses SSI: aborts on conflict, so retry |

**Write skew** example: two doctors both check "at least one other doctor is on call" and both go off call. Each transaction read a consistent snapshot, but together they break the invariant. Fix with `SELECT ... FOR UPDATE` on the rows the invariant depends on, a constraint, or serializable isolation.

## Conflict resolution under eventual consistency

| Strategy | How | Risk |
|---|---|---|
| Last write wins (LWW) | Highest timestamp wins | Clock skew silently drops writes |
| Version vectors | Detect concurrent writes, keep siblings, app merges | App complexity |
| CRDTs | Data types that merge deterministically (counters, sets, sequences) | Limited types, metadata growth |
| Single leader per key | Avoid conflicts by routing all writes for a key to one node | Leader is a bottleneck and failover point |

## Consensus

Consensus lets nodes agree on a value (or a log of values) despite failures. It underpins leader election, configuration, distributed locks and replicated logs.

- **Raft** (etcd, Consul, Kafka KRaft, CockroachDB): a leader is elected by majority vote with terms; the leader appends entries and commits once a **majority** has them; a candidate can only win if its log is at least as up to date as a majority's, so committed entries are never lost.
- **Paxos / Multi-Paxos** (Chubby, Spanner): same guarantees, harder to implement; Raft was designed for understandability.
- **Quorum math:** with 2f+1 nodes you tolerate f failures. 3 nodes tolerate 1, 5 tolerate 2. Even numbers add cost without adding tolerance.
- **FLP result:** in a fully asynchronous system no deterministic consensus algorithm can guarantee termination with even one crash; practical systems use timeouts (partial synchrony) to make progress.

```mermaid
sequenceDiagram
  participant C as Client
  participant L as Leader (term 5)
  participant F1 as Follower 1
  participant F2 as Follower 2
  C->>L: write x=1
  L->>F1: AppendEntries(term 5, index 42)
  L->>F2: AppendEntries(term 5, index 42)
  F1-->>L: ok
  Note over L: majority (2 of 3) has index 42, commit
  L-->>C: ok
  F2-->>L: ok (late)
```

## Distributed locks and fencing

A lock service (ZooKeeper, etcd, Redis) can grant a lease, but a client can pause (GC, network) after its lease expires and still act. **Fencing tokens** fix this: the lock service hands out a monotonically increasing token with each grant, and the protected resource rejects writes carrying an older token than it has seen. Redlock (Redis multi-node locking) is debated precisely because it doesn't provide fencing on its own; for correctness-critical locks prefer a consensus-backed store and fencing.

## Quick check

:::q[mid] A user updates their profile and immediately sees the old version. Why, and how do you fix it without making everything strongly consistent?
The read went to a lagging replica. Provide read-your-writes for that user: route their reads to the leader for a short window after a write, or track the write's log position (LSN) and only read from replicas that have caught up to it, or pin the session to one replica. Everyone else can keep reading from any replica.
:::

:::q[senior] Your design uses a Redis lock to ensure only one worker processes a payment. What can go wrong?
The lock's TTL can expire while the holder is paused (GC, slow I/O), letting a second worker take it; both then process. Redis failover can lose a lock that was not yet replicated. Fix: make the payment operation idempotent (unique payment id with a DB constraint), use fencing tokens checked by the database, or use a consensus-backed lock (etcd, ZooKeeper). Treat the lock as an optimisation, the idempotency key as the guarantee.
:::

:::q[senior] Why do consensus clusters use 3 or 5 nodes and not 4?
A majority of 4 is 3, so 4 nodes tolerate one failure, the same as 3, while adding latency (more acknowledgements) and cost. 5 nodes tolerate 2 failures. Odd sizes maximise fault tolerance per node.
:::

:::q[senior] Explain write skew and how you'd prevent it in a booking system.
Two transactions read the same data, each decides based on it, and write different rows, together breaking an invariant (two bookings each see one seat free and both insert). Snapshot isolation doesn't catch it because they don't write the same row. Prevent with serializable isolation (and retries), locking the rows the check depends on (`SELECT ... FOR UPDATE` on the seat or a counter row), or a unique constraint that makes the second insert fail.
:::
