# Notification service (LLD)

The LLD version of "design a notification service" focuses on clean extension points (channels, providers, templates), correct retry semantics (transient vs permanent errors, backoff with jitter), idempotency, and user preferences. The distributed version (queues, fan-out, rate limits) is an HLD case study later in the plan.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Channels? | Email, SMS, push; new ones added without touching the core |
| Who calls it? | Other services, with a template name, parameters and channels |
| Preferences? | Users can opt out per channel; critical messages (OTP, security alerts) bypass opt-out |
| Localisation? | Template per locale with fallback to English |
| Reliability? | Retries for transient provider errors; no retries for permanent ones; no duplicates when callers retry |
| Out of scope | Scheduling, digests, rate limiting per user (follow-ups) |

## Model

```mermaid
classDiagram
  class NotificationService {
    +notify(Request) List~Outcome~
    -deliver(Message) Outcome
  }
  class Sender {
    <<interface>>
    +send(Message)
  }
  class TemplateStore {
    +render(name, locale, params) String
  }
  class RetryPolicy {
    +maxAttempts
    +delay(attempt) long
  }
  class Request
  class Message
  NotificationService --> Sender : one per channel
  NotificationService --> TemplateStore
  NotificationService --> RetryPolicy
  NotificationService ..> Request
  NotificationService ..> Message
```

```java
enum Channel { EMAIL, SMS, PUSH }
enum Priority { CRITICAL, NORMAL, LOW }                 // CRITICAL: OTP, security; LOW: marketing
record User(String id, Map<Channel, String> addresses, Set<Channel> optedOut, String locale) {}
record Request(String idempotencyKey, String userId, String template, Map<String, String> params,
               Set<Channel> channels, Priority priority) {}
record Message(String requestKey, Channel channel, String to, String body, Priority priority) {}
enum Status { SENT, SKIPPED_OPT_OUT, SKIPPED_NO_ADDRESS, FAILED_PERMANENT, RETRY_EXHAUSTED, DUPLICATE }
record Outcome(Channel channel, Status status, int attempts) {}

/** Provider adapter (SES, Twilio, FCM...). Throws TransientException for retryable errors. */
interface Sender { void send(Message m) throws TransientException, PermanentException; }
static final class TransientException extends Exception { private static final long serialVersionUID = 1L; TransientException(String m) { super(m); } }
static final class PermanentException extends Exception { private static final long serialVersionUID = 1L; PermanentException(String m) { super(m); } }
```

## Templates

```java
static final class TemplateStore {
    private final Map<String, String> templates = new ConcurrentHashMap<>();   // key: name + ":" + locale
    void put(String name, String locale, String body) { templates.put(name + ":" + locale, body); }
    String render(String name, String locale, Map<String, String> params) {
        String body = templates.getOrDefault(name + ":" + locale, templates.get(name + ":en"));
        if (body == null) throw new IllegalArgumentException("no template " + name);
        for (var e : params.entrySet()) body = body.replace("{{" + e.getKey() + "}}", e.getValue());
        return body;
    }
}
```

## Retry policy

Exponential backoff with **full jitter** (`random(0, min(cap, base × 2^attempt))`) prevents thousands of clients retrying in lockstep after a provider outage. The sleeper is injected so tests do not wait.

```java
/** Exponential backoff with full jitter; the sleeper is injectable so tests run instantly. */
record RetryPolicy(int maxAttempts, long baseMillis, long capMillis) {
    long delay(int attempt, Random rnd) {
        long exp = Math.min(capMillis, baseMillis << Math.min(attempt, 20));
        return (long) (rnd.nextDouble() * exp);
    }
}
interface Sleeper { void sleep(long millis) throws InterruptedException; }
```

## Service

