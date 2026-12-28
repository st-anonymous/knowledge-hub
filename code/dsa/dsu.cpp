#include <bits/stdc++.h>
using namespace std;

// ==== dsu
// Union-find with path compression (path halving) and union by size: near O(1) amortised per op.
struct DSU {
    vector<int> parent, sz; int components;
    explicit DSU(int n) : parent(n), sz(n, 1), components(n) { iota(parent.begin(), parent.end(), 0); }
    int find(int x) {
        while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; }   // path halving, no recursion
        return x;
    }
    bool unite(int a, int b) {
        a = find(a); b = find(b);
        if (a == b) return false;                               // already connected: this edge closes a cycle
        if (sz[a] < sz[b]) swap(a, b);
        parent[b] = a; sz[a] += sz[b]; --components;
        return true;
    }
    int size(int x) { return sz[find(x)]; }
};
// ==== redundant
// LC 684: the edge that closes the first cycle in an undirected graph.
vector<int> findRedundantConnection(const vector<vector<int>>& edges) {
    DSU d(edges.size() + 1);
    for (auto& e : edges) if (!d.unite(e[0], e[1])) return e;
    return {};
}
// ==== kruskal
// LC 1584: minimum spanning tree with Kruskal. Sort edges, add if they join two components.
int minCostConnectPoints(const vector<vector<int>>& p) {
    int n = p.size(); vector<tuple<int,int,int>> edges;
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j)
        edges.push_back({abs(p[i][0] - p[j][0]) + abs(p[i][1] - p[j][1]), i, j});
    sort(edges.begin(), edges.end());
    DSU d(n); int cost = 0, used = 0;
    for (auto [w, a, b] : edges) {
        if (d.unite(a, b)) { cost += w; if (++used == n - 1) break; }
    }
    return cost;
}
// ==== accounts
// LC 721: merge accounts sharing an email. Union emails, then group by root.
vector<vector<string>> accountsMerge(const vector<vector<string>>& accounts) {
    unordered_map<string,int> id; unordered_map<string,string> owner; vector<string> emails;
    for (auto& acc : accounts) for (size_t i = 1; i < acc.size(); ++i)
        if (!id.count(acc[i])) { id[acc[i]] = emails.size(); emails.push_back(acc[i]); owner[acc[i]] = acc[0]; }
    DSU d(emails.size());
    for (auto& acc : accounts) for (size_t i = 2; i < acc.size(); ++i) d.unite(id[acc[1]], id[acc[i]]);
    map<int, vector<string>> groups;
    for (size_t i = 0; i < emails.size(); ++i) groups[d.find(i)].push_back(emails[i]);
    vector<vector<string>> out;
    for (auto& [root, g] : groups) {
        sort(g.begin(), g.end());
        vector<string> row{owner[g[0]]}; row.insert(row.end(), g.begin(), g.end());
        out.push_back(row);
    }
    sort(out.begin(), out.end());
    return out;
}
// ==== islands-online
// LC 305: number of islands after each land addition. Online connectivity is where DSU beats BFS.
vector<int> numIslands2(int R, int C, const vector<pair<int,int>>& adds) {
    DSU d(R * C); vector<char> land(R * C, 0); vector<int> out; int count = 0;
    for (auto [r, c] : adds) {
        int id = r * C + c;
        if (!land[id]) {
            land[id] = 1; ++count;
            for (auto [dr, dc] : {pair{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                int nr = r + dr, nc = c + dc;
                if (nr >= 0 && nc >= 0 && nr < R && nc < C && land[nr * C + nc] && d.unite(id, nr * C + nc)) --count;
            }
        }
        out.push_back(count);
    }
    return out;
}
// ==== prim
// Prim's minimum spanning tree with a heap, O(E log V). Grow one tree: always add the cheapest edge that leaves it.
long long primMST(const vector<vector<pair<int,int>>>& adj) {   // adj[u] = {v, w}; returns -1 if disconnected
    int n = adj.size(), taken = 0; long long cost = 0;
    vector<char> in(n, 0); priority_queue<pair<int,int>, vector<pair<int,int>>, greater<>> pq; pq.push({0, 0});
    while (!pq.empty()) {
        auto [w, u] = pq.top(); pq.pop();
        if (in[u]) continue;                                    // stale entry
        in[u] = 1; cost += w; ++taken;
        for (auto [v, c] : adj[u]) if (!in[v]) pq.push({c, v});
    }
    return taken == n ? cost : -1;
}
// LC 1584 with array-based Prim: O(V^2) time, O(V) memory. Best for dense graphs, because no edge list is stored.
int minCostConnectPrim(const vector<vector<int>>& p) {
    int n = p.size(), cost = 0; vector<int> best(n, INT_MAX); vector<char> in(n, 0); best[0] = 0;
    for (int it = 0; it < n; ++it) {
        int u = -1; for (int i = 0; i < n; ++i) if (!in[i] && (u == -1 || best[i] < best[u])) u = i;
        in[u] = 1; cost += best[u];
        for (int v = 0; v < n; ++v) if (!in[v]) best[v] = min(best[v], abs(p[u][0] - p[v][0]) + abs(p[u][1] - p[v][1]));
    }
    return cost;
}
// ==== end

int main() {
    assert((findRedundantConnection({{1,2},{1,3},{2,3}}) == vector<int>{2,3}));
    assert((findRedundantConnection({{1,2},{2,3},{3,4},{1,4},{1,5}}) == vector<int>{1,4}));
    assert(minCostConnectPoints({{0,0},{2,2},{3,10},{5,2},{7,0}}) == 20);
    auto m = accountsMerge({{"John","johnsmith@mail.com","john_newyork@mail.com"},{"John","johnsmith@mail.com","john00@mail.com"},
                            {"Mary","mary@mail.com"},{"John","johnnybravo@mail.com"}});
    assert(m.size() == 3 && m[0].size() == 4 && m[0][0] == "John");
    assert((numIslands2(3, 3, {{0,0},{0,1},{1,2},{2,1},{1,1}}) == vector<int>{1,1,2,3,1}));
    assert((numIslands2(2, 2, {{0,0},{0,0}}) == vector<int>{1,1}));
    DSU d(5); d.unite(0,1); d.unite(3,4); assert(d.components == 3 && d.size(1) == 2 && d.find(0) == d.find(1));
    {
        mt19937 g(8);
        for (int it = 0; it < 200; ++it) {
            int n = 1 + g() % 10; vector<vector<int>> p(n); for (auto& q : p) q = {(int)(g() % 20), (int)(g() % 20)};
            vector<vector<pair<int,int>>> adj(n);
            for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) if (i != j) adj[i].push_back({j, abs(p[i][0] - p[j][0]) + abs(p[i][1] - p[j][1])});
            int k = minCostConnectPoints(p); assert(minCostConnectPrim(p) == k && primMST(adj) == k);
        }
        assert(primMST({{}, {}}) == -1);
    }
    puts("dsu: all tests passed");
}
