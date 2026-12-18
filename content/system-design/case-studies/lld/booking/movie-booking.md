# Movie ticket booking (BookMyShow)

The core of every booking LLD is one question: **two users click the same seat at the same moment; who gets it, and how do you prove nobody is double-booked?** Everything else (cities, theatres, screens) is plain modelling. Spend your time on the hold, confirm and expiry flow.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Entities in scope? | City → Theatre → Screen → Show → Seats; Movie |
| Seat selection? | User picks specific seats; all or none |
| Payment? | External gateway, slow and can fail or time out |
| Hold time? | Seats held for a TTL (say 10 minutes) while the user pays |
| Pricing? | By seat tier per show |
| Out of scope | Search, recommendations, cancellations (follow-up) |

## Model

```mermaid
classDiagram
  class BookingService {
    +hold(showId, userId, seats) Optional~Hold~
    +confirm(holdId) Optional~Booking~
  }
  class Show {
    +String id
    -Map status
    -Map heldBy
    +ReentrantLock lock
  }
  class Hold {
    +String id
    +Set seatIds
    +long expiresAt
  }
  class Booking
  class PaymentGateway {
    <<interface>>
    +charge(user, amount, key) boolean
  }
  BookingService "1" o-- "many" Show
  BookingService --> PaymentGateway
  BookingService ..> Hold
  BookingService ..> Booking
```

```java
enum SeatStatus { AVAILABLE, HELD, BOOKED }
record Seat(String id, String tier) {}
record Hold(String id, String showId, String userId, Set<String> seatIds, long expiresAtMillis) {}
record Booking(String id, String showId, String userId, Set<String> seatIds, long amount) {}

interface Clock { long millis(); }
interface PaymentGateway { boolean charge(String userId, long amount, String idempotencyKey); }
```

## Seat states and the flow

```mermaid
stateDiagram-v2
  [*] --> AVAILABLE
  AVAILABLE --> HELD: hold, all seats free
  HELD --> AVAILABLE: TTL expired
  HELD --> BOOKED: paid and hold still valid
  BOOKED --> AVAILABLE: cancellation (follow-up)
```

```mermaid
sequenceDiagram
  participant U as User
  participant S as BookingService
  participant P as PaymentGateway
  U->>S: hold(show, seats)
  S->>S: lock show, check all AVAILABLE, mark HELD
  S-->>U: hold id, expires in 10 min
  U->>S: confirm(hold id)
  S->>P: charge(amount, key = hold id)
  P-->>S: ok
  S->>S: lock show, re-check hold, mark BOOKED
  S-->>U: booking
```

## Concurrency design

- **Lock granularity is the show.** A multi-seat hold must be atomic across seats, so one lock per seat would need ordered acquisition; one lock per show is simpler and shows never contend with each other. Popular-show contention is real but the critical section is microseconds.
- **Never call the payment gateway while holding the lock.** It is slow and remote. Charge outside, then re-lock and re-verify that the hold is still ours.
- **Expiry is lazy.** Expired holds are released whenever the show lock is taken, so no background thread is needed for correctness (a sweeper can still run for tidiness).
- **The hold id is the idempotency key** for payment, so a retried confirm does not charge twice.

```java
/** All seat state for one show lives behind one lock: multi-seat holds are all-or-nothing,
 *  and shows never contend with each other. */
static final class Show {
    final String id; final Map<String, Seat> seats = new LinkedHashMap<>(); final Map<String, Long> priceByTier;
    private final Map<String, SeatStatus> status = new HashMap<>();
    private final Map<String, String> heldBy = new HashMap<>();          // seatId -> holdId
    final ReentrantLock lock = new ReentrantLock();
    Show(String id, List<Seat> seatList, Map<String, Long> priceByTier) {
        this.id = id; this.priceByTier = priceByTier;
        for (Seat s : seatList) { seats.put(s.id(), s); status.put(s.id(), SeatStatus.AVAILABLE); }
    }
}
```

