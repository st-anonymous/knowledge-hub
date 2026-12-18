import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;

public class NotificationDemo {

    // ==== model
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
    // ==== templates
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
    // ==== retry
    /** Exponential backoff with full jitter; the sleeper is injectable so tests run instantly. */
    record RetryPolicy(int maxAttempts, long baseMillis, long capMillis) {
        long delay(int attempt, Random rnd) {
            long exp = Math.min(capMillis, baseMillis << Math.min(attempt, 20));
            return (long) (rnd.nextDouble() * exp);
        }
    }
    interface Sleeper { void sleep(long millis) throws InterruptedException; }
    // ==== service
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
    // ==== end

    public static void main(String[] args) throws Exception {
        TemplateStore ts = new TemplateStore();
        ts.put("otp", "en", "Your code is {{code}}");
        ts.put("otp", "hi", "आपका कोड {{code}} है");
        Map<String, User> users = Map.of(
            "u1", new User("u1", Map.of(Channel.SMS, "+911234", Channel.EMAIL, "a@x.test"), Set.of(Channel.EMAIL), "hi"),
            "u2", new User("u2", Map.of(Channel.EMAIL, "b@x.test"), Set.of(), "fr"));
        List<Message> delivered = Collections.synchronizedList(new ArrayList<>());
        AtomicInteger smsCalls = new AtomicInteger();
        Sender sms = m -> { if (smsCalls.incrementAndGet() < 3) throw new TransientException("429"); delivered.add(m); };
        Sender email = m -> { if (m.to().startsWith("bad")) throw new PermanentException("bounced"); delivered.add(m); };
        Sender push = m -> { throw new TransientException("503"); };
        List<Long> sleeps = new ArrayList<>();
        NotificationService svc = new NotificationService(users, ts,
            Map.of(Channel.SMS, sms, Channel.EMAIL, email, Channel.PUSH, push), new RetryPolicy(4, 100, 5000), sleeps::add);

        List<Outcome> o = svc.notify(new Request("k1", "u1", "otp", Map.of("code", "9911"),
            new LinkedHashSet<>(List.of(Channel.SMS, Channel.EMAIL, Channel.PUSH)), Priority.CRITICAL));
        check(o.get(0).equals(new Outcome(Channel.SMS, Status.SENT, 3)), "SMS retried then sent " + o);
        check(o.get(1).status() == Status.SENT, "CRITICAL ignores opt-out");
        check(o.get(2).equals(new Outcome(Channel.PUSH, Status.SKIPPED_NO_ADDRESS, 0)), "no push token");
        check(delivered.get(0).body().equals("आपका कोड 9911 है"), "localised template");
        check(sleeps.size() == 2 && sleeps.stream().allMatch(d -> d >= 0 && d <= 5000), "backoff with jitter " + sleeps);

        check(svc.notify(new Request("k1", "u1", "otp", Map.of("code", "9911"), Set.of(Channel.SMS), Priority.CRITICAL))
            .get(0).status() == Status.DUPLICATE, "idempotency key dedupes retries from the caller");

        o = svc.notify(new Request("k2", "u1", "otp", Map.of("code", "1"), Set.of(Channel.EMAIL), Priority.LOW));
        check(o.get(0).status() == Status.SKIPPED_OPT_OUT, "opt-out respected for LOW");
        o = svc.notify(new Request("k3", "u2", "otp", Map.of("code", "2"), Set.of(Channel.EMAIL), Priority.NORMAL));
        check(o.get(0).status() == Status.SENT && delivered.get(delivered.size() - 1).body().equals("Your code is 2"), "fallback locale");

        Map<String, User> bad = Map.of("u3", new User("u3", Map.of(Channel.EMAIL, "bad@x.test", Channel.PUSH, "tok"), Set.of(), "en"));
        NotificationService svc2 = new NotificationService(bad, ts, Map.of(Channel.EMAIL, email, Channel.PUSH, push),
            new RetryPolicy(3, 100, 5000), ms -> {});
        o = svc2.notify(new Request("k4", "u3", "otp", Map.of("code", "3"), new LinkedHashSet<>(List.of(Channel.EMAIL, Channel.PUSH)), Priority.NORMAL));
        check(o.get(0).equals(new Outcome(Channel.EMAIL, Status.FAILED_PERMANENT, 1)), "permanent errors are not retried");
        check(o.get(1).equals(new Outcome(Channel.PUSH, Status.RETRY_EXHAUSTED, 3)), "transient errors retried to the limit");
        System.out.println("Notification: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
