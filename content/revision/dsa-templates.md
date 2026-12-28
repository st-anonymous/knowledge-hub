# Revision: DSA templates and traps

One short template per pattern, plus the mistake that costs the most time. Cover the code, write it from memory, then compare. The [pattern sheet](#rev-dsa) tells you **which** pattern to use; each heading's link opens the full page.

## Arrays and hashing

[Array techniques](#dsa-array-page): Kadane, majority vote, Dutch flag, cyclic sort.

```cpp
int kadane(const vector<int>& a) { int cur = 0, best = INT_MIN; for (int x : a) best = max(best, cur = max(x, cur + x)); return best; }
int vote(const vector<int>& a) { int c = 0, v = 0; for (int x : a) { if (!v) c = x; v += x == c ? 1 : -1; } return c; }
void flag(vector<int>& a) {                                     // 0s, 1s, 2s in one pass
    for (int lo = 0, i = 0, hi = (int)a.size() - 1; i <= hi; )
        if (a[i] == 0) swap(a[lo++], a[i++]); else if (a[i] == 2) swap(a[i], a[hi--]); else ++i;
}
void cyclicSort(vector<int>& a) {                               // value v belongs at index v - 1
    int n = a.size();
    for (int i = 0; i < n; ++i) while (a[i] >= 1 && a[i] <= n && a[a[i] - 1] != a[i]) swap(a[i], a[a[i] - 1]);
}
```

- **Trap:** start Kadane's best at `INT_MIN`, not 0. Verify the vote if a majority is not guaranteed. In the Dutch flag, do not advance `i` after swapping with `hi`.

[Prefix sum plus hash map](#dsa-hashing):

```cpp
int countSum(const vector<int>& a, ll k) {                      // subarrays with sum k, negatives allowed
    unordered_map<ll,int> seen{{0, 1}}; ll pre = 0; int ans = 0;
    for (int x : a) { pre += x; if (auto it = seen.find(pre - k); it != seen.end()) ans += it->second; ++seen[pre]; }
    return ans;
}
```

- **Trap:** seed the map with `{0: 1}`, and query before inserting. For "longest", store the first index instead.

## Two pointers and sliding window

[Full page](#dsa-window)

```cpp
int longestAtMostK(const string& s, int k) {                    // longest substring with at most k distinct characters
    unordered_map<char,int> cnt; int best = 0;
    for (int l = 0, r = 0; r < (int)s.size(); ++r) {
        ++cnt[s[r]];
        while ((int)cnt.size() > k) { if (--cnt[s[l]] == 0) cnt.erase(s[l]); ++l; }
        best = max(best, r - l + 1);
    }
    return best;
}
```

- **Trap:** windows need a condition that only gets worse as the window grows. Sums with negatives do not qualify. "Exactly k" = at most k − at most (k − 1).

## Binary search

[Full page](#dsa-bsearch)

```cpp
template <class F> ll firstTrue(ll lo, ll hi, F ok) {           // ok: false...false true...true; hi + 1 if never true
    while (lo <= hi) { ll mid = lo + (hi - lo) / 2; if (ok(mid)) hi = mid - 1; else lo = mid + 1; }
    return lo;
}
```

- **Trap:** say why the predicate is monotonic. Use `long long` for the range and inside the predicate.

## Sorting

[Full page](#dsa-sorting-page). Know the merge step and the 3-way partition (the Dutch flag code above with a pivot).

| Need | Use |
|---|---|
| Stable, guaranteed, lists or disk | Merge sort |
| In place, fast on average | Quicksort with random pivot |
| O(1) space and guaranteed | Heapsort |
| Small integer keys | Counting or radix sort |
| Count pairs i < j by value | Count inside the merge step |

- **Trap:** comparators must be strict (`<`, never `<=`).

## Stacks, queues and design

[Monotonic stack](#dsa-mono-stack):

```cpp
vector<int> nextGreater(const vector<int>& a) {
    int n = a.size(); vector<int> nxt(n, n), st;
    for (int i = 0; i < n; ++i) { while (!st.empty() && a[st.back()] < a[i]) { nxt[st.back()] = i; st.pop_back(); } st.push_back(i); }
    return nxt;
}
```

- **Trap:** store indices. For contribution counting, use strict on one side and non-strict on the other.

[Stacks, queues and design](#dsa-stacks-page), in one line each:

- **Brackets:** push the expected closer, or push indices when you need lengths.
- **Min stack:** store (value, minimum so far).
- **Queue from two stacks:** refill `out` only when it is empty.
- **Calculator:** apply waiting operators while `prec(top) >= prec(current)`.
- **O(1) random pick with delete:** vector plus position map, swap with the last.
- **LRU:** map + doubly linked list. **LFU:** map + one list per frequency + `minFreq`.

## Linked lists

[Full page](#dsa-lists-page)

```cpp
ListNode* reverseList(ListNode* h) { ListNode* prev = nullptr; while (h) { auto nx = h->next; h->next = prev; prev = h; h = nx; } return prev; }
ListNode* middle(ListNode* h) { auto s = h, f = h; while (f && f->next) { s = s->next; f = f->next->next; } return s; }
```

- **Trap:** save `next` before you overwrite it. Use a dummy head whenever the head can change. Cycle start: after the meeting, move one pointer to the head and step both by one.

## Trees

[Full page](#dsa-trees-bst)

```cpp
int diameter(Node* root) {                                      // return one thing (height), update another (best)
    int best = 0;
    auto h = [&](auto&& self, Node* n) -> int {
        if (!n) return 0;
        int l = self(self, n->left), r = self(self, n->right);
        best = max(best, l + r); return 1 + max(l, r);
    };
    h(h, root); return best;
}
vector<int> inorder(Node* cur) {                                // explicit stack; BST iterator is the same loop
    vector<int> out; vector<Node*> st;
    while (cur || !st.empty()) {
        while (cur) { st.push_back(cur); cur = cur->left; }
        cur = st.back(); st.pop_back(); out.push_back(cur->val); cur = cur->right;
    }
    return out;
}
```

- **Trap:** say the recursion contract in one sentence first. Validate a BST with bounds, not only parent against child.
- **Many LCA or ancestor queries:** binary lifting, `up[k][v] = up[k-1][up[k-1][v]]`.
- **Answer for every root:** rerooting. **O(1) space in-order:** Morris.

## Heaps

[Full page](#dsa-heaps-topk)

```cpp
vector<int> kLargest(const vector<int>& a, int k) {             // min-heap of size k: the root is the weakest keeper
    priority_queue<int, vector<int>, greater<int>> pq;
    for (int x : a) { pq.push(x); if ((int)pq.size() > k) pq.pop(); }
    vector<int> out; while (!pq.empty()) { out.push_back(pq.top()); pq.pop(); }
    return out;
}
```

- **Trap:** top-k **largest** needs a **min**-heap. For one static k-th element, quickselect is O(n). Running median: two heaps whose sizes differ by at most 1.

## Graphs

[BFS, DFS, topological sort](#dsa-graphs-page):

```cpp
vector<int> topo(const vector<vector<int>>& g) {                // Kahn; shorter than n means there is a cycle
    int n = g.size(); vector<int> in(n, 0), order;
    for (auto& e : g) for (int v : e) ++in[v];
    for (int i = 0; i < n; ++i) if (!in[i]) order.push_back(i);
    for (size_t i = 0; i < order.size(); ++i) for (int v : g[order[i]]) if (--in[v] == 0) order.push_back(v);
    return order;
}
```

- **Trap:** in BFS, mark nodes when you push them. Loop over all start nodes, because the graph may be disconnected. Directed cycles need three colours or Kahn.

[Shortest paths](#dsa-paths-page):

```cpp
vector<ll> dijkstra(const vector<vector<pair<int,int>>>& g, int s) {
    vector<ll> dist(g.size(), LLONG_MAX); dist[s] = 0;
    priority_queue<pair<ll,int>, vector<pair<ll,int>>, greater<>> pq; pq.push({0, s});
    while (!pq.empty()) {
        auto [d, u] = pq.top(); pq.pop(); if (d > dist[u]) continue;            // stale
        for (auto [v, w] : g[u]) if (d + w < dist[v]) pq.push({dist[v] = d + w, v});
    }
    return dist;
}
```

- **Trap:** skip stale entries. No negative edges. At most k edges → Bellman-Ford with a copy per round. Weights 0 and 1 → deque. All pairs → Floyd-Warshall with k as the outer loop. One target plus an estimate → A*.

[Union-find](#dsa-union-find-page):

```cpp
struct DSU {
    vector<int> p, sz; explicit DSU(int n) : p(n), sz(n, 1) { iota(p.begin(), p.end(), 0); }
    int find(int x) { while (p[x] != x) x = p[x] = p[p[x]]; return x; }
    bool unite(int a, int b) { a = find(a); b = find(b); if (a == b) return false; if (sz[a] < sz[b]) swap(a, b); p[b] = a; sz[a] += sz[b]; return true; }
};
```

- **Trap:** compare roots, not parents. Minimum spanning tree: Kruskal = sort edges + union-find; Prim = Dijkstra with the single edge weight as key.

[Advanced graphs](#dsa-adv-graphs-page): low-link in one DFS.

```cpp
vector<pair<int,int>> bridges(const vector<vector<int>>& g) {   // simple undirected graph; SCC uses the same low-link idea
    int n = g.size(), t = 0; vector<int> tin(n, -1), low(n); vector<pair<int,int>> out;
    auto dfs = [&](auto&& self, int u, int p) -> void {
        tin[u] = low[u] = t++;
        for (int v : g[u]) {
            if (v == p) continue;
            if (tin[v] != -1) { low[u] = min(low[u], tin[v]); continue; }
            self(self, v, u); low[u] = min(low[u], low[v]);
            if (low[v] > tin[u]) out.push_back({u, v});
        }
    };
    for (int i = 0; i < n; ++i) if (tin[i] == -1) dfs(dfs, i, -1);
    return out;
}
```

- **Trap:** with parallel edges, skip the parent **edge**, not the parent node. SCC: relax only with nodes still on the stack, and pop a component when `low == tin`.
- **Euler path:** walk until stuck, add nodes on the way back, reverse. **Assignment:** bipartite matching. **Max flow = min cut.**

## Backtracking

[Full page](#dsa-backtracking-page)

```cpp
vector<vector<int>> subsetsUnique(vector<int> a) {
    sort(a.begin(), a.end()); vector<vector<int>> out; vector<int> cur;
    auto go = [&](auto&& self, int start) -> void {
        out.push_back(cur);
        for (int i = start; i < (int)a.size(); ++i) {
            if (i > start && a[i] == a[i - 1]) continue;        // same value already tried at this depth
            cur.push_back(a[i]); self(self, i + 1); cur.pop_back();
        }
    };
    go(go, 0); return out;
}
```

- **Trap:** undo exactly what you did. Duplicates: sort, then skip equal siblings (`i > start`). Permutations: skip a twin whose earlier copy is unused.

## Dynamic programming

[Part 1](#dsa-dp-core) and [part 2](#dsa-dp-advanced)

```cpp
int knapsack01(const vector<int>& w, const vector<int>& v, int cap) {
    vector<int> dp(cap + 1, 0);
    for (size_t i = 0; i < w.size(); ++i) for (int c = cap; c >= w[i]; --c) dp[c] = max(dp[c], dp[c - w[i]] + v[i]);   // upwards = reuse allowed
    return dp[cap];
}
int lis(const vector<int>& a) {
    vector<int> t; for (int x : a) { auto it = lower_bound(t.begin(), t.end(), x); if (it == t.end()) t.push_back(x); else *it = x; }
    return t.size();
}
int lcs(const string& a, const string& b) {
    vector<vector<int>> dp(a.size() + 1, vector<int>(b.size() + 1, 0));
    for (size_t i = 1; i <= a.size(); ++i) for (size_t j = 1; j <= b.size(); ++j)
        dp[i][j] = a[i-1] == b[j-1] ? dp[i-1][j-1] + 1 : max(dp[i-1][j], dp[i][j-1]);
    return dp[a.size()][b.size()];
}
```

| Shape | State | Order |
|---|---|---|
| 0/1 knapsack | `dp[capacity]` | Capacity **down** |
| Unbounded knapsack | `dp[capacity]` | Capacity **up**; coins outside = combinations, coins inside = permutations |
| Interval | `dp[l][r]`, choose the **last** action | Increasing length |
| Tree | Pair or tuple per node | Post-order |
| Bitmask | `dp[mask]` or `dp[mask][last]` | Increasing mask |
| Digit | Position, tight, started, property | Memoised recursion |
| Stock | One variable per mode | Day by day |
| Game | Best difference for the mover | Increasing length |
| Window maximum | `dp[i]` from the last k states | Monotonic deque |

- **Trap:** define the state in one sentence before the transition.

## Greedy and intervals

[Full page](#dsa-greedy-page)

```cpp
int maxNonOverlapping(vector<pair<int,int>> v) {                // sort by END, keep what starts after the last end
    sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second < b.second; });
    int kept = 0, end = INT_MIN; for (auto [s, e] : v) if (s >= end) { ++kept; end = e; }
    return kept;
}
```

- **Trap:** sort by **start** to merge, by **end** to select. Decide whether touching intervals overlap. If a small counterexample breaks the rule, use DP.

## Strings

[Tries](#dsa-tries-page) for prefixes of many words; [string algorithms](#dsa-strings-page) for the rest.

```cpp
int kmpFind(const string& s, const string& p) {                 // first match of a non-empty pattern, or -1
    vector<int> pi(p.size(), 0);
    for (int i = 1, k = 0; i < (int)p.size(); ++i) { while (k && p[i] != p[k]) k = pi[k - 1]; if (p[i] == p[k]) ++k; pi[i] = k; }
    for (int i = 0, k = 0; i < (int)s.size(); ++i) { while (k && s[i] != p[k]) k = pi[k - 1]; if (s[i] == p[k]) ++k; if (k == (int)p.size()) return i - k + 1; }
    return -1;
}
```

- **Shortest period:** `n - pi[n-1]`, a repeated block if it divides n.
- **Rolling hash:** `h[r] - h[l] * pw[r-l]`; use a random base and a 61-bit modulus.
- **Palindromes:** expand around 2n − 1 centres, O(n²). Manacher is O(n).
- **Trap:** put a separator between strings that you concatenate.

## Range queries

[Full page](#dsa-range-page)

```cpp
struct Fenwick {
    vector<ll> t; explicit Fenwick(int n) : t(n + 1, 0) {}
    void add(int i, ll d) { for (++i; i < (int)t.size(); i += i & -i) t[i] += d; }      // 0-based index
    ll prefix(int r) const { ll s = 0; for (; r; r -= r & -r) s += t[r]; return s; }    // sum of [0, r)
};
```

```cpp
struct MaxTree {
    int n; vector<int> t; explicit MaxTree(int n) : n(n), t(2 * n, INT_MIN) {}
    void set(int i, int v) { for (t[i += n] = v; i > 1; i >>= 1) t[i >> 1] = max(t[i], t[i ^ 1]); }
    int query(int l, int r) const {                             // [l, r)
        int best = INT_MIN;
        for (l += n, r += n; l < r; l >>= 1, r >>= 1) { if (l & 1) best = max(best, t[l++]); if (r & 1) best = max(best, t[--r]); }
        return best;
    }
};
```

- **Trap:** no updates means prefix sums (sum) or a sparse table (min, max). Range updates need lazy propagation: push before going down. Large values need coordinate compression.

## Bits and math

[Full page](#dsa-bits-page)

```cpp
ll powmod(ll b, ll e, ll m) { ll r = 1 % m; for (b %= m; e; e >>= 1, b = b * b % m) if (e & 1) r = r * b % m; return r; }
```

- `x & (x-1)` clears the lowest set bit, `x & -x` isolates it, `(s-1) & mask` steps to the next submask.
- Division modulo a prime p: multiply by `powmod(b, p-2, p)`.
- n around 40: meet in the middle. n around 10^18 with a recurrence: matrix power.
- **Trap:** `1 << i` overflows for i ≥ 31; use `1LL << i`.

:::note Tested
Source: `code/dsa/templates.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. The pattern templates are checked against brute force on 500 random inputs.
:::
