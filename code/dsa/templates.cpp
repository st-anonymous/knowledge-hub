// Short templates for the revision page. Full, commented versions live in the per-pattern files next to this one.
#include <bits/stdc++.h>
using namespace std;
using ll = long long;
struct ListNode { int val; ListNode* next = nullptr; ListNode(int v) : val(v) {} };
struct Node { int val; Node *left = nullptr, *right = nullptr; Node(int v) : val(v) {} };

// ==== prefix
int countSum(const vector<int>& a, ll k) {                      // subarrays with sum k, negatives allowed
    unordered_map<ll,int> seen{{0, 1}}; ll pre = 0; int ans = 0;
    for (int x : a) { pre += x; if (auto it = seen.find(pre - k); it != seen.end()) ans += it->second; ++seen[pre]; }
    return ans;
}
// ==== window
int longestAtMostK(const string& s, int k) {                    // longest substring with at most k distinct characters
    unordered_map<char,int> cnt; int best = 0;
    for (int l = 0, r = 0; r < (int)s.size(); ++r) {
        ++cnt[s[r]];
        while ((int)cnt.size() > k) { if (--cnt[s[l]] == 0) cnt.erase(s[l]); ++l; }
        best = max(best, r - l + 1);
    }
    return best;
}
// ==== arrays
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
// ==== bsearch
template <class F> ll firstTrue(ll lo, ll hi, F ok) {           // ok: false...false true...true; hi + 1 if never true
    while (lo <= hi) { ll mid = lo + (hi - lo) / 2; if (ok(mid)) hi = mid - 1; else lo = mid + 1; }
    return lo;
}
// ==== monostack
vector<int> nextGreater(const vector<int>& a) {
    int n = a.size(); vector<int> nxt(n, n), st;
    for (int i = 0; i < n; ++i) { while (!st.empty() && a[st.back()] < a[i]) { nxt[st.back()] = i; st.pop_back(); } st.push_back(i); }
    return nxt;
}
// ==== list
ListNode* reverseList(ListNode* h) { ListNode* prev = nullptr; while (h) { auto nx = h->next; h->next = prev; prev = h; h = nx; } return prev; }
ListNode* middle(ListNode* h) { auto s = h, f = h; while (f && f->next) { s = s->next; f = f->next->next; } return s; }
// ==== tree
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
// ==== heap
vector<int> kLargest(const vector<int>& a, int k) {             // min-heap of size k: the root is the weakest keeper
    priority_queue<int, vector<int>, greater<int>> pq;
    for (int x : a) { pq.push(x); if ((int)pq.size() > k) pq.pop(); }
    vector<int> out; while (!pq.empty()) { out.push_back(pq.top()); pq.pop(); }
    return out;
}
// ==== topo
vector<int> topo(const vector<vector<int>>& g) {                // Kahn; shorter than n means there is a cycle
    int n = g.size(); vector<int> in(n, 0), order;
    for (auto& e : g) for (int v : e) ++in[v];
    for (int i = 0; i < n; ++i) if (!in[i]) order.push_back(i);
    for (size_t i = 0; i < order.size(); ++i) for (int v : g[order[i]]) if (--in[v] == 0) order.push_back(v);
    return order;
}
// ==== dijkstra
vector<ll> dijkstra(const vector<vector<pair<int,int>>>& g, int s) {
    vector<ll> dist(g.size(), LLONG_MAX); dist[s] = 0;
    priority_queue<pair<ll,int>, vector<pair<ll,int>>, greater<>> pq; pq.push({0, s});
    while (!pq.empty()) {
        auto [d, u] = pq.top(); pq.pop(); if (d > dist[u]) continue;            // stale
        for (auto [v, w] : g[u]) if (d + w < dist[v]) pq.push({dist[v] = d + w, v});
    }
    return dist;
}
// ==== dsu
struct DSU {
    vector<int> p, sz; explicit DSU(int n) : p(n), sz(n, 1) { iota(p.begin(), p.end(), 0); }
    int find(int x) { while (p[x] != x) x = p[x] = p[p[x]]; return x; }
    bool unite(int a, int b) { a = find(a); b = find(b); if (a == b) return false; if (sz[a] < sz[b]) swap(a, b); p[b] = a; sz[a] += sz[b]; return true; }
};
// ==== lowlink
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
// ==== backtrack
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
// ==== dp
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
// ==== intervals
int maxNonOverlapping(vector<pair<int,int>> v) {                // sort by END, keep what starts after the last end
    sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second < b.second; });
    int kept = 0, end = INT_MIN; for (auto [s, e] : v) if (s >= end) { ++kept; end = e; }
    return kept;
}
// ==== kmp
int kmpFind(const string& s, const string& p) {                 // first match of a non-empty pattern, or -1
    vector<int> pi(p.size(), 0);
    for (int i = 1, k = 0; i < (int)p.size(); ++i) { while (k && p[i] != p[k]) k = pi[k - 1]; if (p[i] == p[k]) ++k; pi[i] = k; }
    for (int i = 0, k = 0; i < (int)s.size(); ++i) { while (k && s[i] != p[k]) k = pi[k - 1]; if (s[i] == p[k]) ++k; if (k == (int)p.size()) return i - k + 1; }
    return -1;
}
// ==== fenwick
struct Fenwick {
    vector<ll> t; explicit Fenwick(int n) : t(n + 1, 0) {}
    void add(int i, ll d) { for (++i; i < (int)t.size(); i += i & -i) t[i] += d; }      // 0-based index
    ll prefix(int r) const { ll s = 0; for (; r; r -= r & -r) s += t[r]; return s; }    // sum of [0, r)
};
// ==== segtree
struct MaxTree {
    int n; vector<int> t; explicit MaxTree(int n) : n(n), t(2 * n, INT_MIN) {}
    void set(int i, int v) { for (t[i += n] = v; i > 1; i >>= 1) t[i >> 1] = max(t[i], t[i ^ 1]); }
    int query(int l, int r) const {                             // [l, r)
        int best = INT_MIN;
        for (l += n, r += n; l < r; l >>= 1, r >>= 1) { if (l & 1) best = max(best, t[l++]); if (r & 1) best = max(best, t[--r]); }
        return best;
    }
};
// ==== math
ll powmod(ll b, ll e, ll m) { ll r = 1 % m; for (b %= m; e; e >>= 1, b = b * b % m) if (e & 1) r = r * b % m; return r; }
// ==== end

