# Spring MVC and REST

Interview questions here mix framework mechanics (how a request flows through `DispatcherServlet`, where filters and interceptors run) with API design judgement (status codes, errors, idempotency, pagination, versioning) and production behaviour (thread pools, timeouts, clients).

## Request flow

```mermaid
flowchart LR
  R[HTTP request] --> T[Tomcat connector thread]
  T --> F[Servlet filters: security, CORS, logging, tracing]
  F --> D[DispatcherServlet]
  D --> HM[HandlerMapping: find controller method]
  HM --> I[HandlerInterceptors preHandle]
  I --> HA[HandlerAdapter: argument resolvers, validation]
  HA --> C[Controller]
  C --> MC[HttpMessageConverter: Jackson]
  MC --> RESP[Response]
  C -.exception.-> EH["@ControllerAdvice exception handlers"]
```

| Hook | Sees | Use for |
|---|---|---|
| Servlet **Filter** | Raw request and response, before Spring MVC | Security (Spring Security is a filter chain), CORS, request ids, compression |
| **HandlerInterceptor** | The chosen handler | Per-route concerns: auditing, tenant resolution, timing |
| **`@ControllerAdvice`** | Exceptions and bodies | Central error mapping, response wrapping |
| AOP | Bean method calls | Cross-cutting service logic (transactions, metrics) |

## Threading model

Spring MVC is **thread-per-request**: a Tomcat worker thread (default max 200) runs the whole request. Blocking I/O holds the thread. Options when you need more concurrency:
- **Virtual threads** (`spring.threads.virtual.enabled=true`): keep the blocking style, scale to thousands of concurrent requests; limit downstream concurrency with pools or semaphores.
- **WebFlux** (reactive, event loop on Netty): high concurrency with few threads, but every library in the path must be non-blocking, and debugging is harder. With virtual threads, WebFlux is mostly worth it for streaming and backpressure-heavy workloads.

## API design that seniors defend

| Topic | Guidance |
|---|---|
| Status codes | 200/201 (with `Location`)/204; 400 validation; 401 unauthenticated vs 403 forbidden; 404; 409 conflict (version or state); 422 for semantic errors if your team uses it; 429; 503 with `Retry-After` |
| Errors | One format everywhere: **RFC 9457 Problem Details** (`ProblemDetail` in Spring 6), with a stable machine-readable `type`/code and a trace id |
| Validation | `@Valid` on request DTOs (Jakarta Bean Validation), records as DTOs, never expose JPA entities directly |
| **Idempotency** | PUT and DELETE are idempotent by definition; for POST that creates money movements or orders, accept an `Idempotency-Key` header and store the result keyed by it |
| Concurrency control | `ETag` + `If-Match` for optimistic updates (412 on mismatch) |
| Pagination | Cursor (keyset) based for large or changing collections; offset only for small admin lists |
| Versioning | URI (`/v2/...`) or header/media type; add fields compatibly, never change meaning; Spring Framework 7 adds first-class API versioning |
| Long operations | 202 Accepted + status resource, or webhooks |

```java
@RestControllerAdvice
class ApiErrors {
    @ExceptionHandler(OrderNotFound.class)
    ProblemDetail notFound(OrderNotFound e) {
        ProblemDetail p = ProblemDetail.forStatusAndDetail(HttpStatus.NOT_FOUND, e.getMessage());
        p.setType(URI.create("https://errors.example.com/order-not-found"));
        return p;
    }
    @ExceptionHandler(MethodArgumentNotValidException.class)
    ProblemDetail invalid(MethodArgumentNotValidException e) {
        ProblemDetail p = ProblemDetail.forStatus(HttpStatus.BAD_REQUEST);
        p.setProperty("errors", e.getFieldErrors().stream()
            .map(f -> Map.of("field", f.getField(), "message", String.valueOf(f.getDefaultMessage()))).toList());
        return p;
    }
}
```

## Calling other services

| Client | Notes |
|---|---|
| **`RestClient`** (Spring 6.1+) | Fluent synchronous client; the default choice for new blocking code |
| HTTP interface clients (`@HttpExchange`) | Declarative interface backed by RestClient or WebClient |
| `WebClient` | Reactive; also usable from blocking code |
| `RestTemplate` | Deprecated since Spring Framework 7.1 (Boot 4.2): migrate to `RestClient` |
| OpenFeign | Declarative, popular in Spring Cloud stacks |

Always configure **connect and read timeouts**, a bounded connection pool, retries only for idempotent calls with backoff, and a circuit breaker (Resilience4j). Propagate trace context automatically via Micrometer Tracing.

## Quick check

:::q[mid] Filter vs interceptor?
Filters are servlet-level, run for every request (including static resources and errors) before Spring MVC chooses a handler, and can wrap the request and response. Interceptors run inside MVC after the handler is chosen, so they know the controller method. Security and request-id logic go in filters; per-endpoint logic in interceptors.
:::

:::q[mid] How do you make a "create payment" POST safe to retry?
Require an `Idempotency-Key`. On first request, insert a record (key, request hash, status IN_PROGRESS) with a unique constraint, process, store the response. A retry with the same key returns the stored response (or 409 if still in progress, or 422 if the body differs). Keys expire after a retention window.
:::

:::q[senior] The service's Tomcat thread pool is exhausted during a downstream outage. Why and what do you change?
Each request blocks a thread waiting on the slow dependency (no or long timeouts), so all 200 threads are stuck and even healthy endpoints stop responding. Fix: strict timeouts, circuit breaker to fail fast while the dependency is down, bulkheads (separate pools or semaphores per dependency), fallbacks or cached responses, and load shedding. Virtual threads remove the thread limit but not the downstream overload, so the circuit breaker and concurrency limits are still needed.
:::
