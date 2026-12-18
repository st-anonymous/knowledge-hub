# Revision: Java and Spring

## Java

| Topic | Remember |
|---|---|
| [Core](#java-core-page) | equals/hashCode contract, immutability, String pool, checked vs unchecked exceptions, generics erasure |
| [Modern Java](#java-modern-page) | Records, sealed types plus pattern matching for switch, text blocks, virtual threads (Java 21) |
| [HashMap and ConcurrentHashMap](#java-hashmap) | Buckets turn into trees at 8 entries (with capacity ≥ 64); resize doubles; CHM uses CAS plus per-bin locks, no global lock; iterators are weakly consistent |
| [Memory model](#java-jmm) | happens-before via locks, volatile, thread start/join, final fields; volatile gives visibility and ordering, not atomicity of compound actions |
| [Executors](#java-executors-page) | Bounded queues and a rejection policy; size CPU pools ≈ cores, I/O pools larger or virtual threads; CompletableFuture with an explicit executor |
| [JVM](#java-jvm-page) | Class loading, heap vs metaspace vs stacks, JIT tiers, escape analysis |
| [GC](#java-gc-page) | G1 default (region-based, pause target); ZGC for low pause; diagnose with GC logs and allocation rate, not guesswork |

Virtual threads: great for blocking I/O at high concurrency; pinning happened inside `synchronized` before JDK 24 (JEP 491 removed most of it); do not pool them; limit downstream concurrency with semaphores.

## Spring

| Topic | Remember |
|---|---|
| [DI and the container](#spring-di-page) | Bean lifecycle, scopes, constructor injection, proxies (JDK vs CGLIB) |
| [Spring Boot](#spring-boot-page) | Auto-configuration with conditions, starters, externalised config order, Actuator |
| [Web MVC](#spring-mvc-page) | DispatcherServlet flow, filters vs interceptors vs advice, validation, error handling |
| [Transactions](#spring-tx-page) | Proxy-based, so self-invocation skips them; propagation REQUIRED vs REQUIRES_NEW; rollback only on unchecked by default |
| [JPA](#spring-jpa-page) | Persistence context and dirty checking; N+1 fixed with fetch joins or entity graphs; optimistic locking with `@Version` |
| [Security](#spring-security-page) | Filter chain, JWT resource server, method security, CSRF vs CORS |
| [Microservices](#spring-micro-page) | Sagas plus outbox; timeouts, retries with jitter, circuit breakers, bulkheads |
| [Testing](#spring-testing-page) | Slice tests, Testcontainers for real dependencies, test concurrency and retries explicitly |

## The three questions that come up most

1. **"`@Transactional` is not working."** Self-invocation, a private or non-public method, a checked exception, or the wrong transaction manager.
2. **"The service is slow under load."** Thread pool or connection pool exhaustion, N+1 queries, missing timeouts on downstream calls, GC pauses. Show how you would see each one in metrics.
3. **"How do you make this API idempotent?"** An idempotency key stored with the result in the same transaction as the side effect, a unique constraint, and returning the stored result on repeat.
