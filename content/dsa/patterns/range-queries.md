# Range queries: Fenwick and segment trees

Prefix sums answer range sums in O(1) but break as soon as a value changes, because one update rewrites O(n) prefixes. Fenwick and segment trees balance the two: O(log n) for the update **and** the query. In interviews they appear directly ("mutable range sum") and as the engine inside counting problems.

:::tip Recognise it
Many range queries **mixed with updates**; "count earlier elements smaller than this one"; "how many bookings overlap"; a DP whose transition is a max over a range of values. With n and q around 10^5, O(nq) is too slow and O((n + q) log n) fits.
:::

## Choose the structure

| Updates | Query | Structure | Build / update / query |
|---|---|---|---|
| None | Sum | [Prefix sums](#dsa-hashing) | O(n) / none / O(1) |
| None | Min, max, gcd | Sparse table | O(n log n) / none / O(1) |
| Many range adds, read once at the end | Any | [Difference array](#dsa-hashing) | O(1) per add, O(n) at the end |
| Point | Sum, count, xor | **Fenwick tree** | O(n log n) / O(log n) / O(log n) |
| Point | Any associative operation | **Segment tree** | O(n) / O(log n) / O(log n) |
| Range | Sum, min, max | **Segment tree with lazy propagation** | O(n) / O(log n) / O(log n) |
| Sliding window only | Min, max | [Monotonic deque](#dsa-window) | O(1) amortised |

Use the simplest one that fits. A Fenwick tree is about 10 lines, but it needs an **invertible** operation for arbitrary ranges (sum yes, max no).

## Fenwick tree (LC 307)

`t[i]` stores the sum of the last `i & -i` elements ending at position i (1-based). A query removes the lowest set bit until it reaches 0; an update adds it until it passes n.

```cpp
// Fenwick tree (binary indexed tree): point add, prefix sum, both O(log n). t[i] covers the last (i & -i) elements up to i.
struct Fenwick {
    int n; vector<ll> t;
    explicit Fenwick(int n) : n(n), t(n + 1, 0) {}
    void add(int i, ll d) { for (++i; i <= n; i += i & -i) t[i] += d; }              // 0-based index
    ll prefix(int r) const { ll s = 0; for (; r > 0; r -= r & -r) s += t[r]; return s; }   // sum of [0, r)
    ll sum(int l, int r) const { return prefix(r) - prefix(l); }                     // sum of [l, r)
    int kth(ll k) const {                                       // smallest index with prefix(index + 1) >= k; needs values >= 0
        int pos = 0;
        for (int step = bit_floor((unsigned)n); step; step >>= 1)
            if (pos + step <= n && t[pos + step] < k) { pos += step; k -= t[pos]; }
        return pos;
    }
};
```

Two extensions worth knowing:

- **Range add, point query:** store the difference array in the tree. Add v at l and −v at r; the value at i is `prefix(i + 1)`.
- **2D:** nest the loops for O(log² n) per operation.

## Coordinate compression plus Fenwick (LC 315)

When only the **order** of values matters, replace each value by its rank. Values up to 10^9 then fit in an array of size n.

```cpp
// LC 315: how many smaller elements are to the right. Compress values to ranks, then count ranks with a Fenwick tree.
vector<int> countSmaller(const vector<int>& a) {
    vector<int> vals(a); sort(vals.begin(), vals.end());
    vals.erase(unique(vals.begin(), vals.end()), vals.end());   // coordinate compression: value -> rank
    Fenwick f(vals.size()); vector<int> out(a.size());
    for (int i = (int)a.size() - 1; i >= 0; --i) {
        int r = lower_bound(vals.begin(), vals.end(), a[i]) - vals.begin();
        out[i] = (int)f.prefix(r);                              // ranks below r seen so far
        f.add(r, 1);
    }
    return out;
}
```

The same template counts inversions, reverse pairs (LC 493) and range sums (LC 327). [Merge sort](#dsa-sorting-page) is the alternative without a tree.

## Segment tree: point update

The iterative version keeps the leaves at `[n, 2n)` and works for any n.

```cpp
// Iterative segment tree: point update, range query for any associative operation. Leaves live at [n, 2n).
template <class T, class Op>
struct SegTree {
    int n; T id; Op op; vector<T> t;
    SegTree(const vector<T>& a, T identity, Op op) : n(a.size()), id(identity), op(op), t(2 * a.size(), identity) {
        copy(a.begin(), a.end(), t.begin() + n);
        for (int i = n - 1; i > 0; --i) t[i] = op(t[2 * i], t[2 * i + 1]);
    }
    void set(int i, T v) { for (t[i += n] = v; i > 1; ) { i >>= 1; t[i] = op(t[2 * i], t[2 * i + 1]); } }
    T query(int l, int r) const {                               // [l, r)
        T left = id, right = id;                                // two sides keep the order for non-commutative ops
        for (l += n, r += n; l < r; l >>= 1, r >>= 1) {
            if (l & 1) left = op(left, t[l++]);
            if (r & 1) right = op(t[--r], right);
        }
        return op(left, right);
    }
};
```

The operation only has to be **associative**, with an identity value: sum (0), min (`INT_MAX`), max (`INT_MIN`), gcd (0), matrix product, or a struct such as (sum, best prefix, best suffix, best subarray), which gives [Kadane](#dsa-array-page) over any range with updates.

## Segment tree: range update with lazy propagation

A fully covered node takes the update itself and keeps a **pending** note for its children. The note moves down only when a later operation has to go below that node.

```cpp
// Lazy propagation: add v to a whole range, query the range maximum, both O(log n).
struct LazySegTree {
    int n; vector<ll> mx, add;                                  // add[x]: pending for the children, already applied to mx[x]
    explicit LazySegTree(int n) : n(n), mx(4 * n, 0), add(4 * n, 0) {}
    void update(int l, int r, ll v) { update(1, 0, n, l, r, v); }          // [l, r)
    ll query(int l, int r) { return query(1, 0, n, l, r); }
private:
    void apply(int x, ll v) { mx[x] += v; add[x] += v; }
    void push(int x) { if (add[x]) { apply(2 * x, add[x]); apply(2 * x + 1, add[x]); add[x] = 0; } }
    void update(int x, int lo, int hi, int l, int r, ll v) {
        if (r <= lo || hi <= l) return;
        if (l <= lo && hi <= r) { apply(x, v); return; }        // fully covered: stop here, leave the rest pending
        push(x); int mid = (lo + hi) / 2;
        update(2 * x, lo, mid, l, r, v); update(2 * x + 1, mid, hi, l, r, v);
        mx[x] = max(mx[2 * x], mx[2 * x + 1]);
    }
    ll query(int x, int lo, int hi, int l, int r) {
        if (r <= lo || hi <= l) return LLONG_MIN;
        if (l <= lo && hi <= r) return mx[x];
        push(x); int mid = (lo + hi) / 2;
        return max(query(2 * x, lo, mid, l, r), query(2 * x + 1, mid, hi, l, r));
    }
};
```

- For range **sum**, applying v to a node adds `v × length`.
- For range **assign**, the pending value replaces the old one instead of adding, and you need a flag for "nothing pending".
- For huge coordinates (LC 732, up to 10^9), compress them or create nodes on demand.

## Sparse table: static range minimum

```cpp
// Sparse table: static range minimum in O(1) after O(n log n) build. Two overlapping power-of-two blocks cover any range.
struct SparseTable {
    vector<vector<int>> t;                                      // t[k][i] = min of a[i, i + 2^k)
    explicit SparseTable(const vector<int>& a) : t{a} {
        for (size_t k = 1; (1u << k) <= a.size(); ++k) {
            t.emplace_back(a.size() - (1u << k) + 1);
            for (size_t i = 0; i < t[k].size(); ++i) t[k][i] = min(t[k - 1][i], t[k - 1][i + (1u << (k - 1))]);
        }
    }
    int query(int l, int r) const {                             // [l, r), non-empty; overlap is harmless for min, max, gcd
        int k = bit_width((unsigned)(r - l)) - 1;
        return min(t[k][l], t[k][r - (1 << k)]);
    }
};
```

Overlapping blocks are fine only when counting an element twice does no harm (min, max, gcd, not sum).

## Segment tree as a DP accelerator (LC 2407)

`dp[v] = 1 + max(dp[v-k..v-1])` is a range maximum query over **values**.

```cpp
// LC 2407: longest increasing subsequence where neighbours differ by at most k. dp over values, range max on a segment tree.
int lengthOfLIS(const vector<int>& a, int k) {
    int top = *max_element(a.begin(), a.end()) + 1;
    auto mx = [](int x, int y) { return max(x, y); };
    SegTree<int, decltype(mx)> dp(vector<int>(top, 0), 0, mx);  // dp[v] = best length ending in value v
    int best = 0;
    for (int x : a) {
        int len = dp.query(max(0, x - k), x) + 1;
        dp.set(x, len); best = max(best, len);                  // later x sees at least the same dp, so set is safe
    }
    return best;
}
```

## Also worth naming

- **Sqrt decomposition:** blocks of √n with one aggregate each, O(√n) per operation. Easy to write when the operation is too odd for a tree.
- **Mo's algorithm:** offline queries sorted by block, moving two pointers in O((n + q)√n). Useful for "distinct values in a range".
- **Persistent segment tree:** keeps old versions, which gives the k-th smallest in a range. Mention only.

## Pitfalls

- **Index base:** Fenwick trees are 1-based inside. `add(0, …)` without the shift loops forever.
- **Storing deltas:** `set(i, v)` on a Fenwick tree needs the old value, so keep the array too.
- **Forgetting to push** before going down in a lazy tree, or to recompute the parent after coming back.
- **Combine order:** for operations that are not commutative, keep separate left and right accumulators.
- **Overkill:** no updates means no tree is needed.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 303 / 307 | Range Sum Query: Immutable / Mutable | Prefix sums, then Fenwick | Easy / Medium |
| 315 | Count of Smaller Numbers After Self | Compression + Fenwick | Hard |
| 493 | Reverse Pairs | Compare with 2 × value, `long long` | Hard |
| 327 | Count of Range Sum | Fenwick on prefix sums | Hard |
| 1649 | Create Sorted Array through Instructions | Count smaller and larger | Hard |
| 2407 | Longest Increasing Subsequence II | Range max over values | Hard |
| 729 / 731 / 732 | My Calendar I / II / III | Ordered map, sweep or lazy tree | Medium / Medium / Hard |
| 699 | Falling Squares | Compression + range assign, max | Hard |
| 715 | Range Module | Interval map or segment tree | Hard |
| 218 | The Skyline Problem | Sweep with heap, or range max | Hard |
| 850 | Rectangle Area II | Sweep line + coverage count | Hard |
| 1157 | Online Majority Element In Subarray | Segment tree of votes, verify by index lists | Hard |

## Quick check

:::q[mid] When is a Fenwick tree enough, and when do you need a segment tree?
Fenwick when the update hits one point and the query is a sum, count or xor, because a range is the difference of two prefixes. Segment tree when the operation has no inverse (min, max), when whole ranges are updated and queried, or when a node must hold a richer summary.
:::

:::q[senior] Why does lazy propagation keep range updates at O(log n)?
Any range splits into at most about 2 log n fully covered nodes. The update stops at those nodes and leaves a note, so it never touches the leaves below them. The delayed work is pushed one level at a time, only along paths that a later operation walks anyway, which adds a constant factor.
:::

:::q[senior] How would you support "number of distinct values in a[l..r]" for many offline queries?
Sort the queries by r and sweep from left to right with a Fenwick tree that marks only the **last** occurrence of each value: when a[i] repeats, clear its previous position and set i. The answer for (l, r) is the count of marks in [l, r] when the sweep is at r. O((n + q) log n). Mo's algorithm is the slower alternative; online queries need a persistent tree.
:::

:::note Tested
Source: `code/dsa/ranges.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Every structure is checked against a plain array under 60 random operations on each of 200 inputs.
:::
