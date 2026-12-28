# Advanced graphs: SCC, bridges, Euler paths, flow

These go one step beyond [BFS, DFS and topological sort](#dsa-graphs-page). They are rarer in interviews, but they are asked at SDE3 level and at companies with an algorithmic focus, and most are a single DFS with one extra array. Know the problem each one solves first; the code comes second.

:::tip Recognise it
"Groups where everyone can reach everyone" in a **directed** graph → SCC. "Which connection or server is a single point of failure" → bridges and articulation points. "Use every **edge** exactly once" → Euler path. "Assign people to tasks, each used once" → bipartite matching. "Maximum throughput", "minimum cut" → max flow.
:::

| Problem | Algorithm | Cost |
|---|---|---|
| Mutual reachability groups, directed | Tarjan or Kosaraju | O(V + E) |
| Critical edges and nodes, undirected | Low-link DFS | O(V + E) |
| Use every edge once | Hierholzer | O(E), or O(E log E) for lexical order |
| Use every **node** once (Hamiltonian) | [Bitmask DP](#dsa-dp-advanced) | O(2^n · n²), NP-hard |
| Pair two groups | Kuhn, or Hopcroft-Karp | O(VE), or O(E√V) |
| Maximum flow, minimum cut | Dinic | O(V²E) worst case |

## The low-link idea

Run a DFS and give each node a discovery time `tin`. Then `low[u]` is the earliest discovery time reachable from u's subtree using at most one edge that is not a tree edge. If a subtree cannot reach anything earlier than u, it is cut off without u. SCC, bridges and articulation points all read this one number.

## Strongly connected components

```cpp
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
```

Shrinking each component to a single node gives a **DAG** (the condensation), on which topological order and DP work again. Typical uses: the minimum number of edges to make a graph strongly connected (`max(sources, sinks)` of the condensation, if there is more than one component), deadlock groups, and cyclic module dependencies.

Kosaraju is the version to use if you forget the low-link details:

```cpp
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
```

**2-SAT** is the well-known application: each clause (a or b) becomes the implications ¬a → b and ¬b → a. The formula is satisfiable exactly when no variable shares a component with its negation.

## Bridges and articulation points (LC 1192)

```cpp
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
```

| Found | Condition | Why |
|---|---|---|
| Edge u–v is a bridge | `low[v] > tin[u]` | v's side cannot reach u in any other way |
| Node u is a cut vertex (not the root) | `low[v] >= tin[u]` for some child v | v's side cannot get above u |
| Root is a cut vertex | Two or more DFS children | The children are not connected to each other |

## Euler paths (LC 332)

| Graph | Euler circuit | Euler path |
|---|---|---|
| Undirected | All degrees even | Exactly 0 or 2 nodes with odd degree |
| Directed | in = out everywhere | One node with out = in + 1 (start), one with in = out + 1 (end), or a circuit |

In both cases all edges must lie in one connected part. Hierholzer's algorithm walks until it is stuck, and adds nodes to the answer on the way **back**:

```cpp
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
```

A greedy walk that writes nodes on the way forward fails when it enters a dead end too early. Writing them in reverse puts the dead end last, which is the only place it can go.

## Bipartite matching

```cpp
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
```

König's theorem: in a bipartite graph, the maximum matching equals the minimum vertex cover, so the maximum independent set is `V - matching`. Weighted assignment needs the Hungarian algorithm, or bitmask DP when n ≤ 20 (LC 1947).

## Maximum flow and minimum cut

```cpp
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
```

- **Residual edges** let later paths undo earlier choices. Without them, a greedy choice of paths gives wrong answers.
- **Max-flow min-cut:** the maximum flow equals the smallest total capacity whose removal separates s from t. After the last BFS, the edges from reached to unreached nodes form such a cut.
- **Modelling is the hard part:** matching is a flow with unit capacities; a node with a capacity becomes two nodes joined by an edge.

## Pitfalls

- **Skipping the parent node instead of the parent edge** in the bridge search breaks on parallel edges.
- **Using `low[v]` instead of `tin[v]`** for already visited nodes happens to work for bridges and SCC, but gives wrong articulation points. Use `tin[v]`.
- **SCC: only relax with nodes still on the stack,** or finished components get merged.
- **Recursion depth:** these DFS versions recurse up to V deep. Use an explicit stack for long chains of 10^5 nodes or more.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 1192 | Critical Connections in a Network | Bridges | Hard |
| 1568 | Minimum Days to Disconnect Island | Answer is 0, 1 or 2; articulation point | Hard |
| 1489 | Critical and Pseudo-Critical Edges in MST | [Kruskal](#dsa-union-find-page) or bridges per weight | Hard |
| 802 | Find Eventual Safe States | Nodes that cannot reach a cycle | Medium |
| 2360 | Longest Cycle in a Graph | One outgoing edge per node | Hard |
| 2127 | Maximum Employees to Be Invited to a Meeting | Cycles plus chains | Hard |
| 332 | Reconstruct Itinerary | Euler path, lexical order | Hard |
| 2097 | Valid Arrangement of Pairs | Euler path, find the start | Hard |
| 753 | Cracking the Safe | Euler circuit (de Bruijn graph) | Hard |
| 1820 | Maximum Number of Accepted Invitations | Bipartite matching | Medium |
| 1349 | Maximum Students Taking Exam | Matching (König) or row bitmask DP | Hard |

## Quick check

:::q[mid] What is the difference between a connected component and a strongly connected component?
In an undirected graph, a connected component is a set of nodes joined by paths. In a directed graph, a strongly connected component needs a path in **both** directions between every pair. Ignoring directions gives only weak connectivity.
:::

:::q[senior] Your service dependency graph has cycles. How do you produce a safe deployment order?
Find the SCCs. Services within one component depend on each other in a circle, so they must be deployed together or have the cycle broken by a backward-compatible change. Shrink the components to get a DAG and deploy in topological order, dependencies first; components at the same level can go in parallel. Tarjan already numbers components in reverse topological order, so dependencies come out first.
:::

:::q[senior] How would you find single points of failure in a network, and what is missing from the answer?
Model it as an undirected graph and run one low-link DFS for bridges (links) and articulation points (nodes), in O(V + E). What the graph does not show: capacity, since surviving links may be overloaded; correlated failures, such as two links in the same duct; and control plane dependencies. To know how many failures a pair can survive, compute the max flow with unit capacities, which counts edge-disjoint paths.
:::

:::note Tested
Source: `code/dsa/graphs2.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. On 500 random graphs, components are checked against reachability, bridges and cut vertices against removal, matching against enumeration, and max flow against every cut.
:::
