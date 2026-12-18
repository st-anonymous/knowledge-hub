# Observability

At senior level you are expected to say how you'd know the system is healthy, how you'd find the cause when it isn't, and how alerts map to user impact. Mention it in every HLD wrap-up.

## Three signals

| Signal | Answers | Strengths | Costs |
|---|---|---|---|
| Metrics | Is something wrong? How much? | Cheap, aggregatable, good for alerts and dashboards | Low cardinality only; no per-request detail |
| Logs | What exactly happened? | Full detail per event | Volume and cost; hard to correlate without IDs |
| Traces | Where did the time go across services? | Shows the request path and latency breakdown | Sampling needed; instrumentation effort |

**OpenTelemetry** is the standard for instrumenting all three, with vendor-neutral exporters. Propagate a trace context (`traceparent` header) across HTTP calls and message headers so a request can be followed through queues.

## What to measure

- **RED for services:** Rate, Errors, Duration (as percentiles).
- **USE for resources:** Utilisation, Saturation, Errors (CPU, memory, disk, connection pools, thread pools).
- **Golden signals (Google SRE):** latency, traffic, errors, saturation.
- **Business metrics:** orders per minute, payment success rate. Often the first sign of trouble.
- **Async systems:** consumer lag, queue depth, age of oldest message, DLQ rate.

## Cardinality

Metrics are stored per unique label combination. Labels like `user_id` or `request_id` explode the series count and the bill. Keep metric labels bounded (endpoint, status class, region); put high-cardinality detail in logs and traces.

## Alerting that works

- **Alert on symptoms users feel** (SLO burn), not on every cause (CPU 80%).
- **Error budget burn-rate alerts:** page when the budget burns fast (e.g. 2% of a 30-day budget in 1 hour), ticket when it burns slowly. Multi-window burn rates cut false alarms.
- Every page needs a runbook and must be actionable; noisy alerts get ignored.

## Logging practice

- Structured (JSON) logs with trace id, request id, user or tenant id (if allowed), and service version.
- Log levels used consistently; sample high-volume debug logs.
- Never log secrets, tokens or personal data in clear text.

## Debugging a production incident, in order

1. Check dashboards for the blast radius: which endpoints, regions, customers; when it started.
2. Correlate with changes: deploys, config, feature flags, traffic spikes, dependency incidents.
3. Mitigate first (roll back, shift traffic, shed load), investigate second.
4. Use traces to find the slow or failing hop; logs for the specific error.
5. Postmortem: timeline, root cause, contributing factors, action items. Blameless.

## Quick check

:::q[mid] Why shouldn't you put user_id as a label on a request-latency metric?
Each distinct label value creates a new time series. Millions of users means millions of series, which overloads the metrics backend and its cost. Use bounded labels on metrics and put per-user detail in logs or traces, which are designed for high-cardinality data.
:::

:::q[senior] p99 latency doubled after a deploy but averages look fine. How do you investigate?
Compare latency by version (canary vs baseline) and by endpoint to localise it; look at traces of slow requests to find which span grew (a new DB query, an extra downstream call, lock contention, GC pauses). Check saturation signals: connection pool wait time, thread pool queue, GC pause metrics. Roll back if user impact is significant, then reproduce with a load test.
:::
