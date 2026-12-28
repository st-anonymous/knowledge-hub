#include <bits/stdc++.h>
using namespace std;

// ==== tarjan
// Strongly connected components (Tarjan), O(V + E). low[u] = smallest discovery time reachable from u's subtree within the stack.
// Components are numbered in reverse topological order: an edge between components goes from a higher id to a lower one.
struct SCC {
    const vector<vector<int>>& g; vector<int> tin, low, comp, st; int timer = 0, count = 0;
    explicit SCC(const vector<vector<int>>& g) : g(g), tin(g.size(), -1), low(g.size()), comp(g.size(), -1) {
        for (int i = 0; i < (int)g.size(); ++i) if (tin[i] == -1) dfs(i);
    }
    void dfs(int u) {
        tin[u] = low[u] = timer++; st.push_back(u);
        for (int v : g[u]) {
            if (tin[v] == -1) { dfs(v); low[u] = min(low[u], low[v]); }
            else if (comp[v] == -1) low[u] = min(low[u], tin[v]);   // v is still on the stack
        }
        if (low[u] == tin[u]) {                                 // u is the root of a component: pop it
            for (int v = -1; v != u; ) { v = st.back(); st.pop_back(); comp[v] = count; }
            ++count;
        }
    }
};
// ==== kosaraju
// Kosaraju: finish order on the graph, then DFS on the reversed graph in that order. Easier to remember, two passes.
vector<int> kosaraju(const vector<vector<int>>& g) {
    int n = g.size(); vector<vector<int>> rg(n);
    for (int u = 0; u < n; ++u) for (int v : g[u]) rg[v].push_back(u);
    vector<int> order, comp(n, -1); vector<char> seen(n, 0);
    auto dfs1 = [&](auto&& self, int u) -> void {
        seen[u] = 1; for (int v : g[u]) if (!seen[v]) self(self, v);
        order.push_back(u);
    };
    auto dfs2 = [&](auto&& self, int u, int c) -> void {
        comp[u] = c; for (int v : rg[u]) if (comp[v] == -1) self(self, v, c);
    };
    for (int i = 0; i < n; ++i) if (!seen[i]) dfs1(dfs1, i);
    int c = 0;
    for (int i = n - 1; i >= 0; --i) if (comp[order[i]] == -1) dfs2(dfs2, order[i], c++);
    return comp;
}
// ==== bridges
// LC 1192: bridges and articulation points of an undirected graph in one DFS.
struct CutFinder {
    vector<vector<pair<int,int>>> g; vector<int> tin, low; vector<pair<int,int>> bridges; vector<char> isCut; int timer = 0;
    CutFinder(int n, const vector<pair<int,int>>& edges) : g(n), tin(n, -1), low(n), isCut(n, 0) {
        for (int i = 0; i < (int)edges.size(); ++i) { auto [a, b] = edges[i]; g[a].push_back({b, i}); g[b].push_back({a, i}); }
        for (int i = 0; i < n; ++i) if (tin[i] == -1) dfs(i, -1);
    }
    void dfs(int u, int parentEdge) {
        tin[u] = low[u] = timer++; int children = 0;
        for (auto [v, id] : g[u]) {
            if (id == parentEdge) continue;                     // skip the edge, not the parent: parallel edges stay correct
            if (tin[v] != -1) { low[u] = min(low[u], tin[v]); continue; }
            ++children; dfs(v, id); low[u] = min(low[u], low[v]);
            if (low[v] > tin[u]) bridges.push_back({min(u, v), max(u, v)});      // v's side cannot get back to u
            if (parentEdge != -1 && low[v] >= tin[u]) isCut[u] = 1;              // v's side cannot get above u
        }
        if (parentEdge == -1 && children > 1) isCut[u] = 1;     // root: cut only with two or more DFS children
    }
};
// ==== euler
// LC 332: Euler path in a directed graph (Hierholzer): use every ticket once, smallest lexical order.
vector<string> findItinerary(const vector<pair<string,string>>& tickets) {
    unordered_map<string, priority_queue<string, vector<string>, greater<>>> g;
    for (auto& [a, b] : tickets) g[a].push(b);
    vector<string> st{"JFK"}, path;
    while (!st.empty()) {
        auto& out = g[st.back()];
        if (out.empty()) { path.push_back(st.back()); st.pop_back(); }           // stuck: this node ends the remaining path
        else { string nx = out.top(); out.pop(); st.push_back(nx); }
    }
    reverse(path.begin(), path.end());
    return path;
}
// ==== matching
// Maximum bipartite matching (Kuhn), O(V * E). Try to give u a partner; if taken, ask that partner to move.
int maxMatching(const vector<vector<int>>& adj, int rightSize) {   // adj[u] = right-side nodes u can take
    vector<int> owner(rightSize, -1); int matched = 0;
    for (int s = 0; s < (int)adj.size(); ++s) {
        vector<char> tried(rightSize, 0);
        auto place = [&](auto&& self, int u) -> bool {
            for (int v : adj[u]) {
                if (tried[v]) continue;
                tried[v] = 1;
                if (owner[v] == -1 || self(self, owner[v])) { owner[v] = u; return true; }
            }
            return false;
        };
        matched += place(place, s);
    }
    return matched;
}
// ==== maxflow
// Maximum flow (Dinic), O(V^2 * E) worst case, much faster in practice. BFS builds levels, DFS sends flow along them.
struct Dinic {
    struct Edge { int to; long long cap; };
    vector<Edge> e; vector<vector<int>> g; vector<int> level, it;
    explicit Dinic(int n) : g(n), level(n), it(n) {}
    void addEdge(int u, int v, long long cap) {                 // edge i and its reverse i ^ 1 are neighbours in e
        g[u].push_back(e.size()); e.push_back({v, cap});
        g[v].push_back(e.size()); e.push_back({u, 0});
    }
    bool bfs(int s, int t) {
        fill(level.begin(), level.end(), -1); level[s] = 0; queue<int> q; q.push(s);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            for (int id : g[u]) if (e[id].cap > 0 && level[e[id].to] == -1) { level[e[id].to] = level[u] + 1; q.push(e[id].to); }
        }
        return level[t] != -1;
    }
    long long dfs(int u, int t, long long limit) {
        if (u == t || limit == 0) return limit;
        for (int& i = it[u]; i < (int)g[u].size(); ++i) {       // it[u] never goes back within one phase
            int id = g[u][i], v = e[id].to;
            if (level[v] != level[u] + 1) continue;
            if (long long f = dfs(v, t, min(limit, e[id].cap)); f > 0) { e[id].cap -= f; e[id ^ 1].cap += f; return f; }
        }
        return 0;
    }
    long long maxFlow(int s, int t) {
        long long total = 0;
        while (bfs(s, t)) {
            fill(it.begin(), it.end(), 0);
            while (long long f = dfs(s, t, LLONG_MAX)) total += f;
        }
        return total;
    }
};
// ==== end

