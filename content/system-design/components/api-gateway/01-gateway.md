# API gateway, edge and load balancers in practice

The gateway is the box every HLD diagram has between clients and services. Interviewers check that you know what belongs in it (cross-cutting edge concerns) and what does not (business logic), how it fails, and how it differs from a load balancer and a service mesh. Load-balancing algorithms and L4 vs L7 are covered in [Load balancing](#fund-load-balancing).

## Where it sits

```mermaid
flowchart LR
  M[Mobile] --> CDN[CDN and WAF]
  W[Web] --> CDN
  P[Partners] --> CDN
  CDN --> LB[L4/L7 cloud load balancer]
  LB --> GW[API gateway cluster]
  GW --> BFF1[Mobile BFF]
  GW --> S1[Orders service]
  GW --> S2[Catalog service]
  S1 <-->|east-west: mesh or client LB| S2
```

| Layer | Owns |
|---|---|
| CDN / WAF | TLS at the edge close to users, caching static and cacheable API responses, DDoS and bot protection, OWASP rules |
| Cloud load balancer | Spreading connections across gateway instances, health checks, cross-zone failover |
| **API gateway** | North-south API concerns: routing, authentication, rate limiting, request shaping, API versioning, observability |
| BFF (backend for frontend) | Per-client aggregation and shaping (mobile wants one call for a screen) |
| Service mesh | East-west concerns between services: mTLS, retries, timeouts, traffic splitting, telemetry |

## Gateway responsibilities

| Concern | Notes |
|---|---|
| **Routing** | By host, path, header, version; canary weights |
| **Authentication** | Validate JWTs (signature via cached JWKS, expiry, audience) or opaque tokens via introspection; pass a verified identity downstream. Authorisation of business rules stays in services |
| **Rate limiting and quotas** | Per API key, user, IP; local token buckets plus a shared store for global limits. See [Rate limiting](#fund-rate-limiting) |
| **Request shaping** | Size limits, schema validation, header normalisation, protocol translation (REST to gRPC) |
| **Resilience** | Timeouts per route, circuit breakers, limited retries (only idempotent methods), load shedding |
| **Observability** | Trace id injection, access logs, per-route RED metrics |
| **Caching** | Response caching for safe GETs with correct `Cache-Control` and `Vary` |

:::warn What not to put in the gateway
Business logic, orchestration of multi-step workflows, and data joins across services. A "smart gateway" becomes a shared monolith that every team must change and deploy. Keep it thin and configuration-driven; put aggregation in BFFs owned by client teams.
:::

## Products you can name

| Product | Notes |
|---|---|
| **Envoy** (and Envoy-based: Istio ingress, Envoy Gateway, Gloo) | High-performance L7 proxy, dynamic config via xDS, the base of most meshes |
| **NGINX / Kong** | NGINX core; Kong adds a plugin ecosystem and admin API |
| **Spring Cloud Gateway** | Java/Spring, reactive (Netty), route predicates and filters in code or config; good when the team is Spring-heavy |
| **AWS API Gateway / Azure APIM / Apigee** | Managed, with API keys, usage plans, developer portals; per-request pricing and added latency |
| **Gateway API** (Kubernetes) | The standard Kubernetes API for configuring gateways, implemented by Envoy Gateway, Istio, NGINX and cloud providers |

## Failure modes

- **Single point of failure:** run it as a stateless, horizontally scaled cluster behind the cloud LB, across zones.
- **Retry storms:** the gateway retries, services retry, clients retry: a 3 × 3 × 3 amplification during an outage. Retry at one layer only, with budgets (for example at most 10% extra requests) and jittered backoff.
- **Timeout mismatch:** gateway timeout shorter than the service's means the client gives up while the service keeps working (and may complete a write). Set timeouts decreasing inward, and use idempotency keys for writes.
- **Noisy neighbour:** one partner's burst consumes gateway threads or connection pools. Per-tenant rate limits and bulkheads (separate pools per upstream).
- **Head-of-line blocking** on a thread-per-request gateway: prefer event-loop gateways (Envoy, Netty-based) for many slow upstreams.
- **Config pushes** that break routing for everyone: validate, canary config changes, keep fast rollback.

## Authentication flow at the edge

```mermaid
sequenceDiagram
  participant C as Client
  participant G as Gateway
  participant I as Identity provider
  participant S as Service
  C->>I: OAuth 2 / OIDC login
  I-->>C: access token (JWT, 5-15 min)
  C->>G: request + Bearer token
  G->>G: verify signature with cached JWKS, check exp, aud, scopes
  G->>S: request + verified identity headers (and mTLS)
  S->>S: business authorisation (can this user see order 42?)
```

Revocation: short-lived access tokens plus refresh tokens; for immediate revocation keep a small deny list of token ids at the gateway. See [Security basics](#fund-security-basics).

## Quick check

:::q[mid] API gateway vs load balancer vs service mesh?
A load balancer spreads traffic across instances (L4 connections or L7 requests) with health checks. A gateway is an L7 proxy for external API traffic that adds API concerns: auth, rate limits, routing by API, transformations, keys and quotas. A mesh handles service-to-service traffic with sidecars or node proxies: mTLS, retries, traffic policy and telemetry, without changing application code. Many products blur the lines (Envoy is all three).
:::

:::q[mid] Should the gateway validate JWTs or call the auth service for every request?
Validate JWTs locally with cached public keys: no network hop, scales with the gateway. Calling the auth service per request (opaque tokens, introspection) gives instant revocation but adds latency and a hard dependency; cache introspection results briefly if you need it.
:::

:::q[senior] Design rate limiting at the gateway for 200k requests per second across 30 gateway nodes.
Two tiers: a local token bucket per node for coarse limits (divide the global limit by node count, adjusted as nodes scale), and a shared Redis-based limiter for precise per-tenant quotas, called asynchronously or with batched increments to keep latency low. Fail open on Redis errors for normal traffic. Return 429 with `Retry-After`. Shard Redis by tenant key with hash tags. Monitor rejected rates per tenant.
:::

:::q[senior] Mobile clients make 12 calls to render the home screen. How do you fix it, and where does the logic live?
A BFF for mobile that aggregates the 12 calls server-side (in parallel, with per-call timeouts and partial results), owned by the mobile team. Or GraphQL as the BFF layer. Not in the shared gateway. Cache the parts that are not user-specific. This cuts round trips over high-latency mobile networks.
:::

:::q[senior] The gateway's p99 doubles whenever one downstream service is slow. Why and how do you fix it?
Shared resources: connection pools or worker threads fill with slow requests to that upstream, starving the rest. Fix with per-upstream bulkheads (separate pools and limits), tight per-route timeouts, circuit breakers that fail fast when the upstream is unhealthy, and an event-loop proxy that does not dedicate a thread per in-flight request.
:::
