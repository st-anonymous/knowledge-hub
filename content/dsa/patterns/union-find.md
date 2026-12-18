# Union-find (disjoint set union)

Union-find answers "are these two connected?" and "merge these two groups" in near-constant amortised time. It wins over BFS/DFS when edges arrive **online** (one at a time, with queries in between), when you need cycle detection in an undirected graph while building it, and in Kruskal's minimum spanning tree.

:::tip Recognise it
"Connected after each addition", "number of groups", "redundant edge", "merge accounts or synonyms that share something", "minimum cost to connect all", "equations a == b, a != c are satisfiable?", "smallest string with allowed swaps".
:::

## The structure

Path compression flattens trees on `find`; union by size (or rank) keeps them shallow. Together: O(α(n)) amortised per operation, effectively constant. Path halving (shown here) is iterative, so no recursion depth issues.

```cpp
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
```

## Cycle detection: the redundant edge (LC 684)

```cpp
// LC 684: the edge that closes the first cycle in an undirected graph.
vector<int> findRedundantConnection(const vector<vector<int>>& edges) {
    DSU d(edges.size() + 1);
    for (auto& e : edges) if (!d.unite(e[0], e[1])) return e;
    return {};
}
```

## Kruskal's minimum spanning tree (LC 1584)

Sort edges by weight, add each edge that connects two different components. Stop after n − 1 edges. For dense graphs (all pairs, as here), Prim's with an O(V²) array is asymptotically better; mention it.

```cpp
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
```

## Grouping by shared attributes (LC 721)

Union the items that share something, then group by root. The same pattern solves "similar string groups", "synonymous sentences" and "smallest string with swaps" (sort characters within each component).

```cpp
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
```

## Online connectivity (LC 305)

Each new land cell is a new component; every union with a neighbouring land cell that succeeds removes one. BFS from scratch after each addition would be O(k × R × C).

```cpp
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
```

## Variants worth knowing

- **Weighted union-find:** store the ratio or offset to the parent (LC 399 Evaluate Division, "a / b = 2"). `find` multiplies along the path.
- **Union-find with rollback** (no path compression, union by size): undo operations for offline dynamic connectivity.
- **Deletions** are not supported; process offline in reverse (add edges in reverse order of removal).

## Pitfalls

- Forgetting to `find` before comparing (comparing parents instead of roots).
- Mapping non-integer items: build an id map first.
- Counting components: track a counter on successful unions rather than scanning roots at the end, especially for online queries.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 547 | Number of Provinces | Basic components | Medium |
| 684 | Redundant Connection | Cycle detection | Medium |
| 685 | Redundant Connection II | Directed, a node with two parents | Hard |
| 721 | Accounts Merge | Map strings to ids | Medium |
| 990 | Satisfiability of Equality Equations | Unions first, then check inequalities | Medium |
| 1202 | Smallest String With Swaps | Sort within components | Medium |
| 1584 | Min Cost to Connect All Points | Kruskal vs Prim | Medium |
| 1135 | Connecting Cities With Minimum Cost | Kruskal | Medium |
| 305 | Number of Islands II | Online | Hard |
| 399 | Evaluate Division | Weighted DSU | Medium |
| 1101 | Earliest Moment When Everyone Become Friends | Sort by time | Medium |
| 1697 | Checking Existence of Edge Length Limited Paths | Offline: sort queries and edges | Hard |

:::note Tested
Source: `code/dsa/dsu.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`.
:::