int main() {
    mt19937 rng(13);
    assert((findItinerary({{"MUC","LHR"},{"JFK","MUC"},{"SFO","SJC"},{"LHR","SFO"}}) == vector<string>{"JFK","MUC","LHR","SFO","SJC"}));
    assert((findItinerary({{"JFK","KUL"},{"JFK","NRT"},{"NRT","JFK"}}) == vector<string>{"JFK","NRT","JFK","KUL"}));
    for (int it = 0; it < 500; ++it) {
        int n = 1 + rng() % 8, m = rng() % 14;
        vector<vector<int>> g(n); vector<vector<char>> reach(n, vector<char>(n, 0));
        for (int i = 0; i < n; ++i) reach[i][i] = 1;
        for (int i = 0; i < m; ++i) { int a = rng() % n, b = rng() % n; g[a].push_back(b); reach[a][b] = 1; }
        for (int k = 0; k < n; ++k) for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) reach[i][j] |= reach[i][k] && reach[k][j];
        SCC s(g); auto kc = kosaraju(g);
        for (int i = 0; i < n; ++i) { for (int j = 0; j < n; ++j) { bool same = reach[i][j] && reach[j][i]; assert((s.comp[i] == s.comp[j]) == same && (kc[i] == kc[j]) == same); }
            for (int v : g[i]) assert(s.comp[i] >= s.comp[v] && kc[i] <= kc[v]); }
        // bridges and cut vertices by removal
        vector<pair<int,int>> ed; for (int i = 0; i < m; ++i) { int a = rng() % n, b = rng() % n; if (a != b) ed.push_back({a, b}); }
        auto comps = [&](int skipE, int skipV) { vector<int> p(n); iota(p.begin(), p.end(), 0); auto f = [&](auto&& self, int x) -> int { return p[x] == x ? x : p[x] = self(self, p[x]); };
            int c = n - (skipV >= 0); for (int i = 0; i < (int)ed.size(); ++i) { auto [a, b] = ed[i]; if (i == skipE || a == skipV || b == skipV) continue; a = f(f, a); b = f(f, b); if (a != b) { p[a] = b; --c; } } return c; };
        CutFinder cf(n, ed); multiset<pair<int,int>> want, got(cf.bridges.begin(), cf.bridges.end()); int base = comps(-1, -1);
        for (int i = 0; i < (int)ed.size(); ++i) if (comps(i, -1) > base) want.insert(minmax(ed[i].first, ed[i].second));
        assert(want == got);
        for (int v = 0; v < n; ++v) assert((comps(-1, v) > base) == (bool)cf.isCut[v]);
        // matching = max flow = brute force
        int L = 1 + rng() % 5, R = 1 + rng() % 5; vector<vector<int>> adj(L); Dinic d(L + R + 2);
        for (int u = 0; u < L; ++u) { d.addEdge(L + R, u, 1); for (int v = 0; v < R; ++v) if (rng() % 3 == 0) { adj[u].push_back(v); d.addEdge(u, L + v, 1); } }
        for (int v = 0; v < R; ++v) d.addEdge(L + v, L + R + 1, 1);
        auto brute = [&](auto&& self, int u, int used) -> int { if (u == L) return 0; int b = self(self, u + 1, used); for (int v : adj[u]) if (!(used >> v & 1)) b = max(b, 1 + self(self, u + 1, used | 1 << v)); return b; };
        int mm = maxMatching(adj, R); assert(mm == brute(brute, 0, 0) && mm == d.maxFlow(L + R, L + R + 1));
        // max flow = min cut by enumeration, random capacities
        Dinic f(n + 1); vector<array<int,3>> ce; for (int i = 0; i < m; ++i) { int a = rng() % (n + 1), b = rng() % (n + 1), c = rng() % 10; if (a != b) { ce.push_back({a, b, c}); f.addEdge(a, b, c); } }
        long long cut = LLONG_MAX; for (int S = 0; S < 1 << (n + 1); ++S) if ((S & 1) && !(S >> n & 1)) { long long c = 0; for (auto [a, b, w] : ce) if ((S >> a & 1) && !(S >> b & 1)) c += w; cut = min(cut, c); }
        assert(f.maxFlow(0, n) == cut);
    }
    puts("advanced graphs: all tests passed");
}
