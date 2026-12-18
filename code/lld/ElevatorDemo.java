import java.util.*;

public class ElevatorDemo {

    // ==== model
    enum Direction { UP, DOWN, IDLE }
    enum DoorState { OPEN, CLOSED }

    /** Hall call: pressed on a floor, with a direction. Car call: pressed inside a car (direction implied). */
    record HallCall(int floor, Direction dir) {}
    // ==== car
    /** One elevator car. Keeps separate stop sets above and below; serves in its current direction first (LOOK). */
    static final class Car {
        final int id; int floor; Direction dir = Direction.IDLE; DoorState door = DoorState.CLOSED;
        private final TreeSet<Integer> upStops = new TreeSet<>(), downStops = new TreeSet<>();
        Car(int id, int floor) { this.id = id; this.floor = floor; }

        void addStop(int f) {
            if (f > floor) upStops.add(f);
            else if (f < floor) downStops.add(f);
            else door = DoorState.OPEN;                          // already here
            if (dir == Direction.IDLE && f != floor) dir = f > floor ? Direction.UP : Direction.DOWN;
        }

        boolean hasWork() { return !upStops.isEmpty() || !downStops.isEmpty(); }

        /** Advance one tick: close doors, move one floor, open doors on a stop, reverse when nothing ahead. */
        void step() {
            door = DoorState.CLOSED;
            if (dir == Direction.UP && upStops.isEmpty()) dir = downStops.isEmpty() ? Direction.IDLE : Direction.DOWN;
            if (dir == Direction.DOWN && downStops.isEmpty()) dir = upStops.isEmpty() ? Direction.IDLE : Direction.UP;
            if (dir == Direction.IDLE) return;
            floor += dir == Direction.UP ? 1 : -1;
            TreeSet<Integer> ahead = dir == Direction.UP ? upStops : downStops;
            if (ahead.remove(floor)) door = DoorState.OPEN;
        }

        /** Cost to serve a hall call: distance, plus a penalty if the call is behind us or opposite our travel. */
        int cost(HallCall c) {
            int d = Math.abs(c.floor() - floor);
            if (dir == Direction.IDLE) return d;
            boolean ahead = dir == Direction.UP ? c.floor() >= floor : c.floor() <= floor;
            if (ahead && c.dir() == dir) return d;
            return d + 2 * farthestStopDistance();               // must finish the current sweep first
        }
        private int farthestStopDistance() {
            int far = floor;
            if (!upStops.isEmpty()) far = Math.max(far, upStops.last());
            if (!downStops.isEmpty()) far = Math.min(far, downStops.first());
            return Math.abs(far - floor) + 1;
        }
    }
    // ==== dispatcher
    /** Strategy: which car takes a hall call. Swappable (nearest car, zoning, destination dispatch). */
    interface DispatchStrategy { Car choose(List<Car> cars, HallCall call); }

    static final class LowestCostDispatch implements DispatchStrategy {
        public Car choose(List<Car> cars, HallCall call) {
            return cars.stream().min(Comparator.comparingInt((Car c) -> c.cost(call)).thenComparingInt(c -> c.id)).orElseThrow();
        }
    }
    // ==== controller
    /** Single-threaded event loop: requests are queued and applied between ticks, so no locks on car state. */
    static final class ElevatorController {
        final List<Car> cars = new ArrayList<>();
        private final DispatchStrategy strategy;
        private final int minFloor, maxFloor;
        private final ArrayDeque<Runnable> inbox = new ArrayDeque<>();

        ElevatorController(int nCars, int minFloor, int maxFloor, DispatchStrategy strategy) {
            this.minFloor = minFloor; this.maxFloor = maxFloor; this.strategy = strategy;
            for (int i = 0; i < nCars; i++) cars.add(new Car(i, minFloor));
        }
        void hallCall(int floor, Direction dir) {
            validate(floor);
            inbox.add(() -> strategy.choose(cars, new HallCall(floor, dir)).addStop(floor));
        }
        void carCall(int carId, int floor) { validate(floor); inbox.add(() -> cars.get(carId).addStop(floor)); }
        void tick() { while (!inbox.isEmpty()) inbox.poll().run(); cars.forEach(Car::step); }
        private void validate(int f) { if (f < minFloor || f > maxFloor) throw new IllegalArgumentException("no floor " + f); }
    }
    // ==== end

    public static void main(String[] args) {
        // Single car: LOOK order. At floor 0 going up to 5, calls at 3 and 1 (below after passing) -> serves 3, 5, then 1
        Car car = new Car(0, 0);
        car.addStop(5); car.addStop(3);
        List<Integer> opened = new ArrayList<>();
        for (int t = 0; t < 20 && (car.hasWork() || car.door == DoorState.OPEN); t++) {
            car.step();
            if (car.floor == 4 && opened.size() == 1) car.addStop(1);       // pressed while passing 4
            if (car.door == DoorState.OPEN) opened.add(car.floor);
        }
        check(opened.equals(List.of(3, 5, 1)), "LOOK order " + opened);

        // Dispatch: car 0 idle at 0, car 1 idle at 9. Call at 8 goes to car 1.
        ElevatorController ctl = new ElevatorController(2, 0, 10, new LowestCostDispatch());
        ctl.cars.get(1).floor = 9;
        ctl.hallCall(8, Direction.DOWN);
        ctl.tick();
        check(ctl.cars.get(1).floor == 8 && ctl.cars.get(1).door == DoorState.OPEN, "nearest car dispatched");

        // A car moving up away from the call is penalised versus an idle car further away
        ElevatorController c2 = new ElevatorController(2, 0, 20, new LowestCostDispatch());
        c2.cars.get(0).floor = 5; c2.cars.get(0).addStop(15);                // busy going up
        c2.cars.get(1).floor = 0;                                             // idle at lobby
        HallCall down3 = new HallCall(3, Direction.DOWN);
        check(new LowestCostDispatch().choose(c2.cars, down3).id == 1, "idle car preferred over car heading away");

        try { ctl.hallCall(42, Direction.UP); check(false, "should reject"); } catch (IllegalArgumentException expected) {}
        System.out.println("Elevator: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
