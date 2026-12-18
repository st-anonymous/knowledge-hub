# Chat system (WhatsApp / Slack-style)

Chat tests real-time delivery over persistent connections, message ordering and delivery guarantees, offline sync, fan-out for groups, and presence. The deep dives that matter: **connection routing**, **per-conversation ordering with exactly-once display**, and **storage keyed for "latest messages"**.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| 1:1 and group chats (groups up to 1,000) | Delivery latency p99 < 300 ms when both online |
| Sent, delivered and read receipts | No message loss once the server acks "sent" |
| Offline users receive messages on reconnect; multi-device sync | Messages ordered consistently within a conversation |
| Presence (online, last seen), typing indicators | 99.99% availability; global users |
| Media (images, files) | End-to-end encryption (discuss as a follow-up) |

## 2. Estimates

- 500M DAU, 40 messages per user per day → **20B messages/day ≈ 230k/s**, peaks ~1M/s.
- Concurrent connections: ~100M at peak; at ~100k–1M connections per gateway node (tuned, mostly idle WebSockets), **hundreds of gateway nodes**.
- Storage: 20B × ~200 bytes ≈ **4 TB/day** of message data before replication; media stored separately in object storage.

## 3. API and data model

- Client ↔ gateway: **WebSocket** (or MQTT on mobile) carrying frames: `send{clientMsgId, convId, body}`, `ack{serverMsgId, seq}`, `deliver{msg}`, `receipt{convId, upToSeq, type}`, `sync{convId, afterSeq}`.
- REST for history, conversation lists and media upload URLs.

| Table | Key | Notes |
|---|---|---|
| `messages` | `((conv_id, bucket), seq DESC)` | Cassandra/ScyllaDB; see [Cassandra modelling](#cassandra-modeling) |
| `conversations_by_user` | `(user_id), last_activity DESC` | Inbox list |
| `members` | `(conv_id) → user_ids` | Group membership |
| `receipts` | `(conv_id, user_id) → last_delivered_seq, last_read_seq` | Per-user cursors, not per-message rows |

## 4. High-level design

```mermaid
flowchart LR
  A[Client A] <-->|WebSocket| G1[Gateway 1]
  B[Client B] <-->|WebSocket| G2[Gateway 2]
  G1 --> CS[Chat service]
  CS --> SEQ[Sequencer per conversation]
  CS --> DB[(Message store)]
  CS --> K[Kafka: per-conversation partitions]
  K --> FO[Fan-out workers]
  FO --> REG[(Session registry: user → gateway)]
  FO --> G2
  FO --> PUSH[Push notifications: APNs, FCM]
  PR[Presence service] <--> G1
  PR <--> G2
```

Flow for A → B: A's gateway forwards `send` to the chat service; it assigns the next sequence number for the conversation, persists the message, acks A ("sent", with `serverMsgId` and `seq`), and publishes to Kafka. Fan-out workers look up B's devices in the session registry; if online, push to B's gateway, which delivers over the socket; B's client acks ("delivered"). If offline, send a push notification; B syncs on reconnect.

## 5. Deep dives

### Ordering and exactly-once display

- **Per-conversation sequence numbers** define the order. Generate them with a sequencer owning each conversation (Kafka partition by `conv_id` with a single writer per partition, or an atomic counter per conversation in Redis/DB). Global ordering is unnecessary.
- The client sends a **`clientMsgId`** (UUID); the server dedupes retries by it, so a resend after a lost ack does not create a duplicate.
- Clients render by `seq` and detect gaps (`seq` 41 then 43): fetch the missing range with `sync`.
- Delivery is **at least once** between components; idempotent writes keyed by `(conv_id, seq)` or `clientMsgId` give exactly-once effect.

### Connection management

- Gateways are stateful only for sockets; they register `user/device → gateway id` in a session registry (Redis with TTL refreshed by heartbeats).
- Heartbeats every 30–60 s detect dead connections and keep NAT mappings alive.
- **Reconnect storms** after a gateway deploy or crash: clients reconnect with jittered backoff; drain gateways gradually (tell clients to reconnect elsewhere).
- Routing to a specific gateway: workers send via an internal RPC or a per-gateway queue (gateway subscribes to its own topic).

### Group fan-out

Small groups (≤ 1,000): fan-out on write (one delivery per online member, inbox update per member). Huge channels (Slack-like broadcast or Telegram channels): store once and fan-out on read (members pull from the channel's timeline), pushing only lightweight notifications. Same trade-off as the [news feed](#hld-news-feed).

### Offline sync and multi-device

Each device keeps `lastSeq` per conversation; on reconnect it requests conversations changed since its last sync (from `conversations_by_user`) and then messages after `lastSeq`. Read receipts are cursors (`last_read_seq`), so syncing them is cheap.

### Presence

Presence is high-churn and lossy-tolerant: gateway heartbeats update a presence store (Redis with TTL); publish changes only to interested subscribers (contacts who are online and currently viewing), throttle typing indicators, and compute "last seen" lazily. Never fan out presence to all contacts on every change.

### Storage

Cassandra/ScyllaDB with time-bucketed partitions, TWCS, and TTL if the product has retention. Hot recent messages are also cached. Media: pre-signed upload to object storage, message carries the URL; thumbnails generated asynchronously; CDN for download.

### End-to-end encryption (follow-up)

With E2EE (Signal protocol), the server only routes ciphertext: no server-side search, and group messages are encrypted per member device or with sender keys. Key distribution and multi-device add complexity; mention it as a product decision that changes the design.

## 6. Failures and wrap-up

| Failure | Handling |
|---|---|
| Gateway node dies | Clients reconnect elsewhere; undelivered messages are already persisted; sync fills gaps |
| Fan-out lag | Kafka absorbs bursts; monitor lag per partition; scale workers |
| Message store region outage | Multi-region replication (LOCAL_QUORUM per region); conversation home region for sequencing |
| Push provider throttling | Queue and collapse notifications per conversation |

## Follow-up questions

:::q[mid] WebSocket, long polling or server-sent events?
WebSockets give full-duplex, low-overhead messaging over one connection, ideal for chat. SSE is server-to-client only (fine for feeds and notifications). Long polling works everywhere but costs a request per message batch. Mobile apps often use MQTT or a custom protocol over TCP for battery efficiency; all need push notifications when the app is backgrounded.
:::

:::q[senior] How do you guarantee a message is never lost once the sender sees "sent"?
Ack only after the message is durably stored (quorum write) and the sequence assigned. Before that, the client keeps it in an outbox and retries with the same `clientMsgId`; the server dedupes. Fan-out and delivery can fail and retry from Kafka and the store, because the source of truth is already durable.
:::

:::q[senior] A group with 100k members posts a message. What changes?
Fan-out on write to 100k inboxes per message is too expensive for active large groups. Switch to fan-out on read: store the message once in the group timeline, push a lightweight "new activity" notification (collapsed) to online members, and let clients pull. Limit who can post (broadcast channels), and rate limit.
:::
