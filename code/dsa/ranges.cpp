#include <bits/stdc++.h>
using namespace std;
using ll = long long;

// ==== fenwick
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
// ==== compress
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
// ==== segtree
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
// ==== lazy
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
// ==== sparse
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
// ==== lis2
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
// ==== end

int main() {
    mt19937 rng(5);
    assert((countSmaller({5,2,6,1}) == vector<int>{2,1,1,0}) && (countSmaller({-1,-1}) == vector<int>{0,0}));
    assert(lengthOfLIS({4,2,1,4,3,4,5,8,15}, 3) == 5 && lengthOfLIS({7,4,5,1,8,12,4,7}, 5) == 4 && lengthOfLIS({1,5}, 1) == 1);
    for (int it = 0; it < 200; ++it) {
        int n = 1 + rng() % 30; vector<int> a(n); for (int& x : a) x = rng() % 20;
        Fenwick f(n); for (int i = 0; i < n; ++i) f.add(i, a[i]);
        auto mn = [](int x, int y) { return min(x, y); };
        SegTree<int, decltype(mn)> st(a, INT_MAX, mn);
        vector<string> str(n); for (int i = 0; i < n; ++i) str[i] = string(1, 'a' + a[i]);
        auto cat = [](const string& x, const string& y) { return x + y; };
        SegTree<string, decltype(cat)> ss(str, "", cat);        // non-commutative check
        LazySegTree lz(n); vector<ll> b(n, 0);
        for (int op = 0; op < 60; ++op) {
            int l = rng() % n, r = l + 1 + rng() % (n - l);
            int i = rng() % n, v = rng() % 20; f.add(i, v - a[i]); a[i] = v; st.set(i, v); ss.set(i, string(1, 'a' + v));
            assert(f.sum(l, r) == accumulate(a.begin() + l, a.begin() + r, 0LL));
            assert(st.query(l, r) == *min_element(a.begin() + l, a.begin() + r));
            string w; for (int j = l; j < r; ++j) w += char('a' + a[j]); assert(ss.query(l, r) == w);
            assert(SparseTable(a).query(l, r) == *min_element(a.begin() + l, a.begin() + r));
            ll tot = f.prefix(n); if (tot) { ll k = 1 + rng() % tot; int j = 0; ll s = a[0]; while (s < k) s += a[++j]; assert(f.kth(k) == j); }
            int d = (int)(rng() % 21) - 10; lz.update(l, r, d); for (int j = l; j < r; ++j) b[j] += d;
            int l2 = rng() % n, r2 = l2 + 1 + rng() % (n - l2);
            assert(lz.query(l2, r2) == *max_element(b.begin() + l2, b.begin() + r2));
        }
        auto cs = countSmaller(a); for (int i = 0; i < n; ++i) { int c = 0; for (int j = i + 1; j < n; ++j) c += a[j] < a[i]; assert(cs[i] == c); }
        int k = 1 + rng() % 5, best = 0; vector<int> dp(n, 1);
        for (int i = 0; i < n; ++i) { for (int j = 0; j < i; ++j) if (a[j] < a[i] && a[i] - a[j] <= k) dp[i] = max(dp[i], dp[j] + 1); best = max(best, dp[i]); }
        assert(lengthOfLIS(a, k) == best);
    }
    puts("range queries: all tests passed");
}
