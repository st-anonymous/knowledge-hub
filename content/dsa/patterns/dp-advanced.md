# Dynamic programming, part 2: advanced state design

Part 1 covered sequences, knapsacks and strings ([DP part 1](#dsa-dp-core)). Harder interview DP problems differ mainly in **what the state is**: an interval, a node in a tree, a set of items as a bitmask, a position with a "tight" flag, or a small state machine. Recognising the state shape is most of the solution.

| State shape | Signal | Complexity |
|---|---|---|
| Interval `[l, r]` | Merge, burst, split a range; answer combines sub-ranges | O(n³) typical, n ≤ 500 |
| Tree node (return a pair) | Choices per node depend on children | O(n) |
| State machine | A few modes per step (holding, cooldown, k transactions) | O(n × states) |
| Bitmask of used items | n ≤ 20, "visit all", "assign each", subsets | O(2^n × n) |
| Digit position + flags | Count numbers in [L, R] with a digit property | O(digits × states × 10) |

## Interval DP: think about the last action (LC 312)

Choosing which balloon to burst **first** makes subproblems depend on each other. Choosing which one bursts **last** in (l, r) splits the interval into two independent halves. Fill by increasing length.

```cpp
// LC 312: burst balloons. dp[l][r] = best coins bursting everything strictly between l and r; k = LAST balloon burst.
int maxCoins(vector<int> a) {
    a.insert(a.begin(), 1); a.push_back(1);
    int n = a.size(); vector<vector<int>> dp(n, vector<int>(n, 0));
    for (int len = 2; len < n; ++len)                            // fill by increasing interval length
        for (int l = 0; l + len < n; ++l) {
            int r = l + len;
            for (int k = l + 1; k < r; ++k)
                dp[l][r] = max(dp[l][r], dp[l][k] + a[l] * a[k] * a[r] + dp[k][r]);
        }
    return dp[0][n - 1];
}
```

```cpp
// LC 516: longest palindromic subsequence (interval DP on a string).
int longestPalindromeSubseq(const string& s) {
    int n = s.size(); vector<vector<int>> dp(n, vector<int>(n, 0));
    for (int i = n - 1; i >= 0; --i) {
        dp[i][i] = 1;
        for (int j = i + 1; j < n; ++j)
            dp[i][j] = s[i] == s[j] ? dp[i + 1][j - 1] + 2 : max(dp[i + 1][j], dp[i][j - 1]);
    }
    return n ? dp[0][n - 1] : 0;
}
```

## State machines (LC 309, 188)

Write the states and the allowed transitions per day; each becomes a variable. All six stock problems are the same machine with different constraints.

```cpp
// LC 309: stock with cooldown as a state machine: hold, sold (cooldown next), rest.
int maxProfitCooldown(const vector<int>& p) {
    int hold = INT_MIN / 2, sold = 0, rest = 0;
    for (int x : p) {
        int h = max(hold, rest - x), s = hold + x, r = max(rest, sold);
        hold = h; sold = s; rest = r;
    }
    return max(sold, rest);
}
// LC 188: at most k transactions. buy[j]/sell[j] = best after the j-th buy/sell.
int maxProfitK(int k, const vector<int>& p) {
    vector<int> buy(k + 1, INT_MIN / 2), sell(k + 1, 0);
    for (int x : p)
        for (int j = 1; j <= k; ++j) { buy[j] = max(buy[j], sell[j - 1] - x); sell[j] = max(sell[j], buy[j] + x); }
    return sell[k];
}
```

## Tree DP (LC 337)

Return a small tuple per node (robbed, not robbed). The same shape solves binary tree cameras (3 states), maximum independent set and diameter-like problems. See [trees](#dsa-trees-bst).

```cpp
// LC 337: house robber on a tree. Each node returns {best if robbed, best if not robbed}.
struct Node { int val; Node *l = nullptr, *r = nullptr; Node(int v) : val(v) {} };
pair<int,int> robTree(Node* n) {
    if (!n) return {0, 0};
    auto [lr, ls] = robTree(n->l); auto [rr, rs] = robTree(n->r);
    return {n->val + ls + rs, max(lr, ls) + max(rr, rs)};
}
```

## Bitmask DP (LC 847, 1986)

Use when n ≤ ~20 and the state must remember **which** items are used. BFS over (node, mask) for unweighted "visit all"; DP over masks for assignment and partition problems.

```cpp
// LC 847 / TSP shape: shortest path visiting all nodes. BFS over (node, visited mask).
int shortestPathLength(const vector<vector<int>>& g) {
    int n = g.size(), full = (1 << n) - 1;
    vector<vector<int>> dist(n, vector<int>(1 << n, -1)); queue<pair<int,int>> q;
    for (int i = 0; i < n; ++i) { dist[i][1 << i] = 0; q.push({i, 1 << i}); }
    while (!q.empty()) {
        auto [u, m] = q.front(); q.pop();
        if (m == full) return dist[u][m];
        for (int v : g[u]) {
            int nm = m | (1 << v);
            if (dist[v][nm] == -1) { dist[v][nm] = dist[u][m] + 1; q.push({v, nm}); }
        }
    }
    return 0;
}
// LC 1986 shape: minimum sessions to finish tasks (each session <= cap). dp over subsets: {sessions, last session load}.
int minSessions(const vector<int>& t, int cap) {
    int n = t.size(); vector<pair<int,int>> dp(1 << n, {INT_MAX, 0}); dp[0] = {1, 0};
    for (int m = 0; m < (1 << n); ++m) {
        if (dp[m].first == INT_MAX) continue;
        for (int i = 0; i < n; ++i) if (!(m & (1 << i))) {
            auto [s, load] = dp[m];
            pair<int,int> nx = load + t[i] <= cap ? pair{s, load + t[i]} : pair{s + 1, t[i]};
            dp[m | (1 << i)] = min(dp[m | (1 << i)], nx);
        }
    }
    return dp[(1 << n) - 1].first;
}
```

## Digit DP

Count numbers ≤ N with a property by walking digits left to right with a **tight** flag (still equal to N's prefix), a **started** flag (skip leading zeros) and whatever the property needs (previous digit, digit sum, mask of used digits). Answer for [L, R] = f(R) − f(L − 1).

```cpp
// Count numbers in [0, N] with no two equal adjacent digits. State: position, previous digit, tight, started.
long long countNoAdjacentEqual(long long N) {
    string s = to_string(N); int L = s.size();
    vector<vector<vector<vector<long long>>>> memo(L, vector<vector<vector<long long>>>(11, vector<vector<long long>>(2, vector<long long>(2, -1))));
    auto go = [&](auto&& self, int pos, int prev, bool tight, bool started) -> long long {
        if (pos == L) return 1;
        long long& m = memo[pos][prev][tight][started];
        if (m != -1) return m;
        long long res = 0; int hi = tight ? s[pos] - '0' : 9;
        for (int d = 0; d <= hi; ++d) {
            if (started && d == prev) continue;
            bool ns = started || d != 0;
            res += self(self, pos + 1, ns ? d : 10, tight && d == hi, ns);
        }
        return m = res;
    };
    return go(go, 0, 10, true, false);
}
```

## How to approach an unknown DP in an interview

1. Write the brute-force recursion with explicit parameters.
2. Look at which parameters change: those are the state. Remove anything derivable.
3. Count states × transitions to check it fits the constraints.
4. Memoise; then decide whether to convert to bottom-up.
5. Test on the smallest cases by hand and against brute force.

## Practice list

| # | Problem | State | Level |
|---|---|---|---|
| 312 | Burst Balloons | Interval, last action | Hard |
| 1039 | Minimum Score Triangulation of Polygon | Interval | Medium |
| 516 | Longest Palindromic Subsequence | Interval on string | Medium |
| 1000 | Minimum Cost to Merge Stones | Interval + piles | Hard |
| 309 / 188 / 714 | Stock problems | State machine | Medium / Hard |
| 337 | House Robber III | Tree pair | Medium |
| 968 | Binary Tree Cameras | Tree, 3 states | Hard |
| 124 | Binary Tree Maximum Path Sum | Tree return + global | Hard |
| 847 | Shortest Path Visiting All Nodes | BFS over masks | Hard |
| 1986 | Minimum Number of Work Sessions | Subset DP | Medium |
| 698 | Partition to K Equal Sum Subsets | Subset DP | Medium |
| 1125 | Smallest Sufficient Team | Mask of skills | Hard |
| 902 | Numbers At Most N Given Digit Set | Digit DP | Hard |
| 233 | Number of Digit One | Digit DP | Hard |

:::note Tested
Source: `code/dsa/dp2.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Digit DP is cross-checked by brute force.
:::
