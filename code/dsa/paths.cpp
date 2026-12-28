#include <bits/stdc++.h>
using namespace std;
using ll = long long;
const ll INF = LLONG_MAX / 4;

// ==== dijkstra
// Dijkstra with a min-heap and lazy deletion: O((V + E) log V). Non-negative weights only.
vector<ll> dijkstra(int n, const vector<vector<pair<int,int>>>& adj, int src) {
    vector<ll> dist(n, INF); dist[src] = 0;
    priority_queue<pair<ll,int>, vector<pair<ll,int>>, greater<>> pq; pq.push({0, src});
    while (!pq.empty()) {
        auto [d, u] = pq.top(); pq.pop();
        if (d > dist[u]) continue;                              // stale entry
        for (auto [v, w] : adj[u])
            if (d + w < dist[v]) { dist[v] = d + w; pq.push({dist[v], v}); }
    }
    return dist;
}
// ==== network-delay
// LC 743: time for a signal to reach all nodes = max shortest distance.
int networkDelayTime(const vector<vector<int>>& times, int n, int k) {
    vector<vector<pair<int,int>>> adj(n);
    for (auto& t : times) adj[t[0] - 1].push_back({t[1] - 1, t[2]});
    auto d = dijkstra(n, adj, k - 1);
    ll mx = *max_element(d.begin(), d.end());
    return mx >= INF ? -1 : (int)mx;
}
// ==== min-effort
// LC 1631: minimise the maximum edge on the path. Dijkstra works for any monotone path cost (here: max).
int minimumEffortPath(const vector<vector<int>>& h) {
    int R = h.size(), C = h[0].size();
    vector<vector<int>> best(R, vector<int>(C, INT_MAX)); best[0][0] = 0;
    priority_queue<tuple<int,int,int>, vector<tuple<int,int,int>>, greater<>> pq; pq.push({0, 0, 0});
    int dr[] = {1,-1,0,0}, dc[] = {0,0,1,-1};
    while (!pq.empty()) {
        auto [e, r, c] = pq.top(); pq.pop();
        if (r == R - 1 && c == C - 1) return e;
        if (e > best[r][c]) continue;
        for (int d = 0; d < 4; ++d) {
            int nr = r + dr[d], nc = c + dc[d];
            if (nr < 0 || nc < 0 || nr >= R || nc >= C) continue;
            int ne = max(e, abs(h[nr][nc] - h[r][c]));
            if (ne < best[nr][nc]) { best[nr][nc] = ne; pq.push({ne, nr, nc}); }
        }
    }
    return 0;
}
// ==== bellman-k-stops
// LC 787: cheapest flight with at most k stops. Bellman-Ford limited to k+1 rounds; copy per round.
int findCheapestPrice(int n, const vector<vector<int>>& flights, int src, int dst, int k) {
    vector<ll> dist(n, INF); dist[src] = 0;
    for (int round = 0; round <= k; ++round) {
        vector<ll> next = dist;                                 // use last round's values only
        for (auto& f : flights)
            if (dist[f[0]] < INF && dist[f[0]] + f[2] < next[f[1]]) next[f[1]] = dist[f[0]] + f[2];
        dist = next;
    }
    return dist[dst] >= INF ? -1 : (int)dist[dst];
}
// ==== zero-one-bfs
// 0-1 BFS: edges of weight 0 go to the front of the deque, weight 1 to the back. O(V + E).
// LC 1368 shape: min cost to make a valid path in a grid of arrows (following an arrow costs 0, changing it costs 1).
int minCostGrid(const vector<vector<int>>& g) {
    int R = g.size(), C = g[0].size();
    int dr[] = {0, 0, 0, 1, -1}, dc[] = {0, 1, -1, 0, 0};        // 1 right, 2 left, 3 down, 4 up
    vector<vector<int>> dist(R, vector<int>(C, INT_MAX)); dist[0][0] = 0;
    deque<pair<int,int>> dq; dq.push_back({0, 0});
    while (!dq.empty()) {
        auto [r, c] = dq.front(); dq.pop_front();
        for (int d = 1; d <= 4; ++d) {
            int nr = r + dr[d], nc = c + dc[d], w = (g[r][c] == d) ? 0 : 1;
            if (nr < 0 || nc < 0 || nr >= R || nc >= C || dist[r][c] + w >= dist[nr][nc]) continue;
            dist[nr][nc] = dist[r][c] + w;
            w == 0 ? dq.push_front({nr, nc}) : dq.push_back({nr, nc});
        }
    }
    return dist[R - 1][C - 1];
}
// ==== floyd
// Floyd-Warshall: all pairs in O(V^3). Fine for V up to ~400. LC 1334 shape.
vector<vector<ll>> floyd(int n, const vector<array<int,3>>& edges) {
    vector<vector<ll>> d(n, vector<ll>(n, INF));
    for (int i = 0; i < n; ++i) d[i][i] = 0;
    for (auto [u, v, w] : edges) { d[u][v] = min<ll>(d[u][v], w); d[v][u] = min<ll>(d[v][u], w); }
    for (int k = 0; k < n; ++k)                                 // k must be the outer loop
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (d[i][k] + d[k][j] < d[i][j]) d[i][j] = d[i][k] + d[k][j];
    return d;
}
// ==== astar
// A* on a grid of walls ('#'): Dijkstra ordered by g + h, where h (Manhattan distance) never overestimates the rest.
int aStar(const vector<string>& g, pair<int,int> s, pair<int,int> t) {
    int R = g.size(), C = g[0].size();
    auto h = [&](int r, int c) { return abs(r - t.first) + abs(c - t.second); };
    vector<vector<int>> dist(R, vector<int>(C, INT_MAX)); dist[s.first][s.second] = 0;
    priority_queue<array<int,4>, vector<array<int,4>>, greater<>> pq; pq.push({h(s.first, s.second), 0, s.first, s.second});
    while (!pq.empty()) {
        auto [f, d, r, c] = pq.top(); pq.pop();
        if (pair{r, c} == t) return d;                          // first time the goal is popped, d is optimal
        if (d > dist[r][c]) continue;
        for (auto [dr, dc] : {pair{1,0}, {-1,0}, {0,1}, {0,-1}}) {
            int nr = r + dr, nc = c + dc;
            if (nr < 0 || nc < 0 || nr >= R || nc >= C || g[nr][nc] == '#' || d + 1 >= dist[nr][nc]) continue;
            dist[nr][nc] = d + 1; pq.push({d + 1 + h(nr, nc), d + 1, nr, nc});
        }
    }
    return -1;
}
// ==== end

