# Dynamic programming, part 2: advanced state design

Part 1 covered sequences, knapsacks and strings ([DP part 1](#dsa-dp-core)). Harder interview DP problems differ mainly in **what the state is**: an interval, a node in a tree, a set of items as a bitmask, a position with a "tight" flag, or a small state machine. Recognising the state shape is most of the solution.

| State shape | Signal | Complexity |
|---|---|---|
| Interval `[l, r]` | Merge, burst, split a range; answer combines sub-ranges | O(n³) typical, n ≤ 500 |
| Tree node (return a pair) | Choices per node depend on children | O(n) |
| State machine | A few modes per step (holding, cooldown, k transactions) | O(n × states) |
| Bitmask of used items | n ≤ 20, "visit all", "assign each", subsets | O(2^n × n) |
| Digit position + flags | Count numbers in [L, R] with a digit property | O(digits × states × 10) |
| Game position | Two players, both play optimally | States × moves |
| Probability or expected value per state | "Probability that…", random moves | States × outcomes |
| Best of a sliding range of earlier states | `dp[i]` depends on the max of the last k values | O(n) with a deque |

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

## Game DP (LC 486, 877)

Store the best score **difference** for the player to move. The opponent's best result is then simply subtracted, and you do not need a separate state for whose turn it is.

```cpp
// LC 486 / 877: two players take from either end. dp[l][r] = best score difference (mover minus opponent) on a[l..r].
bool firstPlayerWins(const vector<int>& a) {
    int n = a.size(); vector<int> dp(a);                        // length 1: take it
    for (int len = 2; len <= n; ++len)
        for (int l = 0; l + len <= n; ++l)
            dp[l] = max(a[l] - dp[l + 1], a[l + len - 1] - dp[l]);   // after my move the opponent becomes the mover
    return dp[0] >= 0;
}
```

For win/lose games, a position is winning if **some** move leads to a losing position for the opponent; memoise over the state (LC 464 uses a bitmask). For several independent piles, the Sprague-Grundy rule applies: XOR the pile values, and the mover loses exactly when the result is 0 (Nim).

## Probability DP (LC 688)

```cpp
// LC 688: probability that a knight is still on an n x n board after k random moves. Push probability forward, step by step.
double knightProbability(int n, int k, int row, int col) {
    const int dr[] = {1,2,2,1,-1,-2,-2,-1}, dc[] = {2,1,-1,-2,-2,-1,1,2};
    vector<vector<double>> cur(n, vector<double>(n, 0)); cur[row][col] = 1;
    while (k--) {
        vector<vector<double>> next(n, vector<double>(n, 0));
        for (int r = 0; r < n; ++r) for (int c = 0; c < n; ++c) if (cur[r][c] > 0)
            for (int d = 0; d < 8; ++d) {
                int nr = r + dr[d], nc = c + dc[d];
                if (nr >= 0 && nc >= 0 && nr < n && nc < n) next[nr][nc] += cur[r][c] / 8;
            }
        cur = next;
    }
    double total = 0; for (auto& row_ : cur) total = accumulate(row_.begin(), row_.end(), total);
    return total;
}
```

Pushing forward gives probabilities. For **expected values**, work backward from the end states: `E[s] = cost + sum(p × E[next])`.

## Speeding up the transition (LC 1696)

When the transition takes the best of a window of earlier states, a [monotonic deque](#dsa-window) removes a factor of k.

```cpp
// LC 1696: dp[i] = a[i] + max(dp[i-k..i-1]). The window maximum comes from a monotonic deque: O(n) instead of O(nk).
int maxResult(const vector<int>& a, int k) {
    int n = a.size(); vector<int> dp(n); dp[0] = a[0]; deque<int> dq{0};
    for (int i = 1; i < n; ++i) {
        if (dq.front() < i - k) dq.pop_front();
        dp[i] = a[i] + dp[dq.front()];
        while (!dq.empty() && dp[dq.back()] <= dp[i]) dq.pop_back();
        dq.push_back(i);
    }
    return dp[n - 1];
}
```

| Transition | Speed-up |
|---|---|
| Max or min over the last k states | Monotonic deque, O(1) amortised |
| Max or min over a range of **values** | [Segment tree](#dsa-range-page), O(log n) |
| Sum over a range of states | Prefix sums, O(1) |
| Min of `m[j]·x[i] + b[j]` | Convex hull trick, O(log n) or O(1) amortised |
| Linear recurrence with huge n | [Matrix power](#dsa-bits-page), O(k³ log n) |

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
| 486 / 877 | Predict the Winner / Stone Game | Game, score difference | Medium |
| 464 | Can I Win | Game over a bitmask | Medium |
| 1406 | Stone Game III | Game, take 1 to 3 | Hard |
| 688 / 837 | Knight Probability / New 21 Game | Probability | Medium |
| 1696 / 1425 | Jump Game VI / Constrained Subsequence Sum | Monotonic deque | Medium / Hard |

:::note Tested
Source: `code/dsa/dp2.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Digit DP is cross-checked by brute force.
:::
