import java.math.BigDecimal;
import java.math.RoundingMode;
import java.time.Duration;
import java.time.Instant;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;

public class ParkingLotDemo {

    // ---------- enums and value types ----------
    enum VehicleType { MOTORCYCLE, CAR, ELECTRIC_CAR, TRUCK }
    enum SpotType { SMALL, COMPACT, EV, LARGE }
    enum TicketStatus { ACTIVE, PAID }
    enum PaymentMethod { CASH, CARD }

    record Vehicle(String plate, VehicleType type) {}
    record Receipt(String ticketId, BigDecimal amount, Duration parked) {}

    static final class SpotFit {
        private static final Map<VehicleType, List<SpotType>> ALLOWED = Map.of(
            VehicleType.MOTORCYCLE,   List.of(SpotType.SMALL, SpotType.COMPACT, SpotType.LARGE),
            VehicleType.CAR,          List.of(SpotType.COMPACT, SpotType.LARGE),
            VehicleType.ELECTRIC_CAR, List.of(SpotType.EV, SpotType.COMPACT, SpotType.LARGE),
            VehicleType.TRUCK,        List.of(SpotType.LARGE));
        static List<SpotType> allowed(VehicleType t) { return ALLOWED.get(t); }
    }

    // ---------- spot and floor ----------
    static final class ParkingSpot {
        final String id; final SpotType type; final int floor;
        private Vehicle vehicle;                      // guarded by the floor's free-queue handoff
        ParkingSpot(String id, SpotType type, int floor) { this.id = id; this.type = type; this.floor = floor; }
        void assign(Vehicle v) { this.vehicle = v; }
        void clear() { this.vehicle = null; }
        @Override public String toString() { return id; }
    }

    interface SpotListener { void onFreeCountChanged(int floor, SpotType type, int free); }

    static final class ParkingFloor {
        final int number;
        private final Map<SpotType, ConcurrentLinkedDeque<ParkingSpot>> free = new EnumMap<>(SpotType.class);
        private final Map<SpotType, AtomicInteger> freeCount = new EnumMap<>(SpotType.class);
        private final List<SpotListener> listeners = new CopyOnWriteArrayList<>();

        ParkingFloor(int number, Map<SpotType, Integer> layout) {
            this.number = number;
            for (SpotType t : SpotType.values()) {
                free.put(t, new ConcurrentLinkedDeque<>());
                freeCount.put(t, new AtomicInteger());
            }
            layout.forEach((type, count) -> {
                for (int i = 1; i <= count; i++) {
                    free.get(type).add(new ParkingSpot(type.name().charAt(0) + "-" + number + "-" + i, type, number));
                }
                freeCount.get(type).set(count);
            });
        }

        /** Atomic: two gates can never receive the same spot. */
        Optional<ParkingSpot> takeSpot(SpotType t) {
            ParkingSpot s = free.get(t).pollFirst();
            if (s != null) notifyChange(t, freeCount.get(t).decrementAndGet());
            return Optional.ofNullable(s);
        }

        void release(ParkingSpot s) {
            s.clear();
            free.get(s.type).addFirst(s);                 // reuse nearest spot first
            notifyChange(s.type, freeCount.get(s.type).incrementAndGet());
        }

        int freeCount(SpotType t) { return freeCount.get(t).get(); }
        void subscribe(SpotListener l) { listeners.add(l); }
        private void notifyChange(SpotType t, int n) { listeners.forEach(l -> l.onFreeCountChanged(number, t, n)); }
    }

    // ---------- ticket ----------
    static final class Ticket {
        final String id; final Vehicle vehicle; final ParkingSpot spot; final Instant entry;
        private TicketStatus status = TicketStatus.ACTIVE;
        Ticket(String id, Vehicle v, ParkingSpot s, Instant entry) { this.id = id; this.vehicle = v; this.spot = s; this.entry = entry; }
        void markPaid() { status = TicketStatus.PAID; }
    }

    // ---------- strategies ----------
    interface SpotAllocationStrategy { Optional<ParkingSpot> allocate(Vehicle v, List<ParkingFloor> floors); }

    static final class LowestFloorFirst implements SpotAllocationStrategy {
        public Optional<ParkingSpot> allocate(Vehicle v, List<ParkingFloor> floors) {
            for (SpotType t : SpotFit.allowed(v.type()))
                for (ParkingFloor f : floors) {
                    Optional<ParkingSpot> s = f.takeSpot(t);
                    if (s.isPresent()) return s;
                }
            return Optional.empty();
        }
    }

    interface PricingStrategy { BigDecimal price(Ticket t, Instant exit); }

