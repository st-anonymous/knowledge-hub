# Vending machine

The vending machine is the classic **State pattern** question. The trap is writing a giant `switch (state)` in every method. The senior version also gets change-making right: greedy fails when coin counts are limited, so you need a bounded coin-change DP.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Payment? | Coins of 1, 2, 5, 10; notes and cards as follow-ups |
| Selection before or after paying? | Insert money, then select |
| Change? | Machine returns change from its coin bank; refuses the sale if it cannot |
| Multiple items per session? | One item per session; credit refunded on cancel |
| Admin? | Restock products and coins in a maintenance state |

## States

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> HasMoney: insert coin
  HasMoney --> HasMoney: insert coin / select fails
  HasMoney --> Idle: select succeeds (dispense + change)
  HasMoney --> Idle: cancel (refund)
  Idle --> Maintenance: admin
  Maintenance --> Idle: admin done
```

```java
enum Coin {
    ONE(1), TWO(2), FIVE(5), TEN(10);
    final int value; Coin(int v) { value = v; }
}
record Product(String code, String name, int price) {}
record Result(Optional<Product> product, Map<Coin, Integer> returned, String message) {}
```

## State pattern

Each state implements only the events it accepts; the interface's default methods throw. Events return the **next state**, so transitions are explicit and testable, and the machine's methods are one line each.

```java
/** State pattern: each state decides what every action means. Invalid actions are explicit. */
interface State {
    default State insert(VendingMachine m, Coin c) { throw new IllegalStateException(name() + ": cannot insert"); }
    default State select(VendingMachine m, String code) { throw new IllegalStateException(name() + ": cannot select"); }
    default State cancel(VendingMachine m) { throw new IllegalStateException(name() + ": nothing to cancel"); }
    String name();
}
static final class Idle implements State {
    public State insert(VendingMachine m, Coin c) { m.acceptCoin(c); return new HasMoney(); }
    public String name() { return "Idle"; }
}
static final class HasMoney implements State {
    public State insert(VendingMachine m, Coin c) { m.acceptCoin(c); return this; }
    public State select(VendingMachine m, String code) { return m.tryVend(code) ? new Idle() : this; }
    public State cancel(VendingMachine m) { m.refundAll("cancelled"); return new Idle(); }
    public String name() { return "HasMoney"; }
}
static final class Maintenance implements State {
    public String name() { return "Maintenance"; }
}
```

## Machine and change-making

```java
static final class VendingMachine {
    private State state = new Idle();
    private final Map<String, Product> products = new HashMap<>();
    private final Map<String, Integer> stock = new HashMap<>();
    private final EnumMap<Coin, Integer> bank = new EnumMap<>(Coin.class);     // coins available for change
    private final EnumMap<Coin, Integer> inserted = new EnumMap<>(Coin.class);
    private Result last;

    VendingMachine() { for (Coin c : Coin.values()) bank.put(c, 0); }
    void load(Product p, int qty) { products.put(p.code(), p); stock.merge(p.code(), qty, Integer::sum); }
    void loadCoins(Coin c, int n) { bank.merge(c, n, Integer::sum); }

    synchronized void insert(Coin c) { state = state.insert(this, c); }
    synchronized Result select(String code) { last = null; state = state.select(this, code); return last; }
    synchronized Result cancel() { state = state.cancel(this); return last; }
    synchronized void enterMaintenance() { if (!(state instanceof Idle)) throw new IllegalStateException("busy"); state = new Maintenance(); }
    String stateName() { return state.name(); }

    void acceptCoin(Coin c) { inserted.merge(c, 1, Integer::sum); }
    int credit() { return inserted.entrySet().stream().mapToInt(e -> e.getKey().value * e.getValue()).sum(); }

