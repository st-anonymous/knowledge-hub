# Shortest paths

Pick the algorithm from the edge weights, not from habit. Most interview problems are Dijkstra in disguise (sometimes with a non-additive cost or an extra state dimension); a few need Bellman-Ford because of a constraint on the number of edges; 0-1 BFS is the elegant answer when weights are only 0 and 1.

| Weights | Algorithm | Complexity |
|---|---|---|
| All equal | BFS ([graphs](#dsa-graphs-page)) | O(V + E) |
| 0 or 1 | 0-1 BFS with a deque | O(V + E) |
| Non-negative | Dijkstra with a heap | O((V + E) log V) |
| Negative edges, or "at most k edges" | Bellman-Ford; if one more round after V − 1 still improves something, there is a negative cycle | O(V × E) or O(k × E) |
| Single target with a distance estimate | A* | At most Dijkstra's with a consistent estimate |
| All pairs, small V (≤ 400) | Floyd-Warshall | O(V³) |
| DAG | Topological order + relax | O(V + E), negative weights fine |

## Dijkstra with lazy deletion

C++ `priority_queue` has no decrease-key, so push a new entry and skip stale ones on pop. This is the standard competitive and interview form.

```cpp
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
```

```cpp
// LC 743: time for a signal to reach all nodes = max shortest distance.
int networkDelayTime(const vector<vector<int>>& times, int n, int k) {
    vector<vector<pair<int,int>>> adj(n);
    for (auto& t : times) adj[t[0] - 1].push_back({t[1] - 1, t[2]});
    auto d = dijkstra(n, adj, k - 1);
    ll mx = *max_element(d.begin(), d.end());
    return mx >= INF ? -1 : (int)mx;
}
```

## Dijkstra on a non-additive cost (LC 1631)

Dijkstra works whenever extending a path never makes its cost smaller (max of edges, product of probabilities ≤ 1 with max-heap, time with waiting). Here the cost is the maximum step on the path. Binary search on the answer + BFS also works ([binary search](#dsa-bsearch)).

```cpp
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
```

## Bellman-Ford with a stop limit (LC 787)

Plain Dijkstra fails here because a cheaper path with more stops can block a pricier path with fewer. Running k+1 rounds of relaxation over a **copy** of the previous round limits paths to k+1 edges. (Dijkstra over state (node, stops used) also works.)

```cpp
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
```

## 0-1 BFS (LC 1368)

```cpp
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
```

## Floyd-Warshall

```cpp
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
```

## A*: Dijkstra with a direction

When there is one target and you can estimate the remaining distance, order the heap by `g + h`: the cost so far plus the estimate. If h never overestimates (**admissible**), the result is optimal. If it also never drops by more than the edge cost (**consistent**), each node is expanded at most once. With h = 0 it is plain Dijkstra.

```cpp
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
```

Use Manhattan distance for 4 directions, Chebyshev for 8 directions of equal cost, and straight-line distance for roads.

## Pitfalls

- **Negative edges break Dijkstra** (a settled node might later get cheaper).
- **Overflow:** use `long long` and an INF that survives `INF + w` (`LLONG_MAX / 4`).
- **Stale heap entries:** the `if (d > dist[u]) continue;` line is essential for complexity.
- **State-space Dijkstra:** when there is a constraint (fuel, stops, keys collected), the node is (position, state); size the dist array accordingly.
- **Directed vs undirected** input: add both directions when undirected.

## Where it shows up in system design

Ride-hailing ETA and routing (contraction hierarchies and A* in practice), network routing (OSPF is Dijkstra), dependency resolution (DAG ordering). Mention A* when asked about maps.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 743 | Network Delay Time | Plain Dijkstra | Medium |
| 1514 | Path with Maximum Probability | Max-heap on product | Medium |
| 1631 | Path With Minimum Effort | Max-edge cost | Medium |
| 778 | Swim in Rising Water | Max-edge cost on grid | Hard |
| 787 | Cheapest Flights Within K Stops | Bellman-Ford rounds | Medium |
| 1368 | Minimum Cost to Make at Least One Valid Path | 0-1 BFS | Hard |
| 2290 | Minimum Obstacle Removal | 0-1 BFS | Hard |
| 1334 | City With the Smallest Number of Neighbors | Floyd-Warshall | Medium |
| 1976 | Number of Ways to Arrive at Destination | Dijkstra + path counting | Medium |
| 882 | Reachable Nodes in Subdivided Graph | Dijkstra then count | Hard |
| 2203 | Minimum Weighted Subgraph | Three Dijkstras, one reversed | Hard |

:::note Tested
Source: `code/dsa/paths.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Dijkstra is cross-checked against Floyd-Warshall on 50 random graphs.
:::
