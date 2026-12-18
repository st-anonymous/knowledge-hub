# Ride hailing (Uber / Ola-style)

Ride hailing combines a **high-frequency location stream**, a **geospatial index** for nearby drivers, a **matching** step that must not double-assign a driver, and a **trip state machine** with payments at the end. The deep dives: geo-indexing, dispatch consistency, and surge pricing.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Drivers stream location every 3–5 s | Match a rider within seconds; p99 location write < 100 ms |
| Riders request a ride; see nearby cars and ETA | A driver is never assigned two trips |
| Match rider with a driver who accepts | High availability per city; city-level failure isolation |
| Trip lifecycle, live tracking, fare, payment, ratings | Location data can be slightly stale (seconds) |

## 2. Estimates

- 5M active drivers at peak, location every 4 s → **~1.25M location updates/s**.
- 500k ride requests per minute at global peak ≈ 8k/s.
- Location data is ephemeral: only the latest position matters for matching; history goes to cheap storage for analytics and disputes.

## 3. High-level design

```mermaid
flowchart LR
  D[Driver app] -->|location every 4 s| LS[Location service]
  LS --> GEO[(Geo index in memory: cells to drivers)]
  LS --> K[Kafka: location stream]
  K --> HIST[(Location history: object storage or TSDB)]
  K --> SURGE[Surge pricing: Flink]
  R[Rider app] --> RQ[Ride request service]
  RQ --> PRICE[Pricing and ETA]
  RQ --> DISP[Dispatch / matching]
  DISP --> GEO
  DISP --> LOCK[(Driver state: available, offered, on trip)]
  DISP -->|offer| D
  RQ --> TRIP[Trip service: state machine]
  TRIP --> PAY[Payments]
  D <-->|WebSocket or push| GW[Realtime gateway]
  R <--> GW
```

## 4. Deep dives

### Geospatial indexing

| Option | How | Notes |
|---|---|---|
| **Geohash** | Interleave lat/lng bits into a string; nearby points share prefixes | Simple; cell edges need neighbour lookup; cells distort near poles |
| **H3 (hexagonal cells)** | Uber's hierarchical hex grid; neighbours are uniform distance | Great for radius search and surge zones |
| **S2 (Google)** | Sphere projected to cube faces, Hilbert curve cells | Good region coverings |
| Quadtree | Adaptive subdivision by density | In-memory, rebalancing cost |
| Redis GEO | Sorted set with geohash scores, `GEOSEARCH` | Quick to build; one big key per city must be sharded |

Recommended: an in-memory index keyed by **H3 cell → set of available drivers**, sharded by city (and by cell ranges within big cities). Each location update moves the driver between cells if needed. A nearby search checks the rider's cell plus k rings of neighbours, then ranks candidates by **ETA on the road network** (not straight-line distance), from a routing service.

### Matching without double assignment

1. Dispatch gets candidate drivers, ranks them (ETA, rating, acceptance rate; batch matching across many requests every few seconds gives better global results than greedy per request).
2. **Atomically claim** the driver: conditional update of driver state `AVAILABLE → OFFERED(trip id)` (Redis Lua or a DB compare-and-set with a version). If it fails, try the next driver.
3. Send the offer with a timeout (10–15 s). On decline or timeout, release (`OFFERED → AVAILABLE`) and try the next.
4. On accept, `OFFERED → ON_TRIP` and the trip moves to `DRIVER_ASSIGNED`.

Partition dispatch by city (or by geo shard) so one dispatcher instance owns a region's state, avoiding cross-instance races and making the claim local.

### Trip state machine

`REQUESTED → DRIVER_ASSIGNED → DRIVER_ARRIVED → IN_PROGRESS → COMPLETED → PAID` with `CANCELLED` branches. Persist every transition (event-sourced trip log), make transitions idempotent (clients retry over flaky mobile networks), and drive side effects (fare, payment, notifications) from transition events. Payment at completion via the [payment system](#hld-payments).

### Surge pricing

A Flink job aggregates open requests and available drivers per H3 cell per minute, computes a multiplier with smoothing (avoid flapping) and caps, and publishes to a price cache read by the pricing service. The quoted price is locked with the request for a few minutes.

### Live tracking

Driver locations for an active trip are pushed to the rider via the realtime gateway (WebSocket), throttled to every few seconds, with client-side interpolation for smooth movement.

## 5. Failures and wrap-up

| Failure | Handling |
|---|---|
| Geo index node lost | Rebuilt within seconds from the next location updates (state is ephemeral) |
| Driver app offline mid-trip | Trip continues; app buffers locations and syncs; heartbeat timeouts mark driver unavailable for new offers |
| Dispatcher crash | Offers in flight time out; requests are retried by another instance; driver claims expire via TTL |
| Region outage | Cities are independent cells; fail over a city's services to another region |

## Follow-up questions

:::q[mid] Why not store driver locations in Postgres with PostGIS?
1M+ updates per second of ephemeral data would overwhelm a transactional database with writes, WAL and vacuum, while the data is only useful for seconds. An in-memory, sharded geo index handles the write rate; durable history goes to a stream and cheap storage. PostGIS is fine for static places (pickup points, zones).
:::

:::q[senior] Greedy matching vs batch matching?
Greedy assigns each request to its best driver immediately, which can be globally poor (taking a driver who was the only option for another rider). Batch matching collects requests and drivers over a short window (2 s) per region and solves an assignment problem (Hungarian algorithm or min-cost flow, or heuristics) to minimise total ETA. It adds a little latency but improves global efficiency; many platforms use it at scale.
:::

:::q[senior] How do you compute ETA quickly for many candidates?
Precomputed road graph with contraction hierarchies (or a commercial routing engine), traffic-aware edge weights updated from recent trip speeds, and many-to-one queries for candidates. Cache ETAs between H3 cells for coarse estimates, refine for the final few candidates.
:::
