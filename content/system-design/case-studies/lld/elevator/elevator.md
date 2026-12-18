# Elevator system

Elevator design tests state modelling, a scheduling strategy you can defend, and how you handle concurrent requests. Interviewers rarely expect an optimal algorithm; they expect a clear model, a sensible default (LOOK), and a dispatcher you can swap.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| How many cars and floors? | N cars, floors min to max (basements allowed) |
| Request types? | Hall calls (floor + direction) and car calls (destination from inside) |
| Goal of scheduling? | Minimise average wait; no starvation |
| Capacity and weight? | Out of scope at first; a follow-up |
| Emergency, maintenance, VIP modes? | Follow-ups |
| Real-time or simulation? | A tick-based simulation that maps to a real controller loop |

## Model

```mermaid
classDiagram
  class ElevatorController {
    -List~Car~ cars
    -DispatchStrategy strategy
    -Queue inbox
    +hallCall(floor, dir)
    +carCall(carId, floor)
    +tick()
  }
  class Car {
    +int floor
    +Direction dir
    +DoorState door
    -TreeSet upStops
    -TreeSet downStops
    +addStop(floor)
    +step()
    +cost(HallCall) int
  }
  class DispatchStrategy {
    <<interface>>
    +choose(cars, call) Car
  }
  class LowestCostDispatch
  ElevatorController "1" *-- "many" Car
  ElevatorController --> DispatchStrategy
  DispatchStrategy <|.. LowestCostDispatch
```

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> MovingUp: stop above
  Idle --> MovingDown: stop below
  MovingUp --> DoorsOpen: reached a stop
  MovingDown --> DoorsOpen: reached a stop
  DoorsOpen --> MovingUp: stops remain above (or only above)
  DoorsOpen --> MovingDown: stops remain below
  DoorsOpen --> Idle: no stops
```

## Scheduling: why LOOK

| Algorithm | Behaviour | Problem |
|---|---|---|
| FCFS | Serve requests in arrival order | Zig-zags, long waits |
| Nearest first (SSTF) | Always go to the closest stop | Starves far floors |
| SCAN | Sweep to the end of the building and back | Wasted travel to empty ends |
| **LOOK** | Sweep in the current direction while stops remain ahead, then reverse | Good default; no starvation |
| Destination dispatch | Passengers enter the destination in the lobby; system groups them into cars | Best for busy buildings; needs different hardware |

Each car keeps two sorted sets: stops above and stops below its current floor. `TreeSet` keeps them ordered so the next stop is `first()` or `last()`.

## Code

```java
enum Direction { UP, DOWN, IDLE }
enum DoorState { OPEN, CLOSED }

/** Hall call: pressed on a floor, with a direction. Car call: pressed inside a car (direction implied). */
record HallCall(int floor, Direction dir) {}
```

```java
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
```

```java
/** Strategy: which car takes a hall call. Swappable (nearest car, zoning, destination dispatch). */
interface DispatchStrategy { Car choose(List<Car> cars, HallCall call); }

static final class LowestCostDispatch implements DispatchStrategy {
    public Car choose(List<Car> cars, HallCall call) {
        return cars.stream().min(Comparator.comparingInt((Car c) -> c.cost(call)).thenComparingInt(c -> c.id)).orElseThrow();
    }
}
```

```java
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
```

**Concurrency choice:** requests arrive from many buttons at once, but car state is only ever mutated by the controller's single loop; callers just enqueue commands. This actor-style design avoids locks on car state entirely. In a real controller the inbox would be a `BlockingQueue` drained by one thread per building (or per car).

## Testing it

The demo checks LOOK ordering (a car going up to 5 with a stop at 3 and a new call at 1 serves 3, 5, then 1), that the nearest idle car takes a call, that a car moving away from a call is penalised versus an idle car further away, and that invalid floors are rejected.

## Follow-up questions

:::q[mid] How do you prevent starvation?
LOOK guarantees each car eventually reverses and passes every requested floor. For dispatch, add the waiting time of a hall call to its priority, and reassign calls whose wait exceeds a threshold to the car that can reach them soonest.
:::

:::q[mid] Add capacity limits.
Track the load per car from a weight sensor. When full, the car skips hall-call stops (still serving car calls to let people out) and the dispatcher reassigns those hall calls. The cost function adds a large penalty for full cars.
:::

:::q[senior] How would you add modes like fire emergency, maintenance or VIP?
Model a car mode with the State pattern: `NormalMode`, `MaintenanceMode` (ignores hall calls, excluded from dispatch), `FireMode` (cancel all stops, go to the evacuation floor, doors open, accept only firefighter car calls). The car delegates `addStop` and `step` decisions to its current mode, so new modes don't touch the movement code.
:::

:::q[senior] Your dispatcher is too slow in a 50-floor, 16-car building at rush hour. What do you change?
Zoning (cars assigned to floor bands in the morning peak), destination dispatch to group passengers going to similar floors, and a cost function that estimates time (stops add door time, not just distance). Precompute or incrementally maintain each car's planned route so cost queries are cheap. Validate with a simulation replaying real traffic.
:::

:::note Tested
The code on this page comes from one runnable file, `ElevatorDemo.java` (Java 21), kept with its tests in the hub's `code/lld` folder. Compiled with `javac -Xlint:all` and run with assertions on.
:::