int main() {
    mt19937 rng(17);
    assert(diameter(nullptr) == 0 && powmod(2, 10, 1000) == 24);
    for (int it = 0; it < 500; ++it) {
        int n = 1 + rng() % 9; vector<int> a(n); for (int& x : a) x = (int)(rng() % 7) - 3;
        int cnt = 0, best = INT_MIN; for (int i = 0; i < n; ++i) for (int j = i, s = 0; j < n; ++j) { s += a[j]; cnt += s == 2; best = max(best, s); }
        assert(countSum(a, 2) == cnt && kadane(a) == best);
        for (int v : a) if (count(a.begin(), a.end(), v) > n / 2) assert(vote(a) == v);
        vector<int> f(n); for (int& x : f) x = rng() % 3; auto g = f; flag(f); assert(is_sorted(f.begin(), f.end()) && is_permutation(f.begin(), f.end(), g.begin()));
        auto cs = a; cyclicSort(cs); assert(is_permutation(cs.begin(), cs.end(), a.begin())); for (int v = 1; v <= n; ++v) assert((cs[v - 1] == v) == (count(a.begin(), a.end(), v) > 0));
        auto ng = nextGreater(a); for (int i = 0; i < n; ++i) { int j = i + 1; while (j < n && a[j] <= a[i]) ++j; assert(ng[i] == j); }
        auto s = a; sort(s.begin(), s.end()); int x = (int)(rng() % 9) - 4;
        assert(firstTrue(0, n - 1, [&](ll i) { return s[i] >= x; }) == lower_bound(s.begin(), s.end(), x) - s.begin());
        int k = 1 + rng() % n; assert(kLargest(a, k) == vector<int>(s.end() - k, s.end()));
        // strings
        auto rnd = [&](int m) { string z; while (m--) z += char('a' + rng() % 3); return z; };
        string p = rnd(n), q = rnd(1 + rng() % 3); auto pos = p.find(q); assert(kmpFind(p, q) == (pos == string::npos ? -1 : (int)pos));
        int w = 0; for (int i = 0; i < n; ++i) for (int j = i; j < n; ++j) if (set<char>(p.begin() + i, p.begin() + j + 1).size() <= 2) w = max(w, j - i + 1);
        assert(longestAtMostK(p, 2) == w);
        // subsets: LIS, LCS, knapsack, unique subsets, intervals
        set<vector<int>> subs; int bl = 0, bk = 0, bc = 0, bi = 0; vector<int> wt(n), val(n); vector<pair<int,int>> iv(n);
        for (int i = 0; i < n; ++i) { wt[i] = 1 + rng() % 5; val[i] = rng() % 10; int st = rng() % 10; iv[i] = {st, st + 1 + (int)(rng() % 5)}; }
        for (int m = 0; m < 1 << n; ++m) {
            vector<int> sub; int W = 0, V = 0; string z; vector<pair<int,int>> pick;
            for (int i = 0; i < n; ++i) if (m >> i & 1) { sub.push_back(a[i]); W += wt[i]; V += val[i]; z += p[i]; pick.push_back(iv[i]); }
            if (adjacent_find(sub.begin(), sub.end(), greater_equal<>()) == sub.end()) bl = max<int>(bl, sub.size());
            size_t j = 0; for (char c : p.substr(n / 2) + q) if (j < z.size() && z[j] == c) ++j;
            if (j == z.size()) bc = max<int>(bc, z.size());
            if (W <= 8) bk = max(bk, V);
            sort(pick.begin(), pick.end()); bool ok = true; for (size_t i = 1; i < pick.size(); ++i) ok &= pick[i].first >= pick[i - 1].second; if (ok) bi = max<int>(bi, pick.size());
            sort(sub.begin(), sub.end()); subs.insert(sub);
        }
        assert(lis(a) == bl && knapsack01(wt, val, 8) == bk && lcs(p, p.substr(n / 2) + q) == bc && maxNonOverlapping(iv) == bi);
        auto su = subsetsUnique(a); assert(su.size() == subs.size() && set<vector<int>>(su.begin(), su.end()) == subs);
        // list
        vector<ListNode> nodes; for (int v : a) nodes.emplace_back(v); for (int i = 0; i + 1 < n; ++i) nodes[i].next = &nodes[i + 1];
        assert(middle(&nodes[0]) == &nodes[n / 2]); auto h = reverseList(&nodes[0]); for (int i = n - 1; i >= 0; --i, h = h->next) assert(h->val == a[i]); assert(!h);
        // tree with random shape: node i hangs under an earlier node
        vector<Node> tn; tn.reserve(n); tn.emplace_back(0); vector<vector<int>> d(n, vector<int>(n, 99)); vector<vector<int>> ug(n);
        for (int i = 1; i < n; ++i) { tn.emplace_back(i); for (int u = rng() % i; ; u = (u + 1) % i) { auto& slot = rng() % 2 ? tn[u].left : tn[u].right; if (!slot) { slot = &tn[i]; d[u][i] = d[i][u] = 1; ug[u].push_back(i); ug[i].push_back(u); break; } } }
        for (int i = 0; i < n; ++i) d[i][i] = 0;
        for (int m = 0; m < n; ++m) for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) d[i][j] = min(d[i][j], d[i][m] + d[m][j]);
        int dia = 0; for (auto& r : d) dia = max(dia, *max_element(r.begin(), r.end())); assert(diameter(&tn[0]) == dia && (int)bridges(ug).size() == n - 1);
        vector<int> rec; auto ino = [&](auto&& self, Node* u) -> void { if (u) { self(self, u->left); rec.push_back(u->val); self(self, u->right); } }; ino(ino, &tn[0]); assert(inorder(&tn[0]) == rec);
        // graph: dijkstra vs floyd, topo, bridges vs DSU component count
        vector<vector<pair<int,int>>> wg(n); vector<vector<int>> dg(n), sg(n); vector<vector<ll>> fw(n, vector<ll>(n, LLONG_MAX / 4)); set<pair<int,int>> es;
        for (int i = 0; i < n; ++i) fw[i][i] = 0;
        for (int e = 0; e < 12; ++e) { int u = rng() % n, v = rng() % n, c = rng() % 9; if (u == v) continue; wg[u].push_back({v, c}); dg[u].push_back(v); fw[u][v] = min<ll>(fw[u][v], c); if (es.insert(minmax(u, v)).second) { sg[u].push_back(v); sg[v].push_back(u); } }
        for (int m = 0; m < n; ++m) for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) fw[i][j] = min(fw[i][j], fw[i][m] + fw[m][j]);
        auto dj = dijkstra(wg, 0); for (int i = 0; i < n; ++i) assert(dj[i] == LLONG_MAX ? fw[0][i] >= LLONG_MAX / 4 : dj[i] == fw[0][i]);
        bool cyc = false; for (int i = 0; i < n; ++i) for (int v : dg[i]) cyc |= fw[v][i] < LLONG_MAX / 4;
        auto ord = topo(dg); assert(((int)ord.size() < n) == cyc);
        auto comps = [&](pair<int,int> skip) { DSU u(n); int c = n; for (auto e : es) if (e != skip) c -= u.unite(e.first, e.second); return c; };
        set<pair<int,int>> br; for (auto e : es) if (comps(e) > comps({-1, -1})) br.insert(e);
        set<pair<int,int>> got; for (auto [u, v] : bridges(sg)) got.insert(minmax(u, v)); assert(got == br);
        // range structures
        Fenwick fw2(n); MaxTree mt(n); vector<int> b(n, 0); for (int i = 0; i < n; ++i) mt.set(i, 0);
        for (int op = 0; op < 20; ++op) { int i = rng() % n, v = rng() % 50; fw2.add(i, v - b[i]); b[i] = v; mt.set(i, v); int l = rng() % n, r = l + 1 + rng() % (n - l);
            assert(fw2.prefix(r) - fw2.prefix(l) == accumulate(b.begin() + l, b.begin() + r, 0LL) && mt.query(l, r) == *max_element(b.begin() + l, b.begin() + r)); }
    }
    puts("templates: all tests passed");
}
