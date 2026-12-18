# Video streaming (YouTube / Netflix-style)

Video systems are dominated by two pipelines: an **upload and processing pipeline** (transcoding into many renditions) and a **delivery path** that is almost entirely CDN. Interviewers want adaptive bitrate streaming explained, a transcoding pipeline that scales and recovers, and the cost and caching reasoning behind delivery.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Upload videos (up to several GB) | Playback starts < 2 s; minimal rebuffering |
| Process into multiple resolutions and codecs | Uploads resumable; processing within minutes for typical videos |
| Stream on web, mobile, TV with adaptive quality | Global scale: millions of concurrent viewers |
| Metadata, search, view counts | Cost-efficient storage and egress |

## 2. Estimates

- 500 hours of video uploaded per minute (YouTube-scale) → 720k hours/day. Storage after transcoding into ~6 renditions: several PB per day at that scale; scope down for the interview (say 50k uploads/day).
- Viewing: 1B hours/day; average bitrate 3 Mbps → enormous egress, which is why **CDN hit ratio** and codec efficiency decide cost.

## 3. Upload and processing

```mermaid
flowchart LR
  C[Client] -->|1. request upload| API[Upload API]
  API -->|pre-signed multipart URLs| C
  C -->|2. upload parts directly| RAW[(Object storage: originals)]
  RAW -->|3. upload complete event| Q[Queue / Kafka]
  Q --> ORCH[Workflow orchestrator]
  ORCH --> SPLIT[Split into segments]
  SPLIT --> TW[Transcode workers: many renditions in parallel]
  TW --> OUT[(Object storage: renditions and segments)]
  ORCH --> PKG[Package: HLS and DASH manifests, DRM]
  ORCH --> THUMB[Thumbnails, captions, moderation]
  PKG --> META[(Metadata DB: status READY)]
```

- **Resumable multipart upload** directly to object storage via pre-signed URLs: the API servers never carry video bytes.
- **Parallel transcoding:** split the source into chunks (by GOP/keyframes), transcode chunks in parallel across workers (FFmpeg on CPU, or GPUs and hardware encoders), then stitch. A 1-hour video finishes in minutes.
- **Renditions (the bitrate ladder):** e.g. 240p to 4K, in H.264 for compatibility plus HEVC/VP9/AV1 for efficiency. Per-title encoding (Netflix) chooses the ladder per video's complexity.
- **Orchestration:** a durable workflow (Temporal, Step Functions, or a state machine in a DB) tracks each step, retries failed chunks idempotently (outputs keyed by video id, rendition and chunk), and marks the video READY.

## 4. Playback: adaptive bitrate streaming

```mermaid
sequenceDiagram
  participant P as Player
  participant API as Playback API
  participant CDN as CDN edge
  participant O as Origin storage
  P->>API: play(videoId)
  API-->>P: manifest URL (signed), DRM license info
  P->>CDN: GET master.m3u8
  CDN-->>P: renditions list
  loop every 2-6 s segment
    P->>CDN: GET segment at chosen bitrate
    CDN->>O: on miss only
    CDN-->>P: segment
    P->>P: measure throughput and buffer, pick next bitrate
  end
```

- **HLS / MPEG-DASH:** video split into short segments (2–6 s) per rendition plus manifests; the player switches renditions between segments based on bandwidth and buffer health. CMAF lets HLS and DASH share segment files.
- **Startup time:** start at a low rendition, small first segments, prefetch the first segments of likely next videos, and keep manifests cacheable.
- **Live streaming:** the same model with a rolling manifest; low-latency HLS/DASH use partial segments to reach 2–5 s latency.

## 5. Delivery and cost

- **CDN everything:** segments are immutable and highly cacheable. Popular content is pre-positioned at edges (Netflix Open Connect appliances inside ISPs); the long tail is served from regional caches and origin shield.
- **Origin shield** layer between edges and storage to collapse misses.
- **Signed URLs or tokens** for access control; DRM (Widevine, FairPlay, PlayReady) for premium content.
- **Storage tiers:** recent and popular renditions in hot storage; old, rarely watched content keeps fewer renditions or moves to colder tiers (re-transcode on demand if needed).

## 6. Metadata, views and recommendations

- Video metadata in a relational or document store, cached; search via Elasticsearch ([Elasticsearch in design](#es-design)).
- **View counts:** players emit events to Kafka; stream aggregation with dedupe and fraud filtering; counts are eventually consistent and approximate in the UI.
- Watch history and resume positions: key-value store keyed by (user, video), written every few seconds by the player.

## Follow-up questions

:::q[mid] Why not stream one MP4 file over HTTP?
Progressive download works but cannot adapt to changing bandwidth (rebuffering on slow networks, wasted bandwidth on fast ones), seeking is coarser, and caching a huge single file is less efficient than small immutable segments. ABR with segments solves all of these.
:::

:::q[senior] A transcoding worker crashes halfway through a 3-hour movie. What happens?
Because the video was split into chunks and each chunk-rendition task is idempotent with outputs keyed deterministically, only the in-flight chunks are retried by the orchestrator after their lease expires. Completed chunks are not redone. The workflow state tracks progress; the video becomes READY only when all chunks and manifests exist.
:::

:::q[senior] A new episode of a hit show releases at midnight to 20M viewers. How do you prepare?
Pre-transcode and pre-position segments at CDN edges and ISP caches before release (cache warming), scale playback API and DRM license servers ahead of time, make manifests cacheable with short TTLs, stagger client prefetch, rate-limit retries in players with jitter, and have fallback CDNs with traffic steering. Monitor startup time and rebuffer ratio per region in real time.
:::
