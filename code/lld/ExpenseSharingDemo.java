import java.util.*;

public class ExpenseSharingDemo {

    // ==== model
    /** Money in minor units (paise/cents): never double for money. */
    record User(String id, String name) {}
    record Share(User user, long amount) {}
    record Expense(String id, User paidBy, long total, List<Share> shares, String note) {}
    record Payment(User from, User to, long amount) {}
    // ==== split
    /** Strategy per split type. Each returns exact shares that sum to the total. */
    interface SplitStrategy { List<Share> split(long total, List<User> users, List<Long> params); }

    static final class EqualSplit implements SplitStrategy {
        public List<Share> split(long total, List<User> users, List<Long> ignored) {
            long base = total / users.size(), remainder = total % users.size();
            List<Share> out = new ArrayList<>();
            for (int i = 0; i < users.size(); i++)
                out.add(new Share(users.get(i), base + (i < remainder ? 1 : 0)));   // spread leftover paise
            return out;
        }
    }
    static final class ExactSplit implements SplitStrategy {
        public List<Share> split(long total, List<User> users, List<Long> amounts) {
            if (amounts.stream().mapToLong(Long::longValue).sum() != total)
                throw new IllegalArgumentException("exact amounts must add up to the total");
            List<Share> out = new ArrayList<>();
            for (int i = 0; i < users.size(); i++) out.add(new Share(users.get(i), amounts.get(i)));
            return out;
        }
    }
    static final class PercentSplit implements SplitStrategy {
        public List<Share> split(long total, List<User> users, List<Long> basisPoints) {   // 100% = 10_000 bp
            if (basisPoints.stream().mapToLong(Long::longValue).sum() != 10_000)
                throw new IllegalArgumentException("percentages must add up to 100");
            List<Share> out = new ArrayList<>(); long assigned = 0;
            for (int i = 0; i < users.size(); i++) {
                long amt = (i == users.size() - 1) ? total - assigned : total * basisPoints.get(i) / 10_000;
                assigned += amt; out.add(new Share(users.get(i), amt));                    // last one absorbs rounding
            }
            return out;
        }
    }
    enum SplitType { EQUAL, EXACT, PERCENT }
    // ==== ledger
    /** Net balance per user: positive = is owed money, negative = owes money. Sum is always zero. */
    static final class Ledger {
        private final Map<User, Long> net = new HashMap<>();
        private final List<Expense> history = new ArrayList<>();
        private final Map<SplitType, SplitStrategy> strategies = new EnumMap<>(Map.of(
            SplitType.EQUAL, new EqualSplit(), SplitType.EXACT, new ExactSplit(), SplitType.PERCENT, new PercentSplit()));

        synchronized Expense addExpense(String id, User paidBy, long total, SplitType type, List<User> users, List<Long> params, String note) {
            if (total <= 0) throw new IllegalArgumentException("total must be positive");
            List<Share> shares = strategies.get(type).split(total, users, params);
            net.merge(paidBy, total, Long::sum);
            for (Share s : shares) net.merge(s.user(), -s.amount(), Long::sum);
            Expense e = new Expense(id, paidBy, total, List.copyOf(shares), note);
            history.add(e);
            return e;
        }
        synchronized void settle(Payment p) {                      // a recorded repayment
            net.merge(p.from(), p.amount(), Long::sum);
            net.merge(p.to(), -p.amount(), Long::sum);
        }
        synchronized long balance(User u) { return net.getOrDefault(u, 0L); }
        synchronized Map<User, Long> snapshot() { return Map.copyOf(net); }
    }
    // ==== simplify
    /** Greedy: repeatedly match the largest debtor with the largest creditor. At most (n - 1) payments.
     *  (The true minimum number of payments is NP-hard; greedy is the accepted interview answer.) */
    static List<Payment> simplify(Map<User, Long> net) {
        Comparator<Map.Entry<User, Long>> bigFirst = (a, b) -> Long.compare(b.getValue(), a.getValue());
        PriorityQueue<Map.Entry<User, Long>> creditors = new PriorityQueue<>(bigFirst), debtors = new PriorityQueue<>(bigFirst);
        net.forEach((u, v) -> {
            if (v > 0) creditors.add(new AbstractMap.SimpleEntry<>(u, v));
            else if (v < 0) debtors.add(new AbstractMap.SimpleEntry<>(u, -v));
        });
        List<Payment> out = new ArrayList<>();
        while (!creditors.isEmpty() && !debtors.isEmpty()) {
            var c = creditors.poll(); var d = debtors.poll();
            long amt = Math.min(c.getValue(), d.getValue());
            out.add(new Payment(d.getKey(), c.getKey(), amt));
            if (c.getValue() > amt) creditors.add(new AbstractMap.SimpleEntry<>(c.getKey(), c.getValue() - amt));
            if (d.getValue() > amt) debtors.add(new AbstractMap.SimpleEntry<>(d.getKey(), d.getValue() - amt));
        }
        return out;
    }
    // ==== end

    public static void main(String[] args) {
        User a = new User("a", "Asha"), b = new User("b", "Bala"), c = new User("c", "Chen"), d = new User("d", "Dev");
        Ledger l = new Ledger();
        l.addExpense("e1", a, 100_00, SplitType.EQUAL, List.of(a, b, c), List.of(), "dinner");   // 3334/3333/3333
        check(l.balance(a) == 100_00 - 33_34 && l.balance(b) == -33_33, "equal split with remainder");
        l.addExpense("e2", b, 60_00, SplitType.EXACT, List.of(a, c), List.of(20_00L, 40_00L), "taxi");
        l.addExpense("e3", c, 90_00, SplitType.PERCENT, List.of(a, b, d), List.of(5_000L, 3_000L, 2_000L), "hotel");
        long sum = l.snapshot().values().stream().mapToLong(Long::longValue).sum();
        check(sum == 0, "ledger always sums to zero");

        Map<User, Long> before = l.snapshot();
        List<Payment> plan = simplify(before);
        Map<User, Long> after = new HashMap<>(before);
        for (Payment p : plan) { after.merge(p.from(), p.amount(), Long::sum); after.merge(p.to(), -p.amount(), Long::sum); }
        check(after.values().stream().allMatch(v -> v == 0), "plan settles everyone");
        long nonZero = before.values().stream().filter(v -> v != 0).count();
        check(plan.size() <= nonZero - 1, "at most n-1 payments: " + plan.size());

        try { l.addExpense("bad", a, 100, SplitType.PERCENT, List.of(a, b), List.of(5_000L, 4_000L), "x"); check(false, "should reject"); }
        catch (IllegalArgumentException expected) {}
        try { l.addExpense("bad2", a, 100, SplitType.EXACT, List.of(a, b), List.of(50L, 40L), "x"); check(false, "should reject"); }
        catch (IllegalArgumentException expected) {}
        System.out.println("Expense sharing: all tests passed, settlement plan " + plan.size() + " payments");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
