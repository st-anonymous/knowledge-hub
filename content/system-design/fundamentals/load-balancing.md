# Load balancing

A load balancer spreads requests across healthy backends and hides their failures. Senior questions focus on L4 vs L7 trade-offs, long-lived connections, health checking that doesn't cause outages, and how traffic gets to the load balancer in the first place.

## The traffic path

```mermaid
flowchart LR
  U[Users] --> DNS[DNS / GeoDNS<br/>or anycast]
  DNS --> E[Edge: CDN, WAF]
  E --> L4[L4 load balancer<br/>TCP/UDP]
  L4 --> L7[L7 proxies / API gateway<br/>HTTP routing, TLS]
  L7 --> S1[Service A pods]
  L7 --> S2[Service B pods]
  S1 -.->|east-west, client-side LB or mesh| S2
```

## L4 vs L7

| | L4 (transport) | L7 (application) |
|---|---|---|
| Sees | IPs, ports, TCP/UDP | HTTP method, path, headers, cookies, gRPC methods |
| Routing | Per connection | Per request (path-based, header-based, canary by percentage) |
| TLS | Passes through (or terminates) | Usually terminates, can re-encrypt |
| Cost | Very cheap, millions of connections | More CPU per request |
| Features | Fast failover, DSR | Retries, rate limiting, auth, compression, observability |
| Examples | AWS NLB, Maglev, IPVS | Nginx, Envoy, HAProxy (both modes), AWS ALB |

**HTTP/2 and gRPC gotcha:** many requests share one long-lived connection, so an L4 balancer pins all of a client's traffic to one backend. Use L7 (request-level) balancing for gRPC, or client-side balancing.

## Algorithms

| Algorithm | Picks | Good when | Watch out |
|---|---|---|---|
| Round robin / weighted | Next in turn | Uniform requests and backends | Ignores load |
| Least connections / least requests | Fewest in flight | Variable request cost | Needs shared or per-LB state |
| Power of two choices | Best of 2 random | Large fleets, many LBs | Near-optimal with little state; Envoy's default least-request uses it |
| Consistent hashing / ring hash / Maglev | By key | Session affinity, cache locality | Uneven load on hot keys |
| Latency-aware (EWMA) | Lowest observed latency | Heterogeneous backends | Can herd onto one fast node |

## Health checks without self-inflicted outages

- **Active checks** (probe `/health`) plus **passive checks** (outlier detection: eject a backend after N consecutive 5xx).
- Keep **liveness** (process is alive) separate from **readiness** (can serve now). A readiness check that calls the database can take *every* instance out when the database blips, turning a partial failure into a total one.
- Cap ejection (e.g. never eject more than 50% of backends) and fail open if too many fail.
- Use **slow start** for new instances so a cold JVM isn't hit with full traffic.

## Connection management

- **Connection draining:** on deploy, stop sending new requests to an instance and let in-flight ones finish (respect `preStop` hooks and termination grace in Kubernetes).
- **Keep-alive and pooling** between LB and backends cuts TLS and TCP setup cost.
- **WebSockets and long polling:** connections are sticky by nature; rebalancing needs clients to reconnect, so plan reconnect with jitter, and drain gracefully.
- **Retries at the LB:** only for idempotent requests, with a retry budget (for example at most 10% extra load), otherwise retries amplify outages.

## Global load balancing

| Method | How | Trade-off |
|---|---|---|
| GeoDNS | DNS answers with the nearest region | Simple; TTL caching slows failover |
| Anycast | Same IP announced from many locations; BGP routes to nearest | Fast failover, DDoS absorption; mostly for edge/CDN and DNS |
| Global L7 (e.g. Cloud load balancers) | Single anycast IP, proxy picks a region | Managed, health-aware |

## Quick check

:::q[mid] Your gRPC service has 10 pods but one gets almost all the traffic. Why?
gRPC multiplexes requests over long-lived HTTP/2 connections. An L4 balancer (or Kubernetes ClusterIP via kube-proxy) balances connections, not requests, so a client with one connection sends everything to one pod. Use an L7 proxy (Envoy, a service mesh) or client-side load balancing with periodic connection refresh (`MAX_CONNECTION_AGE` on the server).
:::

:::q[senior] A database hiccup took every instance out of the load balancer. What went wrong and how do you design health checks?
The readiness probe checked a shared dependency, so all instances failed at once and the LB had nothing to send to. Health checks should reflect the instance's own ability to serve; dependency failures should be handled by the app (degrade, circuit break). Add outlier detection with a maximum ejection percentage and fail open when most backends look unhealthy.
:::

:::q[senior] How do you roll out a new version to 5% of traffic safely?
L7 weighted routing (gateway or mesh) sends 5% to the canary, ideally sticky per user so one person doesn't flip between versions. Compare error rate and latency SLIs between canary and baseline automatically, then step up (5, 25, 50, 100%) or roll back. Database changes must be backward compatible (expand and contract) so both versions run side by side.
:::
