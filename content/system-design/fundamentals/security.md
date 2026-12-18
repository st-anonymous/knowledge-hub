# Security basics

Design interviews rarely go deep on security, but a senior candidate is expected to place authentication and authorization correctly, choose token formats deliberately, and mention data protection without being asked.

## Authentication vs authorization

- **Authentication (AuthN):** who are you? Passwords, SSO, MFA, mTLS between services.
- **Authorization (AuthZ):** what may you do? Roles (RBAC), attributes and policies (ABAC), relationship-based (ReBAC, as in Google Zanzibar) for "can this user see this document".

Authenticate at the edge (gateway), but **authorize in the service that owns the data**: only it knows whether user 42 owns order 99. Missing object-level checks (IDOR, "broken object level authorization") is the top API security risk in the OWASP API Top 10.

## OAuth 2 and OpenID Connect in one table

| Flow | Use for | Notes |
|---|---|---|
| Authorization code + PKCE | Web and mobile apps signing users in | The standard; PKCE protects public clients |
| Client credentials | Service-to-service calls | No user involved |
| Device code | TVs, CLIs | User approves on another device |
| Implicit, password grant | Nothing new | Deprecated in OAuth 2.1 |

**OIDC** adds an **ID token** (who the user is) on top of OAuth 2's **access token** (what the client may call).

## Sessions vs JWTs

| | Server-side session | JWT access token |
|---|---|---|
| Stored | Session id in cookie; data in Redis or DB | Signed claims carried by the client |
| Validation | Lookup per request | Verify signature locally (fast, no lookup) |
| Revocation | Delete the session | Hard: wait for expiry, or keep a denylist |
| Size | Small cookie | Larger header |
| Fits | Browser apps behind one backend | Distributed services, third-party APIs |

Common practice: short-lived JWT access tokens (5 to 15 minutes) plus a longer-lived refresh token that can be revoked. Verify `alg` explicitly (never accept `none`), check `exp`, `aud`, `iss`. Use asymmetric keys (RS256/ES256) with a JWKS endpoint so services verify without sharing a secret.

## Service-to-service

- **mTLS** (often via a service mesh) authenticates both sides and encrypts traffic.
- Propagate the end user's identity (a token or signed context) when the downstream service must authorize on the user's behalf.
- Secrets in a vault (HashiCorp Vault, cloud secret managers), rotated, never in code or images.

## Data protection

- TLS everywhere in transit; encryption at rest (disk or column level for sensitive fields).
- Hash passwords with a slow, salted algorithm (Argon2id, bcrypt, scrypt), never a fast hash.
- Tokenize or vault card data to stay out of PCI scope; minimise personal data and its retention.
- Audit logs for sensitive actions, written append-only.

## Abuse and edge protection

Rate limiting and quotas, WAF rules for injection and common attacks, bot detection, CAPTCHA on sensitive flows, and input validation at every trust boundary. Parameterised queries stop SQL injection; output encoding stops XSS.

## Quick check

:::q[mid] Where should authorization checks live in a microservice architecture?
Coarse checks (is the token valid, does the caller have the API scope) at the gateway; fine-grained checks (may this user read this order) in the service that owns the resource, because only it has the data to decide. Relying only on the gateway leads to object-level authorization bugs.
:::

:::q[senior] How do you revoke access for a user whose JWTs are valid for another hour?
Keep access tokens short-lived so the window is small, revoke the refresh token so no new access tokens are issued, and for urgent cases maintain a denylist of token ids (`jti`) or a per-user "tokens issued before" timestamp checked by services, cached in Redis. The trade-off is that you reintroduce a lookup, which JWTs were meant to avoid, so keep it to a fast cached check.
:::
