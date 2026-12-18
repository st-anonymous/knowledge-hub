# Expense sharing (Splitwise)

Expense sharing looks like CRUD, but it tests three senior signals: money handled exactly (integers, no floats, rounding that never loses a paisa), a split model that stays open for new split types, and a clean answer to "minimise the number of settlements" that admits the problem is NP-hard.

## Requirements and clarifying questions

| Question | Assumption |
|---|---|
| Groups, or one global ledger? | Groups, each with its own ledger; a user can be in many |
| Split types? | Equal, exact amounts, percentages. Shares (2:1:1) as a follow-up |
| Currency? | One currency per group; multi-currency is a follow-up |
| Show balances how? | Per user net balance, plus a "who pays whom" suggestion |
| Edits and deletes of expenses? | Yes, as reversing entries, never in-place mutation |
| Scale? | In-memory LLD; persistence discussed at the end |

:::tip The two decisions to say out loud
1. **Money is a `long` in minor units.** `0.1 + 0.2 != 0.3` in a double; a split of 100.00 three ways must produce 33.34 + 33.33 + 33.33, not three 33.33s.
2. **Store net balances, not a pairwise debt matrix.** Each user has one number; the sum across the group is always zero. Pairwise "A owes B" is derived when you settle, which is what makes simplification possible.
:::

## Model

```mermaid
classDiagram
  class Ledger {
    -Map net
    -List history
    -Map strategies
    +addExpense(...) Expense
    +settle(Payment)
    +balance(User) long
  }
  class SplitStrategy {
    <<interface>>
    +split(total, users, params) List
  }
  class EqualSplit
  class ExactSplit
  class PercentSplit
  class Expense {
    +String id
    +User paidBy
    +long total
    +List shares
  }
  Ledger --> SplitStrategy
  SplitStrategy <|.. EqualSplit
  SplitStrategy <|.. ExactSplit
  SplitStrategy <|.. PercentSplit
  Ledger "1" o-- "many" Expense
```

```java
/** Money in minor units (paise/cents): never double for money. */
record User(String id, String name) {}
record Share(User user, long amount) {}
record Expense(String id, User paidBy, long total, List<Share> shares, String note) {}
record Payment(User from, User to, long amount) {}
```

## Splits: strategy, and where the rounding goes

Each split type is a strategy that returns shares summing **exactly** to the total. Equal split spreads the remainder one paisa at a time; percent split uses basis points (100% = 10,000) and lets the last share absorb rounding. Validation lives in the strategy, so the ledger never sees an inconsistent expense.

```java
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
```

## Ledger: net balances

An expense of `total` paid by P adds `+total` to P and `-share` to each participant. A settlement is just a payment that moves both balances toward zero. The invariant **sum of all balances = 0** is your test oracle.

```java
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
```

## Simplifying debts

```mermaid
flowchart LR
  A[A: -300] -->|300| C[C: +500]
  B[B: -200] -->|200| C
  D[D: -100] -->|100| E[E: +100]
```

Greedy: match the biggest debtor with the biggest creditor, settle the smaller of the two amounts, push back the remainder. Every step zeroes at least one person, so there are at most n - 1 payments.

```java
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
```

:::warn Do not claim greedy is optimal
The true minimum number of transactions is NP-hard (it reduces to finding the most zero-sum subsets). Greedy gives at most n - 1, which is the accepted answer. If pushed: for small groups (n ≤ 20) a bitmask DP over subsets that sum to zero finds the optimum, because the answer is n minus the maximum number of disjoint zero-sum subsets.
:::

## Persistence and scale (the senior add-on)

- **Expenses are an append-only log**; balances are a materialised view. Edit = reverse entry + new entry, so history and audit stay intact.
- **Per-group serialisation:** the `synchronized` ledger becomes "one writer per group" (row lock on the group's balance rows, or optimistic version column). Groups never contend with each other.
- **Idempotency:** the client sends an expense id; a retry with the same id is a no-op (unique constraint).
- **Multi-currency:** store each expense in its own currency; balances per (user, currency); convert only at settlement time with a recorded rate.

## Follow-up questions

:::q[mid] Why not use double or BigDecimal everywhere?
Double cannot represent most decimal fractions, so totals drift and equality checks fail. BigDecimal is correct but heavier and easy to misuse (`equals` compares scale, `new BigDecimal(0.1)` is wrong). Minor units in a `long` are exact, fast and trivially serialisable; keep BigDecimal for currency conversion maths and round back to minor units with an explicit rounding mode.
:::

:::q[mid] Add a "shares" split (2:1:1).
A new `ShareSplit` strategy: total × weight / sumWeights with the last share absorbing the remainder (or largest-remainder method for fairness). No change to the ledger, which is the point of the strategy.
:::

:::q[senior] Two people add expenses to the same group at the same time from two app servers. What breaks and how do you fix it?
Read-modify-write of balances loses updates. Options: (1) don't store balances, derive them with `SUM` over the expense-share table (always correct, slower reads, fine to a few thousand rows per group); (2) store balances and update with `UPDATE balance SET amount = amount + ?` in the same transaction as the expense insert, which is atomic per row; (3) optimistic locking with a group version. Option 2 is the usual answer; mention deadlock avoidance by updating user rows in a fixed order.
:::

:::q[senior] How would you prove the minimum-transactions algorithm correct for small groups?
Answer = n - (max number of disjoint subsets with zero sum), since a zero-sum subset of size k settles in k - 1 payments. DP over bitmasks: `dp[mask]` = max zero-sum groups using people in mask; O(2^n · n). Mention it is only for n ≤ ~20.
:::

:::q[senior] The product wants "who owes whom" to stay stable instead of reshuffling after every expense. What changes?
Simplification produces different pairings as balances move, which confuses users. Options: only simplify on explicit "settle up", or keep pairwise balances (graph edges) and simplify only when the user opts in. This is a product trade-off: say so, and pick pairwise by default with opt-in simplification.
:::

:::note Tested
Source: `code/lld/ExpenseSharingDemo.java`. Tests cover equal split remainder distribution, percent rounding, exact-split validation, the zero-sum invariant, and a greedy settlement plan that clears every balance in at most n - 1 payments.
:::