    boolean tryVend(String code) {
        Product p = products.get(code);
        if (p == null) { last = new Result(Optional.empty(), Map.of(), "unknown product"); return false; }
        if (stock.getOrDefault(code, 0) == 0) { last = new Result(Optional.empty(), Map.of(), "sold out"); return false; }
        int change = credit() - p.price();
        if (change < 0) { last = new Result(Optional.empty(), Map.of(), "insert " + (-change) + " more"); return false; }
        EnumMap<Coin, Integer> pool = new EnumMap<>(bank);                       // inserted coins can be used as change
        inserted.forEach((c, n) -> pool.merge(c, n, Integer::sum));
        Optional<Map<Coin, Integer>> coins = makeChange(change, pool);
        if (coins.isEmpty()) { refundAll("cannot make change"); return true; }   // back to Idle with money returned
        inserted.forEach((c, n) -> bank.merge(c, n, Integer::sum));
        coins.get().forEach((c, n) -> bank.merge(c, -n, Integer::sum));
        inserted.clear();
        stock.merge(code, -1, Integer::sum);
        last = new Result(Optional.of(p), coins.get(), "enjoy");
        return true;
    }
    void refundAll(String why) {
        last = new Result(Optional.empty(), Map.copyOf(inserted), why);
        inserted.clear();
    }
    /** Bounded coin change: fewest coins using available counts (DP). Greedy fails with limited coins. */
    static Optional<Map<Coin, Integer>> makeChange(int amount, Map<Coin, Integer> available) {
        int[] best = new int[amount + 1]; Arrays.fill(best, Integer.MAX_VALUE); best[0] = 0;
        List<Map<Coin, Integer>> used = new ArrayList<>();
        for (int i = 0; i <= amount; i++) used.add(new EnumMap<>(Coin.class));
        for (int a = 1; a <= amount; a++)
            for (Coin c : Coin.values()) {
                int prev = a - c.value;
                if (prev < 0 || best[prev] == Integer.MAX_VALUE) continue;
                if (used.get(prev).getOrDefault(c, 0) >= available.getOrDefault(c, 0)) continue;
                if (best[prev] + 1 < best[a]) {
                    best[a] = best[prev] + 1;
                    Map<Coin, Integer> m = new EnumMap<>(Coin.class); m.putAll(used.get(prev)); m.merge(c, 1, Integer::sum);
                    used.set(a, m);
                }
            }
        return best[amount] == Integer.MAX_VALUE ? Optional.empty() : Optional.of(used.get(amount));
    }
}
```

:::warn Greedy change is wrong here
With unlimited coins of 1, 2, 5, 10, greedy is optimal. With **limited** counts it can fail: to return 6 with one 5 and three 2s, greedy takes the 5 and then cannot make 1, although 2+2+2 works. The DP tracks coins used per amount and respects the available count. In an interview, say "greedy works only for canonical coin systems with unlimited supply".
:::

:::tip Atomicity of a sale
The sale either completes fully (stock −1, coins into bank, change out) or nothing changes and the money stays as credit or is refunded. Compute change on a copy of the bank first, then commit. All public methods are `synchronized` because a physical machine has one user, but the hardware callbacks (coin sensor, dispenser) can arrive on different threads.
:::

## Follow-up questions

:::q[mid] Why State pattern instead of an enum and a switch?
With a switch, every method repeats the full state list and adding a state means editing every method (Open/Closed violated, easy to miss a case). With the State pattern each state owns its behaviour and illegal events fail in one place (the default method). For three states a switch is arguably fine; say the crossover is when states have different data or many events.
:::

:::q[mid] The dispenser jams after payment. What should the machine do?
Model a `Dispensing` state with a hardware acknowledgement. If the motor reports failure, refund the credit (or keep it as credit and let the user pick another item), mark the slot faulty, and do not decrement stock. This is a mini compensating transaction.
:::

:::q[senior] Add card and UPI payments.
Introduce a `PaymentMethod` strategy: coin credit, card authorisation, UPI. Card/UPI is authorise → dispense → capture (or void on dispense failure), which avoids charging for items never delivered. The state machine gains an `AwaitingAuthorisation` state with a timeout.
:::

:::q[senior] You manage 50,000 machines. What does the backend look like?
Machines send telemetry (stock, coin levels, faults) over MQTT to an ingestion layer (Kafka), a stream job computes restock routes and alerts, and config/prices are pushed down with versioning. Machines must work offline: sales are logged locally and synced with idempotent event ids.
:::

:::note Tested
Source: `code/lld/VendingMachineDemo.java`. Tests cover vend with change, insufficient credit, cancel refund, sold-out keeps credit, illegal event in Idle, bounded change where greedy fails, and maintenance rejecting coins.
:::