```java
static final class NotificationService {
    private final Map<String, User> users; private final TemplateStore templates;
    private final Map<Channel, Sender> senders; private final RetryPolicy retry; private final Sleeper sleeper;
    private final Set<String> seen = ConcurrentHashMap.newKeySet();     // in production: a unique key in a DB/Redis with TTL
    private final Random rnd = new Random(7);

    NotificationService(Map<String, User> users, TemplateStore t, Map<Channel, Sender> senders, RetryPolicy r, Sleeper s) {
        this.users = users; this.templates = t; this.senders = senders; this.retry = r; this.sleeper = s;
    }

    List<Outcome> notify(Request req) throws InterruptedException {
        if (!seen.add(req.idempotencyKey())) return List.of(new Outcome(null, Status.DUPLICATE, 0));
        User u = users.get(req.userId());
        String body = templates.render(req.template(), u.locale(), req.params());
        List<Outcome> out = new ArrayList<>();
        for (Channel ch : req.channels()) {
            if (u.optedOut().contains(ch) && req.priority() != Priority.CRITICAL) { out.add(new Outcome(ch, Status.SKIPPED_OPT_OUT, 0)); continue; }
            String to = u.addresses().get(ch);
            if (to == null) { out.add(new Outcome(ch, Status.SKIPPED_NO_ADDRESS, 0)); continue; }
            out.add(deliver(new Message(req.idempotencyKey(), ch, to, body, req.priority())));
        }
        return out;
    }

    private Outcome deliver(Message m) throws InterruptedException {
        Sender s = senders.get(m.channel());
        for (int attempt = 1; ; attempt++) {
            try { s.send(m); return new Outcome(m.channel(), Status.SENT, attempt); }
            catch (PermanentException e) { return new Outcome(m.channel(), Status.FAILED_PERMANENT, attempt); }   // bad number: do not retry
            catch (TransientException e) {
                if (attempt == retry.maxAttempts()) return new Outcome(m.channel(), Status.RETRY_EXHAUSTED, attempt);  // → DLQ
                sleeper.sleep(retry.delay(attempt, rnd));
            }
        }
    }
}
```

```mermaid
flowchart TD
  R[Request] --> D{Idempotency key seen?}
  D -->|yes| DUP[Return DUPLICATE]
  D -->|no| T[Render template in user's locale]
  T --> C{For each channel}
  C --> O{Opted out and not CRITICAL?}
  O -->|yes| SK[SKIPPED_OPT_OUT]
  O -->|no| A{Address known?}
  A -->|no| NA[SKIPPED_NO_ADDRESS]
  A -->|yes| S[Send via channel sender]
  S -->|ok| OK[SENT]
  S -->|permanent error| PF[FAILED_PERMANENT]
  S -->|transient error| B{Attempts left?}
  B -->|yes| W[Backoff with jitter] --> S
  B -->|no| DLQ[RETRY_EXHAUSTED: to dead letter queue]
```

## Design choices to say out loud

- **Transient vs permanent** is the provider adapter's job: HTTP 429/503 or timeouts are transient; "invalid number" or a hard bounce is permanent and should also update the user's address status.
- **Idempotency** belongs at the entry point: the caller's key is recorded before sending. In production that is a unique key in a database or `SET NX` with TTL in Redis. Providers also accept idempotency keys; pass ours through.
- **Synchronous retries block the caller.** This LLD keeps them inline for clarity; production puts each message on a queue per channel and priority, and retries via delayed re-queue. That is the HLD.
- **Fallback channel** (push failed → SMS) is a policy object per notification type, not hard-coded.

## Follow-up questions

:::q[mid] How would you add WhatsApp as a channel?
Add `WHATSAPP` to the enum, write a `Sender` adapter for the provider, register it in the channel map, and add templates. The service code does not change (Open/Closed). If channels become dynamic configuration, replace the enum with a registry keyed by string.
:::

:::q[mid] How do you test retry logic without waiting?
Inject the sleeper (or a clock/scheduler) and a fake sender that fails a set number of times. Assert attempts, outcome and the delays requested, as the tests here do.
:::

:::q[senior] A provider has an outage for 20 minutes. What should the system do?
A circuit breaker per provider opens after an error threshold so we stop hammering it; messages go to a fallback provider for that channel if configured (second SMS vendor), else stay queued with retries that respect message TTL (an OTP older than 5 minutes is useless, drop it; a receipt email can wait). Alert on queue age, not just error rate.
:::

:::q[senior] Marketing wants to send 50 million push notifications in an hour without hurting OTP latency.
Separate queues (and worker pools) per priority so bulk traffic cannot starve critical traffic; rate limit bulk sends to provider quotas; batch API calls (FCM supports batching); pre-render per locale segment instead of per user; and track per-campaign progress so it can be paused. Covered in depth in the HLD case study.
:::

:::note Tested
Source: `code/lld/NotificationDemo.java`. Tests cover retry then success, opt-out bypass for CRITICAL, missing address, localised and fallback templates, jittered backoff bounds, idempotent duplicate requests, permanent errors not retried, and retry exhaustion.
:::
