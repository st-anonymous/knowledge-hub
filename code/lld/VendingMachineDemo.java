import java.util.*;

public class VendingMachineDemo {

    // ==== model
    enum Coin {
        ONE(1), TWO(2), FIVE(5), TEN(10);
        final int value; Coin(int v) { value = v; }
    }
    record Product(String code, String name, int price) {}
    record Result(Optional<Product> product, Map<Coin, Integer> returned, String message) {}
    // ==== state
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
    // ==== machine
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
    // ==== end

    public static void main(String[] args) {
        VendingMachine m = new VendingMachine();
        m.load(new Product("A1", "Water", 15), 2);
        m.load(new Product("B1", "Chips", 20), 0);
        m.loadCoins(Coin.FIVE, 2); m.loadCoins(Coin.TWO, 3); m.loadCoins(Coin.ONE, 1);

        m.insert(Coin.TEN); m.insert(Coin.TEN);
        Result r = m.select("A1");
        check(r.product().isPresent() && r.returned().equals(Map.of(Coin.FIVE, 1)), "vend with change " + r);
        check(m.stateName().equals("Idle"), "back to idle");

        m.insert(Coin.TEN);
        r = m.select("A1");
        check(r.product().isEmpty() && r.message().equals("insert 5 more") && m.stateName().equals("HasMoney"), "not enough credit");
        r = m.cancel();
        check(r.returned().equals(Map.of(Coin.TEN, 1)), "cancel refunds inserted coins");

        m.insert(Coin.TEN); m.insert(Coin.TEN);
        check(m.select("B1").message().equals("sold out") && m.stateName().equals("HasMoney"), "sold out keeps credit");
        m.cancel();

        try { m.select("A1"); check(false, "should throw"); } catch (IllegalStateException expected) {}

        // Greedy would give 5 then fail (no 1s left after...), DP finds 2+2+2 for 6 with no ONE coins
        Optional<Map<Coin, Integer>> ch = VendingMachine.makeChange(6, Map.of(Coin.FIVE, 1, Coin.TWO, 3));
        check(ch.isPresent() && ch.get().equals(Map.of(Coin.TWO, 3)), "bounded change " + ch);

        m.enterMaintenance();
        try { m.insert(Coin.ONE); check(false, "maintenance rejects coins"); } catch (IllegalStateException expected) {}
        System.out.println("Vending machine: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
