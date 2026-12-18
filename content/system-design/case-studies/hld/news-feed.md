# News feed (timeline)

The news feed is the canonical **fan-out** problem: when a user posts, do you push it to every follower's feed (fan-out on write) or assemble feeds when they are read (fan-out on read)? The senior answer is a **hybrid** with a clear rule for celebrities, plus ranking, caching and pagination that stay stable.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Users post (text, media), follow others | Feed load p99 < 200 ms |
| Home feed of followed users' posts, newest or ranked | Eventual consistency OK: a post can appear seconds later |
| Infinite scroll pagination | Highly available reads; posting can tolerate brief degradation |
| Likes and comments counts on posts | Celebrities with 100M followers must not melt the system |

## 2. Estimates

- 300M DAU, each opens the feed 10 times/day → **3B feed reads/day ≈ 35k/s**, peaks 100k+/s.
- 50M posts/day ≈ 600/s. Average 200 followers → **120k feed inserts/s** with fan-out on write; a 100M-follower celebrity post would be 100M inserts alone.
- Feed cache: keep the latest ~500 post ids per active user: 300M × 500 × 8 bytes ≈ **1.2 TB** in Redis (ids only, no content).

## 3. API and data model

```text
POST /v1/posts            {text, mediaIds}
GET  /v1/feed?cursor=...  → {items: [post...], nextCursor}
POST /v1/users/{id}/follow
```

- `posts(post_id, author_id, created_at, content, media)` sharded by `post_id` (Snowflake ids are time-ordered).
- `follows(follower_id, followee_id)` with both directions indexed (followers of X, followees of Y), in a sharded store or a graph service.
- `feed:{user_id}` in Redis: a sorted set or capped list of post ids.

## 4. High-level design

```mermaid
flowchart LR
  P[Post service] --> PDB[(Posts store)]
  P --> K[Kafka: new posts]
  K --> FO[Fan-out workers]
  FO --> SG[(Social graph)]
  FO --> FC[(Feed cache: Redis per user)]
  R[Feed service] --> FC
  R -->|celebrity posts| CEL[(Recent posts by celebrities)]
  R --> RANK[Ranking service]
  R --> HYD[Hydration: post content, author, counts]
  HYD --> PC[(Post cache)]
```

## 5. Deep dives

### Fan-out strategy

| Strategy | Write cost | Read cost | Problem |
|---|---|---|---|
| On write (push) | One insert per follower | Read one precomputed list | Celebrities: millions of writes per post; wasted work for inactive followers |
| On read (pull) | One insert | Merge recent posts of all followees at read time | Slow for users following thousands; heavy read amplification |
| **Hybrid** | Push for normal authors to **active** followers | Pull celebrity posts at read time and merge | Two code paths; a threshold to tune (for example > 100k followers) |

Further optimisations: skip fan-out to users inactive for 30 days (build their feed on next login), fan-out in batches by follower shards, and prioritise online users.

### Reading the feed

1. Get the user's precomputed ids from `feed:{user}` (push part).
2. Get recent post ids from the celebrities they follow (pull part; these lists are hot and cached).
3. Merge by time or send candidates to **ranking** (features: affinity with author, engagement, recency, content type; a lightweight model scores a few hundred candidates).
4. **Hydrate**: batch-fetch post bodies, author profiles and counts from caches.
5. Return a page with a cursor.

### Pagination that does not repeat or skip

Feeds change while the user scrolls. Use **cursor pagination** on (score or timestamp, post_id). For ranked feeds, snapshot the ranked candidate list for the session (store the ordered ids for ~30 minutes) so pages stay consistent; new posts appear via "new posts" pull-to-refresh, not by shifting pages.

### Counters

Likes and comments counts are write-hot. Aggregate increments in memory or a stream (Kafka → Flink) and write periodically; serve approximate counts from cache; keep the exact "did I like this" per user in a separate store.

### Media

Uploads go directly to object storage with pre-signed URLs; processing (resizing, transcoding) asynchronously; CDN delivery. Posts reference media ids.

### Deletions and privacy

Deleting a post or blocking a user must remove it from feeds: lazy filtering at hydration time (deleted or not visible → drop) is simpler than chasing every feed cache; optionally clean up asynchronously.

## 6. Failures and wrap-up

- Feed cache loss: rebuild on demand from the social graph and recent posts (slower first load), warm active users first.
- Fan-out backlog: feeds are eventually consistent; monitor lag; shed fan-out for inactive users first.
- Ranking service down: fall back to reverse chronological.

## Follow-up questions

:::q[mid] Why store post ids, not full posts, in each feed?
A post appears in thousands of feeds; storing content would multiply storage and make edits and deletions expensive. Ids are small; content is hydrated from a post cache shared by all readers.
:::

:::q[senior] Where exactly do you draw the celebrity line, and how does a user cross it?
By follower count and, better, by measured fan-out cost (followers × posting rate). Mark authors above a threshold as "pull" in the social graph. When an author crosses it, stop pushing new posts; their earlier pushed posts remain in feeds, and the read path merges pull candidates from now on. Moving back below the threshold can wait (hysteresis) to avoid flapping.
:::

:::q[senior] How would you make the feed ranked without blowing the latency budget?
Two stages: candidate generation (a few hundred recent posts from push and pull sources) and ranking with a lightweight model using precomputed features (author affinity, post engagement velocity from a stream job) fetched in one batch from a feature store. Cache ranked results per user for a few minutes; rank asynchronously when the app opens (prefetch). Fall back to chronological under load.
:::
