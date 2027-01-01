# Spring Boot internals

Spring Boot is Spring plus opinions: auto-configuration, starters, externalised configuration, an embedded server and production features (Actuator). Interviewers ask how auto-configuration decides what to create, how configuration is resolved, how startup and shutdown work, and what changed in Boot 3 and 4.

## Auto-configuration

```mermaid
flowchart LR
  A["@SpringBootApplication"] --> B["@EnableAutoConfiguration"]
  B --> C["Read META-INF/spring/...AutoConfiguration.imports from every jar"]
  C --> D{"@Conditional checks"}
  D -->|class on classpath, bean missing, property set| E[Create beans]
  D -->|condition fails| F[Skip]
```

- `@SpringBootApplication` = `@Configuration` + `@EnableAutoConfiguration` + `@ComponentScan` (from the package of the main class downwards).
- Each auto-configuration class is guarded by conditions: `@ConditionalOnClass` (the library is present), `@ConditionalOnMissingBean` (**you have not defined your own**), `@ConditionalOnProperty`, `@ConditionalOnWebApplication`.
- **Your beans win:** define a `DataSource` or `JsonMapper` bean (`ObjectMapper` in Boot 3) and the auto-configured one backs off. That is the extension model.
- Debug with `--debug` (condition evaluation report) or the Actuator `conditions` endpoint.
- **Starters** are dependency bundles (`spring-boot-starter-webmvc`, called `spring-boot-starter-web` before Boot 4) that bring libraries; the libraries' presence triggers the auto-configuration.

## Externalised configuration

Precedence, highest first (simplified): command-line arguments → `SPRING_APPLICATION_JSON` → OS environment variables → profile-specific files (`application-prod.yml`) → `application.yml` → `@PropertySource` → defaults. Environment variables map via relaxed binding (`SPRING_DATASOURCE_URL` → `spring.datasource.url`).

- Prefer **`@ConfigurationProperties`** (typed, validated with `@Validated`, immutable with records) over scattered `@Value`.
- Secrets come from the platform (Kubernetes secrets, Vault, cloud secret managers via `spring.config.import`), never from the jar.
- Profiles for environment differences; keep them few.

## Startup sequence

1. `SpringApplication.run` creates the `Environment` (property sources, profiles).
2. Creates the `ApplicationContext` (servlet or reactive based on the classpath).
3. Loads bean definitions (component scan + auto-configuration), runs post-processors.
4. Instantiates singletons; starts the embedded server (Tomcat by default, Jetty or Netty for WebFlux).
5. Runs `ApplicationRunner`/`CommandLineRunner` beans; publishes `ApplicationReadyEvent`; readiness state becomes `ACCEPTING_TRAFFIC`.

Faster startup: fewer auto-configurations (exclude unused), lazy initialisation for dev, **CDS** (`-XX:SharedArchiveFile`, supported by Boot), the JDK AOT cache, or **GraalVM native images** with Spring AOT (fast start, lower memory, longer builds, reflection limits).

## Production features

