# Dynamic programming, part 1: the core families

DP is "recursion with memory" over a well-defined state. The senior skill is not memorising tables but **defining the state in one sentence**, writing the transition, getting the iteration order right, and compressing memory when asked. [Part 2](#dsa-dp-advanced) covers intervals, trees, bitmasks, state machines, games and probability.

:::tip The four questions
1. **State:** what does `dp[i]` (or `dp[i][j]`) mean, in words?
2. **Transition:** how is it built from smaller states?
3. **Base cases and order:** which states are known, and in which order do you fill the rest?
4. **Answer:** which state (or max over states) is the result?

If you cannot answer 1 in one sentence, write the brute-force recursion first, then memoise it.
:::

## Recognise the family

| Signal | Family | Examples |
|---|---|---|
| Decide take or skip along a sequence | Linear DP | House robber, decode ways, climbing stairs, [Kadane](#dsa-array-page) |
| Fill a capacity or reach a sum with items | Knapsack (0/1 or unbounded) | Coin change, partition subset, target sum |
| Increasing subsequence, chains, envelopes | LIS | 300, 354, 1964 |
| Two strings aligned character by character | 2D string DP | LCS, edit distance, distinct subsequences |
| Paths on a grid moving right/down | Grid DP | Unique paths, min path sum, dungeon game |
| Can a string be split into dictionary words | Prefix DP | Word break, palindrome partitioning II |

## Linear DP (LC 198)

```cpp
// LC 198: 1D DP with two rolling variables. State: best total up to house i.
int rob(const vector<int>& a) {
    int take = 0, skip = 0;                                     // best ending with i taken / not taken
    for (int x : a) { int nt = skip + x; skip = max(skip, take); take = nt; }
    return max(take, skip);
}
```

## Unbounded knapsack: min coins and number of ways (LC 322, 518)

For counting **combinations**, loop coins on the outside; swapping the loops counts **permutations** (LC 377). Interviewers love this distinction.

```cpp
// LC 322 (min coins, unbounded) and LC 518 (number of ways). Loop order matters for counting.
int coinChange(const vector<int>& coins, int amount) {
    vector<int> dp(amount + 1, INT_MAX); dp[0] = 0;
    for (int a = 1; a <= amount; ++a)
        for (int c : coins) if (c <= a && dp[a - c] != INT_MAX) dp[a] = min(dp[a], dp[a - c] + 1);
    return dp[amount] == INT_MAX ? -1 : dp[amount];
}
long long countWays(const vector<int>& coins, int amount) {
    vector<long long> dp(amount + 1, 0); dp[0] = 1;
    for (int c : coins)                                         // coins outer = combinations (not permutations)
        for (int a = c; a <= amount; ++a) dp[a] += dp[a - c];
    return dp[amount];
}
```

## 0/1 knapsack and subset sum (LC 416)

Iterating capacity **downwards** in a 1D array ensures each item is used at most once (upwards would turn it into unbounded knapsack). The bitset trick computes all reachable subset sums in O(n × S / 64).

```cpp
// 0/1 knapsack and LC 416 (partition equal subset sum). Iterate capacity DOWNWARD so each item is used once.
int knapsack(const vector<int>& w, const vector<int>& v, int cap) {
    vector<int> dp(cap + 1, 0);
    for (size_t i = 0; i < w.size(); ++i)
        for (int c = cap; c >= w[i]; --c) dp[c] = max(dp[c], dp[c - w[i]] + v[i]);
    return dp[cap];
}
bool canPartition(const vector<int>& a) {
    int s = accumulate(a.begin(), a.end(), 0);
    if (s % 2) return false;
    bitset<10001> reach; reach[0] = 1;                          // bitset trick: all subset sums at once
    for (int x : a) reach |= reach << x;
    return reach[s / 2];
}
```

## LIS in O(n log n) (LC 300)

`tails[k]` holds the smallest possible tail of an increasing subsequence of length k+1; each element either extends the longest or improves a tail. `lower_bound` for strictly increasing, `upper_bound` for non-decreasing. Russian dolls (354): sort by width ascending and height descending, then LIS on heights.

```cpp
// LC 300: O(n log n) patience sorting. tails[k] = smallest tail of an increasing subsequence of length k+1.
int lengthOfLIS(const vector<int>& a) {
    vector<int> tails;
    for (int x : a) {
        auto it = lower_bound(tails.begin(), tails.end(), x);   // strict increase; upper_bound for non-decreasing
        if (it == tails.end()) tails.push_back(x); else *it = x;
    }
    return tails.size();
}
```

## Two-string DP: LCS and edit distance (LC 1143, 72)

`dp[i][j]` = answer for prefixes `a[0..i)` and `b[0..j)`. Edit distance's three moves (replace, delete, insert) map to the three neighbours. Only the previous row is needed, so memory is O(min(m, n)).

```cpp
// LC 1143 LCS and LC 72 edit distance: classic 2D string DP.
int lcs(const string& a, const string& b) {
    vector<vector<int>> dp(a.size() + 1, vector<int>(b.size() + 1, 0));
    for (size_t i = 1; i <= a.size(); ++i)
        for (size_t j = 1; j <= b.size(); ++j)
            dp[i][j] = a[i-1] == b[j-1] ? dp[i-1][j-1] + 1 : max(dp[i-1][j], dp[i][j-1]);
    return dp[a.size()][b.size()];
}
int editDistance(const string& a, const string& b) {
    vector<int> prev(b.size() + 1), cur(b.size() + 1);         // two rows: O(min) memory
    iota(prev.begin(), prev.end(), 0);
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= b.size(); ++j)
            cur[j] = a[i-1] == b[j-1] ? prev[j-1] : 1 + min({prev[j-1], prev[j], cur[j-1]});   // replace, delete, insert
        swap(prev, cur);
    }
    return prev[b.size()];
}
```

### Pattern matching: regular expressions (LC 10)

The same table with a different transition. `x*` either matches nothing (skip two pattern characters) or absorbs one more character (stay on the same pattern position).

```cpp
// LC 10: regular expression matching with '.' and '*'. dp[i][j]: does s[0..i) match p[0..j)?
bool isMatch(const string& s, const string& p) {
    int n = s.size(), m = p.size(); vector<vector<char>> dp(n + 1, vector<char>(m + 1, 0)); dp[0][0] = 1;
    for (int i = 0; i <= n; ++i)
        for (int j = 1; j <= m; ++j) {
            if (p[j - 1] == '*') {
                dp[i][j] = dp[i][j - 2];                        // zero copies of the starred character
                if (i && (p[j - 2] == '.' || p[j - 2] == s[i - 1])) dp[i][j] |= dp[i - 1][j];   // one more copy
            } else if (i && (p[j - 1] == '.' || p[j - 1] == s[i - 1])) dp[i][j] = dp[i - 1][j - 1];
        }
    return dp[n][m];
}
```

Wildcard matching (LC 44) is simpler: its `*` stands alone, so `dp[i][j] = dp[i][j-1] || dp[i-1][j]`.

## Grid DP (LC 64)

```cpp
// LC 64: minimum path sum. 2D DP compressed into one row.
int minPathSum(const vector<vector<int>>& g) {
    int R = g.size(), C = g[0].size(); vector<int> dp(C, INT_MAX); dp[0] = 0;
    for (int r = 0; r < R; ++r)
        for (int c = 0; c < C; ++c)
            dp[c] = g[r][c] + (c == 0 ? dp[0] : min(dp[c], dp[c - 1]));
    return dp[C - 1];
}
```

## Prefix DP: word break (LC 139)

```cpp
// LC 139: dp[i] = prefix of length i can be segmented. Limit inner loop by the longest word.
bool wordBreak(const string& s, const vector<string>& words) {
    unordered_set<string> dict(words.begin(), words.end()); size_t maxLen = 0;
    for (auto& w : words) maxLen = max(maxLen, w.size());
    vector<char> dp(s.size() + 1, 0); dp[0] = 1;
    for (size_t i = 1; i <= s.size(); ++i)
        for (size_t len = 1; len <= min(i, maxLen) && !dp[i]; ++len)
            if (dp[i - len] && dict.count(s.substr(i - len, len))) dp[i] = 1;
    return dp[s.size()];
}
```

## Top-down or bottom-up?

| Top-down (memoised recursion) | Bottom-up (tabulation) |
|---|---|
| Easier to derive from brute force; visits only reachable states | No recursion depth limits; easier to compress memory |
| Recursion overhead, stack depth for n ≥ 10^5 | Must know a valid fill order |

In interviews: derive top-down, convert to bottom-up if asked about memory or deep recursion.

## Pitfalls

- **Unclear state:** mixing "ending at i" with "up to i" gives wrong transitions.
- **Wrong loop order** in knapsack variants (0/1 vs unbounded, combinations vs permutations).
- **Overflow** when counting ways: use `long long` or the given modulus.
- **Off-by-one** between string index and DP index (use prefix lengths).

## Practice list

| # | Problem | Family | Level |
|---|---|---|---|
| 198 / 213 | House Robber I / II | Linear (II: circular, run twice) | Medium |
| 91 | Decode Ways | Linear with validity | Medium |
| 322 / 518 / 377 | Coin Change / II / Combination Sum IV | Knapsack, loop order | Medium |
| 416 / 494 | Partition Equal Subset Sum / Target Sum | 0/1 knapsack | Medium |
| 474 | Ones and Zeroes | 2D knapsack | Medium |
| 300 / 354 | LIS / Russian Doll Envelopes | LIS | Medium / Hard |
| 1143 / 72 | LCS / Edit Distance | Two strings | Medium |
| 115 | Distinct Subsequences | Two strings, counting | Hard |
| 10 | Regular Expression Matching | Two strings with `*` | Hard |
| 64 / 62 / 174 | Min Path Sum / Unique Paths / Dungeon Game | Grid (174 goes backwards) | Medium / Hard |
| 139 / 140 | Word Break I / II | Prefix | Medium / Hard |
| 221 | Maximal Square | Grid | Medium |

:::note Tested
Source: `code/dsa/dp1.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. LIS is cross-checked against the O(n²) version on 200 random arrays.
:::
