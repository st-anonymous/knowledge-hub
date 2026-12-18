# Web crawler

Crawl a large part of the web (or a set of sites) continuously to feed a search index or a dataset. The interesting parts are not fetching pages; they are the **URL frontier** (what to fetch next, politely), **deduplication** at billions of URLs, and keeping it all restartable.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Start from seed URLs, follow links, store page content | Scale: about 1 billion pages a month |
| Respect robots.txt and per-host rate limits | Politeness: never overload a host |
| Recrawl pages based on how often they change | Robust to traps, malformed HTML, slow servers |
| Skip duplicate URLs and near-duplicate content | Restartable: no lost work after crashes |
| HTML only to begin with; extensible to other types | Extensible: new processors (PDF, images) plug in |

Ask: is it a general web crawler or a focused one (a few domains)? Do we render JavaScript? Freshness target for news vs static pages?

## 2. Estimates

- 1B pages a month ≈ 400 pages per second average; plan for 1,000 to 2,000 at peak.
- Average page 100 KB compressed HTML → 100 TB a month of raw content. Store compressed in object storage; keep 1 to 2 versions per URL.
- URL seen set: 10B URLs × 8-byte hash = 80 GB, fits in a sharded in-memory set or a Bloom filter (about 12 GB at 1% false positives for 10B).
- Per fetch latency often 1 to 2 s, so 2,000 pages per second needs thousands of concurrent connections across the fleet: async I/O, not a thread per request.

## 3. Design

```mermaid
flowchart LR
  S[Seeds] --> F[URL frontier]
  F --> FW[Fetcher workers, async]
  FW --> DNS[DNS cache]
  FW --> RB[robots.txt cache]
  FW --> W[(Web)]
  FW --> CS[(Raw content store: object storage)]
  FW --> P[Parser]
  P --> CD{Content seen? SimHash}
  CD -->|new| IDX[Indexer and downstream via Kafka]
  P --> LE[Link extractor and URL normaliser]
  LE --> UF{URL seen? Bloom plus store}
  UF -->|new| F
  F --> SCH[Recrawl scheduler]
  SCH --> F
```

### URL frontier (the core)

Two layers, from the classic Mercator design:

1. **Front queues by priority.** A prioritiser scores URLs (page rank estimate, change frequency, domain importance) and puts them into a few priority queues.
2. **Back queues by host.** Each back queue holds URLs of exactly one host. A heap keyed by "next allowed fetch time" per host decides which host a worker may hit next. After a fetch, the host's next time = now + crawl delay (from robots.txt or a default based on the host's response time).

This gives politeness by construction: one connection per host at a time, with a delay, while thousands of hosts are fetched in parallel. Shard the frontier by **hash(host)** so one host's queue lives on one node; persist queues to disk (or Kafka partitions keyed by host) so a crash loses nothing.

### Deduplication

- **URLs:** normalise first (lowercase host, remove default ports, fragments, sort query params, strip tracking params), then check a Bloom filter. A Bloom hit may be a false positive, so check the authoritative URL store (a key-value store) only on hits. A miss is definitely new.
- **Content:** exact duplicates by hash of the body; near duplicates (mirrors, boilerplate changes) by **SimHash** with a Hamming distance threshold. Up to a third of the web is duplicate content.

### Fetching

Async HTTP clients, connection reuse per host, timeouts at every stage (connect, first byte, total), max body size, and a DNS cache, because DNS resolution is a classic bottleneck. Honour `robots.txt` (cached per host with a TTL) and `Retry-After`.

### Traps and bad content

Calendars and session IDs create infinite URL spaces. Limit URL length and path depth, cap pages per host per crawl cycle, detect repeating path segments, and lower the priority of hosts whose pages are mostly duplicates.

### Recrawl

Track each page's change history. Pages that changed recently are recrawled sooner (an adaptive interval: halve it when changed, double it when unchanged, within bounds). Use `If-Modified-Since` and ETags to make unchanged recrawls cheap.

### Storage and downstream

Raw HTML in object storage keyed by URL hash and fetch time; metadata (status, last fetch, checksum, next crawl time) in a wide-column store such as [Cassandra](#cassandra-modeling); parsed documents published to [Kafka](#kafka-patterns) for the indexer and other consumers.

## 4. Scaling and failure

- Add fetcher nodes freely: they are stateless and pull from the frontier.
- Frontier nodes own host shards; use [consistent hashing](#hld-distributed-cache) so adding a node moves few hosts.
- Checkpoint frontier state; on restart, a worker re-fetches the URLs it had leased but not acknowledged (at-least-once is fine because fetches are idempotent and dedup catches repeats).
- Geographically distribute fetchers to be close to hosts and spread load.

## Follow-up questions

:::q[senior] How do you guarantee politeness when hundreds of fetchers run in parallel?
Route all URLs of a host to one frontier shard and give that shard a per-host next-allowed-time. Workers can only take a URL whose host is due. Politeness is a property of the frontier, not of the fetchers, so adding fetchers cannot break it.
:::

:::q[senior] Why a Bloom filter for seen URLs, and what about its false positives?
It answers "definitely not seen" in a few bits per URL, which keeps the common case (new URL) in memory. A false positive would skip a new URL, so on a Bloom hit check the authoritative store if completeness matters; at 1% that check is rare. A Bloom filter cannot delete, so rebuild it periodically or use a counting variant.
:::

:::q[mid] How do you handle JavaScript-heavy sites?
A separate rendering tier with headless browsers, used only for hosts that need it (detected by comparing raw HTML with rendered output on a sample). It is 10 to 100 times more expensive per page, so keep it off the default path.
:::

:::q[senior] How would you prioritise what to crawl with a limited budget?
Score by expected value: importance (link-based rank, traffic), freshness need (change rate), and coverage of new hosts. Spend most of the budget on recrawling important, fast-changing pages, and a fixed share on discovery.
:::

:::q[mid] How do you detect near-duplicate pages at scale?
SimHash: hash shingles (word n-grams) to a 64-bit fingerprint where similar documents differ in few bits. Index fingerprints split into blocks so that candidates within Hamming distance 3 can be found with a few exact lookups.
:::