int main() {
    assert(networkDelayTime({{2,1,1},{2,3,1},{3,4,1}}, 4, 2) == 2);
    assert(networkDelayTime({{1,2,1}}, 2, 2) == -1);
    assert(minimumEffortPath({{1,2,2},{3,8,2},{5,3,5}}) == 2);
    assert(minimumEffortPath({{1,2,1,1,1},{1,2,1,2,1},{1,2,1,2,1},{1,2,1,2,1},{1,1,1,2,1}}) == 0);
    assert(findCheapestPrice(4, {{0,1,100},{1,2,100},{2,0,100},{1,3,600},{2,3,200}}, 0, 3, 1) == 700);
    assert(findCheapestPrice(3, {{0,1,100},{1,2,100},{0,2,500}}, 0, 2, 0) == 500);
    assert(minCostGrid({{1,1,1,1},{2,2,2,2},{1,1,1,1},{2,2,2,2}}) == 3);
    assert(minCostGrid({{1,1,3},{3,2,2},{1,1,4}}) == 0);
    auto d = floyd(4, {{0,1,3},{1,2,1},{1,3,4},{2,3,1}});
    assert(d[0][3] == 5 && d[3][0] == 5 && d[0][2] == 4);
    // Dijkstra vs Floyd on random graphs
    mt19937 rng(3);
    for (int it = 0; it < 50; ++it) {
        int n = 2 + rng() % 12; vector<array<int,3>> es; vector<vector<pair<int,int>>> adj(n);
        for (int e = 0; e < n * 2; ++e) { int u = rng() % n, v = rng() % n, w = rng() % 20; es.push_back({u, v, w}); adj[u].push_back({v, w}); adj[v].push_back({u, w}); }
        auto f = floyd(n, es);
        for (int s = 0; s < n; ++s) { auto dj = dijkstra(n, adj, s); for (int t = 0; t < n; ++t) assert(dj[t] == f[s][t]); }
    }
    {
        mt19937 gen(6);
        for (int it = 0; it < 300; ++it) {
            int R = 1 + gen() % 6, C = 1 + gen() % 6; vector<string> g(R, string(C, '.'));
            for (auto& row : g) for (char& ch : row) if (gen() % 3 == 0) ch = '#';
            pair<int,int> s{gen() % R, gen() % C}, t{gen() % R, gen() % C}; g[s.first][s.second] = g[t.first][t.second] = '.';
            vector<vector<int>> d(R, vector<int>(C, -1)); queue<pair<int,int>> q; q.push(s); d[s.first][s.second] = 0;
            while (!q.empty()) { auto [r, c] = q.front(); q.pop(); for (auto [dr, dc] : {pair{1,0}, {-1,0}, {0,1}, {0,-1}}) { int nr = r + dr, nc = c + dc;
                if (nr < 0 || nc < 0 || nr >= R || nc >= C || g[nr][nc] == '#' || d[nr][nc] != -1) continue;
                d[nr][nc] = d[r][c] + 1; q.push({nr, nc}); } }
            assert(aStar(g, s, t) == d[t.first][t.second]);
        }
    }
    puts("paths: all tests passed");
}
