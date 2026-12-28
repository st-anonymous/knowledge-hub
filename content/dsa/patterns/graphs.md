# Graphs: BFS, DFS and topological sort

Graph problems are rarely labelled as graphs. The skill is spotting the graph (grid cells, words one letter apart, courses with prerequisites, states of a puzzle), choosing the traversal, and writing it without the classic bugs: marking visited too late, recursion depth on big grids, and missing disconnected components.

:::tip Recognise it
"Minimum number of steps/moves" with equal cost → **BFS**. "Count regions / connected groups" → DFS, BFS or [union-find](#dsa-union-find-page). "Order with dependencies" or "can all be finished" → **topological sort**. "Two groups with no conflicts" → **bipartite check**. Weighted shortest path → [Dijkstra](#dsa-paths-page).
:::

## Representation in C++

| Input | Use |
|---|---|
| Edge list, n up to 10^5 | `vector<vector<int>> adj(n)` |
| Weighted | `vector<vector<pair<int,int>>>` (neighbour, weight) |
| Grid | Implicit: direction arrays `dr`, `dc`, bounds check |
| Implicit states (words, lock combinations) | Generate neighbours on the fly; `unordered_set<string>` for visited |

## Multi-source BFS on a grid (LC 994)

Push every source first; each BFS layer is one unit of time. **Mark cells visited when you push them**, not when you pop, or the queue fills with duplicates.

```cpp
// LC 994 shape: multi-source BFS on a grid. All sources start at distance 0; BFS layers = minutes.
int orangesRotting(vector<vector<int>> g) {
    int R = g.size(), C = g[0].size(), fresh = 0; queue<pair<int,int>> q;
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) {
        if (g[r][c] == 2) q.push({r, c});
        else if (g[r][c] == 1) ++fresh;
    }
    int minutes = 0; const int dr[] = {1,-1,0,0}, dc[] = {0,0,1,-1};
    while (!q.empty() && fresh > 0) {
        for (int sz = q.size(); sz--; ) {
            auto [r, c] = q.front(); q.pop();
            for (int d = 0; d < 4; ++d) {
                int nr = r + dr[d], nc = c + dc[d];
                if (nr < 0 || nc < 0 || nr >= R || nc >= C || g[nr][nc] != 1) continue;
                g[nr][nc] = 2; --fresh; q.push({nr, nc});        // mark when pushed, not when popped
            }
        }
        ++minutes;
    }
    return fresh == 0 ? minutes : -1;
}
```

## Connected components (LC 200)

An explicit stack avoids recursion depth limits (a 1000 × 1000 grid of land would recurse a million deep).

```cpp
// LC 200: count islands with iterative DFS (no recursion depth risk on 10^6 cells).
int numIslands(vector<string> g) {
    int R = g.size(), C = g[0].size(), count = 0;
    vector<pair<int,int>> st;
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) {
        if (g[r][c] != '1') continue;
        ++count; g[r][c] = '0'; st.push_back({r, c});
        while (!st.empty()) {
            auto [x, y] = st.back(); st.pop_back();
            for (auto [dx, dy] : {pair{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && ny >= 0 && nx < R && ny < C && g[nx][ny] == '1') { g[nx][ny] = '0'; st.push_back({nx, ny}); }
            }
        }
    }
    return count;
}
```

## Topological sort: Kahn's algorithm (LC 207 / 210)

Process nodes with in-degree 0; if fewer than n nodes come out, there is a cycle. Kahn's version also gives a natural place to compute "earliest finish time" or "minimum semesters" (parallel courses: count BFS layers).

```cpp
// LC 210: course order with Kahn's algorithm. Returns empty if there is a cycle.
vector<int> findOrder(int n, const vector<pair<int,int>>& prereq) {   // (course, needs)
    vector<vector<int>> adj(n); vector<int> indeg(n, 0);
    for (auto [a, b] : prereq) { adj[b].push_back(a); ++indeg[a]; }
    queue<int> q; for (int i = 0; i < n; ++i) if (indeg[i] == 0) q.push(i);
    vector<int> order;
    while (!q.empty()) {
        int u = q.front(); q.pop(); order.push_back(u);
        for (int v : adj[u]) if (--indeg[v] == 0) q.push(v);
    }
    return (int)order.size() == n ? order : vector<int>{};
}
```

## Cycle detection in a directed graph

Three colours. A **grey** (on the current path) neighbour means a back edge, which means a cycle. Two colours are enough only for undirected graphs (with a parent check).

```cpp
// Directed cycle detection with three colours: 0 = unvisited, 1 = on the current path, 2 = done.
bool hasCycle(int n, const vector<vector<int>>& adj) {
    vector<int> color(n, 0);
    auto dfs = [&](auto&& self, int u) -> bool {
        color[u] = 1;
        for (int v : adj[u]) {
            if (color[v] == 1) return true;                        // back edge
            if (color[v] == 0 && self(self, v)) return true;
        }
        color[u] = 2;
        return false;
    };
    for (int i = 0; i < n; ++i) if (color[i] == 0 && dfs(dfs, i)) return true;
    return false;
}
```

## Bipartite check (LC 785 / 886)

```cpp
// LC 785: two-colouring with BFS; handles disconnected graphs.
bool isBipartite(const vector<vector<int>>& g) {
    vector<int> side(g.size(), -1);
    for (int s = 0; s < (int)g.size(); ++s) {
        if (side[s] != -1) continue;
        side[s] = 0; queue<int> q; q.push(s);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            for (int v : g[u]) {
                if (side[v] == -1) { side[v] = side[u] ^ 1; q.push(v); }
                else if (side[v] == side[u]) return false;
            }
        }
    }
    return true;
}
```

## BFS on an implicit graph (LC 127)

Erasing words from the dictionary as they are enqueued doubles as the visited set. Bidirectional BFS (below) is the optimisation.

```cpp
// LC 127: shortest transformation. BFS over implicit graph; generate neighbours by changing one letter.
int ladderLength(const string& begin, const string& end, const vector<string>& words) {
    unordered_set<string> dict(words.begin(), words.end());
    if (!dict.count(end)) return 0;
    queue<string> q; q.push(begin); dict.erase(begin);
    for (int steps = 1; !q.empty(); ++steps) {
        for (int sz = q.size(); sz--; ) {
            string w = q.front(); q.pop();
            if (w == end) return steps;
            for (char& ch : w) {
                char orig = ch;
                for (char c = 'a'; c <= 'z'; ++c) {
                    ch = c;
                    if (dict.erase(w)) q.push(w);                   // erase = mark visited
                }
                ch = orig;
            }
        }
    }
    return 0;
}
```

### Bidirectional BFS

Search from both ends and always expand the smaller frontier. With branching factor b and distance d, two searches of depth d/2 visit about 2·b^(d/2) states instead of b^d. It needs a known target and moves that can be reversed.

```cpp
// LC 127 with bidirectional BFS: always expand the smaller frontier; stop when the two meet.
int ladderLengthBidirectional(const string& begin, const string& end, const vector<string>& words) {
    unordered_set<string> dict(words.begin(), words.end());
    if (!dict.count(end)) return 0;
    unordered_set<string> a{begin}, b{end}; dict.erase(begin); dict.erase(end);
    for (int steps = 1; !a.empty() && !b.empty(); ++steps) {
        if (a.size() > b.size()) swap(a, b);
        unordered_set<string> next;
        for (string w : a)
            for (char& ch : w) {
                char orig = ch;
                for (char c = 'a'; c <= 'z'; ++c) {
                    ch = c;
                    if (c != orig && b.count(w)) return steps + 1;
                    if (dict.erase(w)) next.insert(w);
                }
                ch = orig;
            }
        a = move(next);
    }
    return 0;
}
```

## Cloning a graph (LC 133)

The original-to-copy map is both the visited set and the way to wire edges, which handles cycles.

```cpp
// LC 133: clone a graph with a hash map from original to copy (handles cycles).
struct GNode { int val; vector<GNode*> nb; GNode(int v) : val(v) {} };
GNode* cloneGraph(GNode* start) {
    if (!start) return nullptr;
    unordered_map<GNode*, GNode*> copy; copy[start] = new GNode(start->val);
    queue<GNode*> q; q.push(start);
    while (!q.empty()) {
        GNode* u = q.front(); q.pop();
        for (GNode* v : u->nb) {
            if (!copy.count(v)) { copy[v] = new GNode(v->val); q.push(v); }
            copy[u]->nb.push_back(copy[v]);
        }
    }
    return copy[start];
}
```

## Complexity and pitfalls

- BFS and DFS are O(V + E). Grids: O(R × C).
- **Visited at push time** in BFS; otherwise worst-case queue size explodes.
- **Disconnected graphs:** loop over all nodes as starting points (bipartite, cycle detection, components).
- **Directed vs undirected cycle detection** use different rules.
- **Recursion depth:** prefer iterative for grids; for recursive DFS on trees of 10^5 nodes, know your stack limit.
- **Shortest path needs BFS, not DFS:** DFS finds a path, not the shortest. With 0/1 weights, use 0-1 BFS with a deque.

## Where to go next

Weighted edges: [shortest paths](#dsa-paths-page). Minimum spanning tree: [union-find](#dsa-union-find-page). Strongly connected components, bridges, Euler paths, matching and flow: [advanced graphs](#dsa-adv-graphs-page).

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 200 | Number of Islands | Components | Medium |
| 695 | Max Area of Island | Component size | Medium |
| 994 | Rotting Oranges | Multi-source BFS | Medium |
| 542 | 01 Matrix | Multi-source BFS from all zeros | Medium |
| 417 | Pacific Atlantic Water Flow | Reverse BFS from both oceans | Medium |
| 130 | Surrounded Regions | Start from the border | Medium |
| 207 / 210 | Course Schedule I / II | Topological sort | Medium |
| 269 | Alien Dictionary | Build edges from adjacent words, topo sort | Hard |
| 1136 | Parallel Courses | BFS layers of topo sort | Medium |
| 785 | Is Graph Bipartite? | Two-colouring | Medium |
| 133 | Clone Graph | Map original → copy | Medium |
| 127 | Word Ladder | Implicit graph, bidirectional BFS | Hard |
| 752 | Open the Lock | State-space BFS | Medium |
| 1091 | Shortest Path in Binary Matrix | 8 directions | Medium |
| 1293 | Shortest Path with Obstacles Elimination | State = (cell, eliminations left) | Hard |

:::note Tested
Source: `code/dsa/graphs.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`.
:::
