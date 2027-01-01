# Testing Spring services

Senior engineers are expected to have opinions on **what** to test at which level, how to keep the suite fast, and how to test the hard parts: database behaviour, concurrency, messaging and contracts between services.

## The shape of a good suite

| Level | Tool | Tests | Speed |
|---|---|---|---|
| Unit | JUnit (6 with Boot 4), AssertJ, Mockito (sparingly) | Domain logic, strategies, mappers; no Spring context | Milliseconds |
| Slice | `@WebMvcTest`, `@DataJpaTest`, `@JsonTest` | One layer with only its beans (controller + validation + error mapping; repository + real DB) | Seconds |
| Integration | `@SpringBootTest` + **Testcontainers** | Real Postgres, Kafka, Redis in containers; full wiring | Seconds to tens of seconds |
| Contract | Spring Cloud Contract, Pact | Provider and consumer agree on API and message shapes | Fast |
| End to end | A few smoke tests against a deployed environment | Critical user journeys only | Slow, flaky: keep few |

Principles: test behaviour, not implementation; prefer real dependencies over mocks for infrastructure (an H2 database does not behave like Postgres: locking, JSONB, isolation differ); mock only what you do not own and cannot run (third-party APIs: use WireMock).

## Testcontainers with Spring Boot

```java
@SpringBootTest
@Testcontainers
class OrderFlowIT {
    @Container @ServiceConnection
    static PostgreSQLContainer pg = new PostgreSQLContainer("postgres:18");
    @Container @ServiceConnection
    static KafkaContainer kafka = new KafkaContainer("apache/kafka:4.2.0");

    @Autowired OrderService orders;
    @Autowired OrderRepository repo;

    @Test
    void placingAnOrderStoresItAndPublishesAnEvent() {
        var id = orders.place(new PlaceOrder("c1", List.of(new Line("sku-1", 2))));
        assertThat(repo.findById(id)).get().extracting(Order::status).isEqualTo(Status.PENDING);
        // assert the outbox row or consume the topic with a test consumer and Awaitility
    }
}
```

The snippet uses Testcontainers 2 (Boot 4), where each container class lives in its module package, such as `org.testcontainers.postgresql`. In version 1 the Postgres class was generic (`PostgreSQLContainer<?>`). Pin the image to the version you run in production.

`@ServiceConnection` (Boot 3.1+) wires container URLs into the application automatically. Reuse containers across test classes (singleton containers or the reuse feature) to keep the suite fast.

## Testing the hard parts

| Concern | Approach |
|---|---|
| **Time** | Inject a `Clock` (or `InstantSource`); never call `Instant.now()` in domain code |
| **Concurrency** | Start N threads on a `CountDownLatch`, run the operation, assert invariants (no double booking, balance never negative); repeat many times. See the LLD tests ([movie booking](#lld-movie-booking)) |
| **Transactions and locking** | Integration tests on the real database: two transactions with explicit ordering to prove optimistic lock failures or `SKIP LOCKED` behaviour |
| **Async and messaging** | Awaitility (`await().atMost(5, SECONDS).untilAsserted(...)`), never `Thread.sleep`; test idempotency by delivering the same event twice |
| **Retries and timeouts** | WireMock with delays and fault injection; assert retry counts and circuit breaker state |
| **Query counts (N+1)** | datasource-proxy or Hibernate statistics: assert the number of SQL statements for an endpoint |
| **Security** | `@WithMockUser`, `jwt()` request post-processor in `MockMvc`; test both allowed and forbidden paths, including object-level checks |
| **Database migrations** | Run Flyway/Liquibase migrations in integration tests against the real engine; test backward compatibility for zero-downtime deploys |

## Keeping tests fast and reliable

- Context caching: tests with the same configuration share one Spring context. Every `@MockitoBean` (`@MockBean` before, removed in Boot 4) or property change creates a new context; standardise a few base configurations.
- Parallel execution in JUnit for unit tests; integration tests with isolated data (unique ids per test) rather than cleaning tables.
- Quarantine and fix flaky tests; a flaky suite trains people to ignore failures.
- Mutation testing (PIT) occasionally to find assertions that check nothing.

## Questions

:::q[mid] Why use Testcontainers instead of H2 for repository tests?
H2 differs from Postgres in SQL dialect, locking, isolation, JSON types, indexes and constraint behaviour, so tests can pass on H2 and fail in production (or the reverse). Testcontainers runs the real engine version, so queries, migrations and concurrency behave as in production, at the cost of a few seconds of startup.
:::

:::q[mid] When are mocks harmful?
When they replace things you own (repositories, your own services), tests end up asserting the implementation (which methods were called) rather than behaviour, and break on every refactor while missing real integration bugs. Mock at the boundary of systems you do not control, and prefer fakes (in-memory implementations) for your own ports.
:::

:::q[senior] How would you test that an order is never double-charged under retries and concurrency?
Integration test with real Postgres and a WireMock payment provider: fire the same request with the same idempotency key from several threads simultaneously, plus a retry after a simulated timeout (WireMock delays the first response). Assert exactly one charge call was made to the provider (WireMock verify), one payment row exists, and all callers received the same result. Repeat in a loop to shake out races.
:::

:::q[senior] Your integration suite takes 25 minutes. How do you cut it?
Measure first (slowest classes). Typical wins: reduce the number of distinct Spring contexts (consolidate mock beans and properties), reuse Testcontainers across classes, move logic tests down to unit or slice tests, run test classes in parallel with isolated data, replace sleeps with Awaitility, and split the pipeline so slow suites run in parallel jobs. Keep a fast pre-merge subset and run the full suite on merge.
:::