```java
static final class BookingService {
    private final Map<String, Show> shows = new ConcurrentHashMap<>();
    private final Map<String, Hold> holds = new ConcurrentHashMap<>();
    private final Clock clock; private final PaymentGateway payments; private final long holdTtlMillis;
    private final AtomicInteger seq = new AtomicInteger();

    BookingService(Clock clock, PaymentGateway payments, long holdTtlMillis) {
        this.clock = clock; this.payments = payments; this.holdTtlMillis = holdTtlMillis;
    }
    void addShow(Show s) { shows.put(s.id, s); }

    /** Hold all requested seats or none. */
    Optional<Hold> hold(String showId, String userId, Set<String> seatIds) {
        Show show = shows.get(showId);
        show.lock.lock();
        try {
            releaseExpired(show);
            for (String sid : seatIds)
                if (show.status.get(sid) != SeatStatus.AVAILABLE) return Optional.empty();
            Hold h = new Hold("H" + seq.incrementAndGet(), showId, userId, Set.copyOf(seatIds), clock.millis() + holdTtlMillis);
            for (String sid : seatIds) { show.status.put(sid, SeatStatus.HELD); show.heldBy.put(sid, h.id()); }
            holds.put(h.id(), h);
            return Optional.of(h);
        } finally { show.lock.unlock(); }
    }

    /** Charge outside the lock (slow, remote), then confirm only if the hold is still ours. */
    Optional<Booking> confirm(String holdId) {
        Hold h = holds.get(holdId);
        if (h == null || clock.millis() > h.expiresAtMillis()) return Optional.empty();
        Show show = shows.get(h.showId());
        long amount = h.seatIds().stream().mapToLong(s -> show.priceByTier.get(show.seats.get(s).tier())).sum();
        if (!payments.charge(h.userId(), amount, holdId)) return Optional.empty();   // hold id = idempotency key
        show.lock.lock();
        try {
            boolean stillOurs = h.seatIds().stream().allMatch(s -> holdId.equals(show.heldBy.get(s)));
            if (!stillOurs || clock.millis() > h.expiresAtMillis()) {
                // In production: refund via the payment gateway, keyed by the hold id.
                return Optional.empty();
            }
            for (String s : h.seatIds()) { show.status.put(s, SeatStatus.BOOKED); show.heldBy.remove(s); }
            holds.remove(holdId);
            return Optional.of(new Booking("B" + seq.incrementAndGet(), show.id, h.userId(), h.seatIds(), amount));
        } finally { show.lock.unlock(); }
    }

    private void releaseExpired(Show show) {                   // lazy expiry, called under the show lock
        long now = clock.millis();
        show.heldBy.entrySet().removeIf(e -> {
            Hold h = holds.get(e.getValue());
            if (h != null && now <= h.expiresAtMillis()) return false;
            show.status.put(e.getKey(), SeatStatus.AVAILABLE);
            return true;
        });
    }
    SeatStatus status(String showId, String seatId) {
        Show s = shows.get(showId); s.lock.lock();
        try { releaseExpired(s); return s.status.get(seatId); } finally { s.lock.unlock(); }
    }
}
```

:::warn The race people miss
Hold expires at 10:00:00. Payment succeeds at 10:00:01. Another user grabbed the seat at 10:00:00.5. The re-check under the lock catches this, and the money must be **refunded** (keyed by the hold id). Say this before the interviewer asks.
:::

## From LLD to a real system

| In-memory piece | Production version |
|---|---|
| Show lock | `SELECT ... FOR UPDATE` on the show's seat rows, or conditional `UPDATE seat SET status='HELD', hold_id=? WHERE id IN (...) AND status='AVAILABLE'` and check the row count |
| Hold TTL | `expires_at` column, or Redis `SET seat:show:id hold NX PX 600000` for hot shows |
| Lazy expiry | Same, plus a sweeper job; the conditional update treats expired holds as free |
| Payment re-check | Payment callback → transaction that verifies hold id and expiry, else refund |

See [Distributed transactions](#fund-distributed-txn) for the saga view of hold → pay → confirm.

## Follow-up questions

:::q[mid] Why not use optimistic locking per seat instead of a show lock?
You can: a version column per seat and `UPDATE ... WHERE version = ?` for every seat in one transaction; if any row count is 0, roll back. It scales better for huge venues. The cost is more retries under contention on hot shows and more complex code. For an LLD round, the show lock is clearer; mention optimistic as the scale-out path.
:::

:::q[mid] How do you test that no seat is ever double-booked?
Many threads holding overlapping seat sets on one show through a latch; afterwards assert each seat has at most one booking and that successful holds are pairwise disjoint. Inject a fake clock to test expiry deterministically, and a payment fake that sleeps to widen the race window.
:::

:::q[senior] A blockbuster opens booking at 10 AM: 2 million users, 300 seats per show. What changes?
The bottleneck is the hot rows, not the app. Put a **virtual waiting room** (queue with tokens) in front so only a bounded number of users can attempt holds per show; hold seats in Redis with `SET NX PX` (single-threaded, very fast) and persist bookings asynchronously but durably; serve the seat map from a cache with short TTL and accept that it is stale (the hold is the source of truth). Rate-limit per user.
:::

:::q[senior] Payment succeeded but your service crashed before marking BOOKED. What happens?
Use a payment record keyed by hold id in state `CHARGED_PENDING_CONFIRM` written before or with the charge (outbox). A reconciler scans pending records: if the hold is still valid, confirm; if not, refund. The gateway's idempotency key ensures retries never double-charge. This is a saga with a compensating refund.
:::

:::q[senior] How would you support "best available N seats together"?
Per row, keep available seats as a sorted structure and scan for a contiguous run of N, scoring by distance from the screen centre. Do the search and hold under the same show lock so the chosen block cannot be taken between search and hold.
:::

:::note Tested
Source: `code/lld/MovieBookingDemo.java`. Tests cover all-or-nothing holds, pricing by tier, expiry with a fake clock, confirm after expiry rejected, and 50 users on 16 threads racing for overlapping seat pairs, proving no seat is held twice.
:::