    static final class HourlyPricing implements PricingStrategy {
        private final Map<VehicleType, BigDecimal> ratePerHour;
        HourlyPricing(Map<VehicleType, BigDecimal> ratePerHour) { this.ratePerHour = ratePerHour; }
        public BigDecimal price(Ticket t, Instant exit) {
            long minutes = Math.max(1, Duration.between(t.entry, exit).toMinutes());
            long hours = (minutes + 59) / 60;                      // every started hour
            return ratePerHour.get(t.vehicle.type()).multiply(BigDecimal.valueOf(hours)).setScale(2, RoundingMode.HALF_UP);
        }
    }

    interface PaymentProcessor { boolean pay(BigDecimal amount); }

    // ---------- facade ----------
    static final class ParkingLot {
        private final List<ParkingFloor> floors;
        private final SpotAllocationStrategy allocation;
        private final PricingStrategy pricing;
        private final Map<PaymentMethod, PaymentProcessor> payments;
        private final Map<String, Ticket> activeTickets = new ConcurrentHashMap<>();
        private final AtomicInteger seq = new AtomicInteger();

        ParkingLot(List<ParkingFloor> floors, SpotAllocationStrategy a, PricingStrategy p, Map<PaymentMethod, PaymentProcessor> pay) {
            this.floors = floors; this.allocation = a; this.pricing = p; this.payments = pay;
        }

        Optional<Ticket> park(Vehicle v, Instant now) {
            return allocation.allocate(v, floors).map(spot -> {
                spot.assign(v);
                Ticket t = new Ticket("T" + seq.incrementAndGet(), v, spot, now);
                activeTickets.put(t.id, t);
                return t;
            });
        }

        Receipt exit(String ticketId, PaymentMethod method, Instant now) {
            Ticket t = activeTickets.remove(ticketId);        // atomic claim: a second exit with the same ticket fails here
            if (t == null) throw new IllegalArgumentException("Unknown or already closed ticket " + ticketId);
            BigDecimal amount = pricing.price(t, now);
            if (!payments.get(method).pay(amount)) {
                activeTickets.put(ticketId, t);                    // give the ticket back so the driver can retry
                throw new IllegalStateException("Payment declined");
            }
            t.markPaid();
            floors.get(t.spot.floor).release(t.spot);          // floors are indexed by floor number
            return new Receipt(t.id, amount, Duration.between(t.entry, now));
        }
    }

    // ---------- demo ----------
    public static void main(String[] args) throws Exception {
        List<ParkingFloor> floors = List.of(
            new ParkingFloor(0, Map.of(SpotType.SMALL, 2, SpotType.COMPACT, 3, SpotType.EV, 1, SpotType.LARGE, 1)),
            new ParkingFloor(1, Map.of(SpotType.COMPACT, 4, SpotType.LARGE, 2)));
        floors.get(0).subscribe((f, t, n) -> { if (n == 0) System.out.println("Board: floor " + f + " has no " + t + " spots"); });

        PaymentProcessor alwaysOk = amount -> true;
        ParkingLot lot = new ParkingLot(floors, new LowestFloorFirst(),
            new HourlyPricing(Map.of(VehicleType.MOTORCYCLE, new BigDecimal("10"), VehicleType.CAR, new BigDecimal("40"),
                                     VehicleType.ELECTRIC_CAR, new BigDecimal("50"), VehicleType.TRUCK, new BigDecimal("100"))),
            Map.of(PaymentMethod.CASH, alwaysOk, PaymentMethod.CARD, alwaysOk));

        Instant t0 = Instant.parse("2026-12-15T09:00:00Z");
        Ticket car = lot.park(new Vehicle("KA01AB1234", VehicleType.CAR), t0).orElseThrow();
        System.out.println("Car parked at " + car.spot);
        Receipt r = lot.exit(car.id, PaymentMethod.CARD, t0.plus(Duration.ofMinutes(130)));
        System.out.println("Paid " + r.amount() + " for " + r.parked().toMinutes() + " min");

        // 20 cars race for 7 car-capable spots from 4 gates: no spot may be given twice
        ExecutorService gates = Executors.newFixedThreadPool(4);
        List<Future<Optional<Ticket>>> results = new ArrayList<>();
        for (int i = 0; i < 20; i++) {
            String plate = "CAR" + i;
            results.add(gates.submit(() -> lot.park(new Vehicle(plate, VehicleType.CAR), t0)));
        }
        Set<String> spots = new HashSet<>(); int parked = 0;
        for (var f : results) { var t = f.get(); if (t.isPresent()) { parked++; spots.add(t.get().spot.id); } }
        gates.shutdown();
        System.out.println("Parked " + parked + ", distinct spots " + spots.size());
        if (parked != spots.size() || parked != 10) throw new AssertionError("double allocation or wrong count");
    }
}
