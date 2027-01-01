# Microservice patterns with Spring

At SDE3 level, microservices questions are about judgement: where to draw service boundaries, how services communicate, how data consistency works without distributed transactions, and how to keep a system of many services resilient and observable. The Spring Cloud ecosystem provides the implementations.

## Should it be a microservice at all?

| Benefit | Cost |
|---|---|
| Independent deploys and scaling per team | Network calls instead of method calls: latency and partial failure |
| Fault isolation | Distributed data: no joins, no ACID across services |
| Technology freedom per service | Operational overhead: CI/CD, observability, on-call per service |

A **modular monolith** (clear modules with enforced boundaries, e.g. Spring Modulith) is often the right start; extract services where team autonomy or scaling truly needs it. Saying this is a senior signal.

## Boundaries

Draw boundaries around **business capabilities** (bounded contexts from DDD), each owning its data. Smells: services that must change together for every feature, chatty synchronous chains, shared databases.

## Communication

| Style | Use | Watch out for |
|---|---|---|
| Synchronous REST/gRPC | Queries needing an immediate answer | Latency chains, cascading failures; keep call depth shallow |
| Asynchronous events (Kafka) | State changes others react to; decoupling | Eventual consistency, ordering per key, idempotent consumers |
| Commands over a queue | Work requests to one owner | Retries, dead-letter handling |

## Data consistency: sagas and the outbox

```mermaid
sequenceDiagram
  participant O as Order service
  participant P as Payment service
  participant I as Inventory service
  O->>O: create order PENDING + outbox OrderCreated
  O-->>P: OrderCreated
  P->>P: charge, outbox PaymentSucceeded
  P-->>I: PaymentSucceeded
  I->>I: reserve stock fails, outbox StockFailed
  I-->>P: StockFailed
  P->>P: refund (compensation)
  I-->>O: StockFailed
  O->>O: mark order CANCELLED
```

- **Saga:** a sequence of local transactions with **compensating actions** for undo. **Choreography** (services react to events, as above) for simple flows; **orchestration** (a coordinator, e.g. a workflow engine such as Temporal or a state machine in the order service) when the flow has many steps and you need visibility.
- **Transactional outbox** makes "update my DB and publish an event" atomic. See [Spring transactions](#spring-tx-page).
- **Idempotent consumers:** store processed event ids, or make updates naturally idempotent.
- Design for **semantic locks** (status PENDING) and countermeasures for anomalies sagas allow (no isolation between steps).

## Resilience patterns (Resilience4j)

| Pattern | What it does |
|---|---|
| Timeout | Bound every remote call; the most important one |
| Retry with backoff and jitter | Only for idempotent operations; retry budget to avoid storms |
| Circuit breaker | Stop calling a failing dependency; fail fast; probe to recover |
| Bulkhead | Limit concurrent calls per dependency (semaphore or pool) |
| Rate limiter | Protect yourself or a downstream |
| Fallback | Cached data, defaults, or degraded feature |

Spring Framework 7 has the two simplest ones built in: `@Retryable` and `@ConcurrencyLimit`, switched on with `@EnableResilientMethods`. Use Resilience4j when you need circuit breakers, rate limiters or their metrics.

## Other building blocks

| Need | Spring / ecosystem option |
|---|---|
| Edge routing | Spring Cloud Gateway ([gateway](#gateway-page)) |
| Service discovery | Kubernetes Services (most common), or Eureka/Consul outside Kubernetes |
| Configuration | Kubernetes ConfigMaps/Secrets, Spring Cloud Config, or a config service |
| Declarative clients | HTTP interface clients, OpenFeign |
| Tracing and metrics | Micrometer Tracing + OpenTelemetry, Prometheus ([observability](#fund-observability)) |
| Messaging | Spring for Apache Kafka, Spring Cloud Stream |
| API contracts | OpenAPI, consumer-driven contracts (Spring Cloud Contract, Pact) |

## Questions

:::q[mid] Why should each service own its database?
So it can change its schema and scale independently, and so other services depend on its API rather than its tables. Shared databases couple deploys and allow hidden dependencies. Cross-service reads use APIs, events that build local read models, or a reporting store fed by CDC.
:::

:::q[senior] Choreography or orchestration for an order-payment-inventory-shipping flow?
With four or more steps, conditional branches, timeouts and compensations, orchestration: one place encodes the flow, state is visible and queryable, timeouts and retries are explicit. Choreography fits simple, stable flows where services react independently. A workflow engine (Temporal, Camunda) or a persistent state machine in the order service are both reasonable; mention that the orchestrator must itself be durable and idempotent.
:::

:::q[senior] Service A calls B, which calls C. C slows down and the whole system falls over. Explain and fix.
Threads and connections in A and B fill with calls waiting on C (no or long timeouts), retries multiply load on C, and the failure cascades upward. Fix: timeouts that shrink down the chain, circuit breakers around C, bulkheads so C's slowness only affects the features using it, retries only at one layer with budgets, fallbacks, and reducing synchronous depth (cache C's data in B, or switch to events).
:::

:::q[senior] How would you split a monolith safely?
Strangler fig: put a routing layer in front, extract one bounded context at a time behind the same API, move its data with CDC-based synchronisation until cutover, run both in parallel (shadow traffic, comparison), then switch reads and writes and remove the old code. Start with a context that has clear boundaries and real benefit, not the core everything depends on.
:::
