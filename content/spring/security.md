# Spring Security

Spring Security questions check whether you understand the **filter chain**, how a request becomes an authenticated principal, how to secure a stateless API with JWTs (as an OAuth 2 resource server), method-level authorisation, and common vulnerabilities (CSRF, CORS, broken object-level authorisation). Concepts: [Security basics](#fund-security-basics).

## The filter chain

```mermaid
flowchart LR
  R[Request] --> DFP[DelegatingFilterProxy]
  DFP --> FCP[FilterChainProxy: picks a SecurityFilterChain by path]
  FCP --> CORS[CorsFilter]
  CORS --> CSRF[CsrfFilter]
  CSRF --> AUTH[Authentication filter: BearerTokenAuthenticationFilter, form login, ...]
  AUTH --> CTX[SecurityContextHolder: Authentication stored per request]
  CTX --> EX[ExceptionTranslationFilter: 401 or 403]
  EX --> AZ[AuthorizationFilter: URL rules]
  AZ --> APP[DispatcherServlet and controllers]
```

- Spring Security is a set of **servlet filters** in front of MVC. Multiple `SecurityFilterChain` beans can match different paths (`/api/**` stateless JWT, `/admin/**` session login).
- An **authentication filter** extracts credentials, an `AuthenticationManager` (with `AuthenticationProvider`s) validates them, and the resulting `Authentication` (principal + authorities) goes into the `SecurityContextHolder` (thread-local by default).
- `ExceptionTranslationFilter` turns `AuthenticationException` into **401** and `AccessDeniedException` into **403**.

## A stateless API as an OAuth 2 resource server

```java
@Configuration
@EnableMethodSecurity
class SecurityConfig {
    @Bean
    SecurityFilterChain api(HttpSecurity http) throws Exception {
        return http
            .securityMatcher("/api/**")
            .csrf(csrf -> csrf.disable())                       // no cookies, bearer tokens only
            .sessionManagement(s -> s.sessionCreationPolicy(SessionCreationPolicy.STATELESS))
            .authorizeHttpRequests(a -> a
                .requestMatchers(HttpMethod.GET, "/api/products/**").permitAll()
                .requestMatchers("/api/admin/**").hasRole("ADMIN")
                .anyRequest().authenticated())
            .oauth2ResourceServer(o -> o.jwt(Customizer.withDefaults()))   // validates JWT via issuer's JWKS
            .build();
    }
}
```

With `spring.security.oauth2.resourceserver.jwt.issuer-uri` set, Spring fetches and caches the issuer's public keys and validates signature, expiry, issuer and (if configured) audience. Map scopes or roles claims to authorities with a `JwtAuthenticationConverter`.

## Method security and object-level authorisation

```java
@PreAuthorize("hasAuthority('SCOPE_orders:read') and @orderAccess.canRead(authentication, #orderId)")
public OrderDto get(UUID orderId) { ... }
```

URL rules check **who** may call an endpoint; most real breaches are **broken object-level authorisation** (user A reads order B by changing an id). Check ownership in the service or query (`where id = ? and tenant_id = ?`), not only at the URL.

## CSRF and CORS

| | What it is | When it matters |
|---|---|---|
| **CSRF** | A malicious site makes the browser send a request **with the user's cookies** | Cookie-based sessions: keep CSRF protection on (token or SameSite cookies). Pure bearer-token APIs can disable it |
| **CORS** | Browser rule: scripts may call another origin only if that origin allows it | Configure allowed origins, methods and headers explicitly; never `*` with credentials |

## Passwords and secrets

`BCryptPasswordEncoder` or Argon2 via `DelegatingPasswordEncoder` (stores the algorithm id with the hash, so you can upgrade). Never log tokens. Rotate signing keys (JWKS with key ids).

## Service to service

mTLS through a mesh, or OAuth 2 client credentials (`spring-boot-starter-security-oauth2-client`, without `security-` before Boot 4, with a token cache) so each service has its own identity and scopes. Propagating the end user's token downstream is fine for user context, but do not let internal services trust headers that external clients could set.

## Quick check

:::q[mid] 401 vs 403?
401 Unauthorized means not authenticated (missing or invalid credentials); the client should authenticate. 403 Forbidden means authenticated but not allowed. Spring returns them from the ExceptionTranslationFilter based on the exception type.
:::

:::q[mid] Why do Spring Security context values disappear in @Async methods?
`SecurityContextHolder` uses a `ThreadLocal`; a new thread has no context. Use `DelegatingSecurityContextExecutor` (or `DelegatingSecurityContextAsyncTaskExecutor`), the `MODE_INHERITABLETHREADLOCAL` strategy (not safe with pools), or pass the needed identity explicitly. With virtual threads and structured concurrency, scoped values are the future direction.
:::

:::q[senior] JWTs can't be revoked before expiry. How do you handle a stolen token or a fired employee?
Short access token lifetimes (5–15 minutes) with refresh tokens that can be revoked server-side; on revocation, refreshing fails and the access token dies quickly. For immediate revocation, check a small deny list of token ids (`jti`) or a per-user "tokens issued before T are invalid" timestamp at the gateway, cached in Redis. Or use opaque tokens with introspection for high-risk APIs.
:::

:::q[senior] Review this: user id comes from a request header set by the gateway. Risks?
If any path reaches the service without passing the gateway (internal network, misrouted ingress, another service), an attacker can set the header and impersonate anyone. Mitigate: services validate a signed token (JWT) themselves, or the gateway strips client-supplied identity headers and the network enforces that only the gateway can reach the service (mTLS with identity checks, network policies).
:::