| Feature | Detail |
|---|---|
| **Actuator** | `/actuator/health` (with liveness and readiness groups for Kubernetes probes), `/metrics`, `/prometheus`, `/loggers` (change levels at runtime), `/info`, `/threaddump`, `/heapdump`. Expose only what you need, on a management port |
| **Micrometer** | Metrics facade (Prometheus, Datadog); **Micrometer Tracing** with OpenTelemetry for distributed traces; observation API for both |
| **Graceful shutdown** | `server.shutdown=graceful` (the default since Boot 3.4) + `spring.lifecycle.timeout-per-shutdown-phase`; stops accepting requests, finishes in-flight ones. Pair with a Kubernetes `preStop` delay ([Kubernetes](#k8s-workloads)) |
| **Virtual threads** | `spring.threads.virtual.enabled=true` (Boot 3.2+, Java 21+): Tomcat and `@Async` use virtual threads |
| **Docker images** | `bootBuildImage` (Buildpacks) or layered jars for better layer caching |

## Version landscape

- **Boot 3.x** (Spring Framework 6): Java 17 baseline, `javax.*` → `jakarta.*`, observability with Micrometer, native image support, `RestClient` (3.2), virtual threads support.
- **Boot 4.0** (Spring Framework 7, late 2025): Java 17 baseline with first-class Java 25 support, Jakarta EE 11, JSpecify null-safety annotations, built-in API versioning, HTTP service clients (declarative interfaces) improvements, and modularised auto-configuration jars. From 2.x you need the Jakarta migration first.
- **Boot 4.2** (Spring Framework 7.1, November 2026) is the current line: AMQP 1.0 support, opt-in OpenTelemetry naming for metrics, faster startup of executable jars. It deprecates `RestTemplate` in favour of `RestClient`.
- Open source support for **3.5 ended in June 2026**, so "we are still on Boot 3" is now a migration question.

What breaks when moving from 3.5 to 4:

| Change | Detail |
|---|---|
| Jackson 3 | Packages move from `com.fasterxml.jackson` to `tools.jackson` (annotations stay). `spring-boot-jackson2` is a temporary fallback |
| Starters renamed | `-web` → `-webmvc`, `-oauth2-client` → `-security-oauth2-client`, `-aop` → `-aspectj`. `spring-boot-starter-classic` brings everything back while you migrate |
| Tests | `@MockBean` and `@SpyBean` are gone (use `@MockitoBean`, `@MockitoSpyBean`). `@SpringBootTest` no longer configures MockMvc, so add `@AutoConfigureMockMvc` |
| Undertow | Removed, because it does not support Servlet 6.1 |

## Quick check

:::q[mid] How do you override an auto-configured bean?
Define your own bean of the same type; auto-configurations use `@ConditionalOnMissingBean`, so theirs is skipped. For finer changes, use the provided customiser beans (`JsonMapperBuilderCustomizer`, which was `Jackson2ObjectMapperBuilderCustomizer` in Boot 3, or `WebMvcConfigurer`) or properties, which keep the rest of the defaults.
:::

:::q[mid] The app works locally but uses the wrong database URL in Kubernetes. How do you debug?
Check property precedence: an environment variable (`SPRING_DATASOURCE_URL`) or a profile-specific file may override `application.yml`. Use the Actuator `env` endpoint (with sanitisation) or log the active profiles and property sources at startup. Ensure the right profile is active (`SPRING_PROFILES_ACTIVE`).
:::

:::q[senior] Startup takes 90 s and Kubernetes keeps killing the pods. What do you do?
Short term: a startup probe with a generous threshold so liveness does not kill booting pods. Then measure: `ApplicationStartup` with `BufferingApplicationStartup` and the Actuator `startup` endpoint to find slow beans (eager cache warming, remote calls in `@PostConstruct`, huge component scans, Hibernate schema validation). Fix: move remote calls out of startup or make them async, exclude unused auto-configurations, enable CDS or the AOT cache, consider native images for small services.
:::

:::q[senior] How would you move 20 services from Spring Boot 3.5 to 4?
Get every service to the latest 3.5 first and clear its deprecation warnings, since most of what 4 removes is deprecated there. Upgrade shared libraries and the company starter next, because they block everyone else. Then pilot one low-risk service, using `spring-boot-starter-classic` and the Jackson 2 module to split the change into small steps. Automate the repetitive edits (OpenRewrite recipes), and watch JSON output closely: Jackson 3 changes some defaults, so compare responses with contract tests. Roll out by canary, then remove the fallback modules.
:::

:::q[senior] How would you build a company-wide starter for logging, tracing and security defaults?
An auto-configuration module with `@AutoConfiguration` classes listed in `AutoConfiguration.imports`, guarded by `@ConditionalOnClass` and `@ConditionalOnMissingBean` so services can override, typed `@ConfigurationProperties` with a company prefix, and a starter POM that pulls the module plus libraries. Version it with a BOM, test with `ApplicationContextRunner`, and document the properties.
:::
