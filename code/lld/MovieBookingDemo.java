import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.locks.ReentrantLock;

public class MovieBookingDemo {

    // ==== model
    enum SeatStatus { AVAILABLE, HELD, BOOKED }
    record Seat(String id, String tier) {}
    record Hold(String id, String showId, String userId, Set<String> seatIds, long expiresAtMillis) {}
    record Booking(String id, String showId, String userId, Set<String> seatIds, long amount) {}

    interface Clock { long millis(); }
    interface PaymentGateway { boolean charge(String userId, long amount, String idempotencyKey); }
    // ==== show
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
    // ==== service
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
    // ==== end

    public static void main(String[] args) throws Exception {
        long[] now = {0};
        Clock clock = () -> now[0];
        PaymentGateway ok = (u, amt, key) -> true;
        BookingService svc = new BookingService(clock, ok, 5 * 60_000);
        List<Seat> seats = new ArrayList<>();
        for (int i = 1; i <= 10; i++) seats.add(new Seat("A" + i, i <= 5 ? "GOLD" : "SILVER"));
        svc.addShow(new Show("S1", seats, Map.of("GOLD", 300_00L, "SILVER", 200_00L)));

        Hold h1 = svc.hold("S1", "u1", Set.of("A1", "A2")).orElseThrow();
        check(svc.hold("S1", "u2", Set.of("A2", "A3")).isEmpty(), "overlapping hold rejected, all or nothing");
        check(svc.status("S1", "A3") == SeatStatus.AVAILABLE, "A3 untouched by failed hold");
        Booking b = svc.confirm(h1.id()).orElseThrow();
        check(b.amount() == 600_00 && svc.status("S1", "A1") == SeatStatus.BOOKED, "booked and priced");

        Hold h2 = svc.hold("S1", "u2", Set.of("A3")).orElseThrow();
        now[0] += 6 * 60_000;                                      // hold expires
        check(svc.confirm(h2.id()).isEmpty(), "expired hold cannot be confirmed");
        check(svc.status("S1", "A3") == SeatStatus.AVAILABLE, "expired seat released");

        // 50 users race for overlapping pairs of seats: every seat ends up with at most one holder
        ExecutorService pool = Executors.newFixedThreadPool(16);
        List<Callable<Optional<Hold>>> tasks = new ArrayList<>();
        for (int i = 0; i < 50; i++) {
            int k = 3 + (i % 7);                                   // pairs among A3..A10
            String u = "racer" + i;
            tasks.add(() -> svc.hold("S1", u, Set.of("A" + k, "A" + (k + 1))));
        }
        Map<String, Integer> holders = new HashMap<>();
        for (Future<Optional<Hold>> f : pool.invokeAll(tasks))
            f.get().ifPresent(h -> h.seatIds().forEach(s -> holders.merge(s, 1, Integer::sum)));
        pool.shutdown();
        check(holders.values().stream().allMatch(c -> c == 1), "no seat held twice: " + holders);
        System.out.println("Movie booking: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
