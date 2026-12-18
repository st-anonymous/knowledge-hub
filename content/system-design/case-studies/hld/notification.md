# Notification system

The HLD version of the [notification service LLD](#lld-notification): accept notification requests from many services, deliver through email, SMS and push at high volume, respect preferences and rate limits, and guarantee that critical messages (OTP, security alerts) are fast even while a 50M-recipient marketing campaign runs.

## 1. Requirements

| Functional | Non-functional |
|---|---|
| API for services: send to a user (or segment) via channels, using templates | OTP and transactional: p99 < 5 s to provider |
| User preferences and opt-outs per channel and category; quiet hours | No duplicates for the same request; at-least-once to providers with dedupe |
| Bulk campaigns to segments | Bulk: 50M messages in an hour without hurting transactional traffic |
| Delivery status tracking (sent, delivered, opened, bounced) | Provider outages tolerated with failover |

## 2. Estimates

- Transactional: 2k/s average, 20k/s peak. Campaigns: 50M/hour ≈ 14k/s sustained during a run.
- Status events from providers (webhooks) are a multiple of sends.
- Storage: notification log 100M/day × 500 bytes ≈ 50 GB/day; keep 90 days hot.

## 3. Design

```mermaid
flowchart LR
  S[Services] --> API[Notification API: validate, idempotency]
  API --> PQ[Kafka topics by priority: critical, normal, bulk]
  CAMP[Campaign service] -->|segment expansion in batches| PQ
  PQ --> ORCH[Orchestrator: preferences, quiet hours, rate limits, templates]
  ORCH --> CQ[Per-channel queues]
  CQ --> EW[Email workers] --> SES[Email providers]
  CQ --> SW[SMS workers] --> TW[SMS providers]
  CQ --> PW[Push workers] --> FCM[APNs / FCM]
  SES -.webhooks.-> ST[Status service] --> LOG[(Notification log)]
  PREF[(Preferences)] --> ORCH
  TPL[(Templates)] --> ORCH
```

## 4. Deep dives

### Priority isolation

Separate topics and **separate worker pools** per priority and channel, so bulk traffic can never queue in front of an OTP. Critical consumers are over-provisioned; bulk consumers are rate-limited to provider quotas and can be paused per campaign.

### Idempotency and dedupe

- Callers supply an idempotency key; the API stores it (unique constraint or Redis `SET NX` with TTL) and returns the existing notification id on retries.
- Workers may process a message twice after a crash: record "sent" per (notification id, channel) before acking Kafka, and pass the id as the provider's idempotency key where supported. Accept that a crash between provider call and recording can rarely duplicate (at-least-once).

### Preferences, quiet hours and frequency caps

The orchestrator checks the user's channel opt-outs by **category** (security alerts cannot be disabled; marketing can), applies quiet hours in the user's timezone (delay non-critical sends), and enforces frequency caps per user per category (Redis counters, see [rate limiter](#hld-rate-limiter)). Cache preferences with short TTL; invalidate on change.

### Provider failover and retries

Per-provider circuit breakers; a secondary SMS and email provider for failover; retries with backoff and jitter for transient errors; dead-letter queue after max attempts; message TTL (an OTP older than its validity is dropped, not retried). Track provider health and cost to route traffic.

### Campaigns

Segment expansion streams user ids from the warehouse or user DB in batches, writing to the bulk topic at a controlled rate; templates rendered per locale once and personalised per user; progress tracked per campaign (sent, failed, remaining) so it can be paused and resumed; unsubscribe links mandatory (and honoured within hours).

### Status tracking

Providers call webhooks (delivered, bounced, complained, opened); a status service validates signatures, updates the notification log, and feeds suppression lists (hard bounces, spam complaints) back into the orchestrator. Analytics go to ClickHouse.

## 5. Failures and wrap-up

| Failure | Handling |
|---|---|
| Provider outage | Breaker opens, failover provider, queue holds messages within TTL |
| Kafka lag on bulk | Fine; bulk is not latency-sensitive; critical topics monitored separately |
| Preference service down | Fail closed for marketing (do not send), fail open for critical security messages |
| Duplicate request storm from a buggy caller | Idempotency keys and per-caller rate limits |

## Follow-up questions

:::q[mid] Why not let each service call email and SMS providers directly?
Duplicated logic for templates, preferences, opt-outs, retries and failover; no global rate limits or frequency caps; no single audit log; provider credentials everywhere; and inconsistent user experience. A central service owns these concerns once.
:::

:::q[senior] How do you guarantee an OTP arrives quickly even during a 50M campaign?
Isolation all the way down: a separate Kafka topic and consumer group for critical messages, dedicated worker pools and connection pools, dedicated provider accounts or sender ids (so provider-side throttling of bulk does not affect OTP), separate rate-limit budgets, and alerts on critical queue age. Bulk pauses automatically if critical latency rises.
:::

:::q[senior] A user should get at most 3 marketing notifications per day across all channels. Where and how do you enforce it?
In the orchestrator, after preference checks and before channel routing: an atomic counter per user per day in Redis (`INCR` with expiry or a Lua check-and-increment) keyed by category. Campaign messages beyond the cap are dropped or deferred, and the decision is logged. Because multiple orchestrator instances run concurrently, the atomic shared counter (not local counting) is needed.
:::
