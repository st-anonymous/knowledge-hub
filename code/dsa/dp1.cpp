#include <bits/stdc++.h>
using namespace std;

// ==== house-robber
// LC 198: 1D DP with two rolling variables. State: best total up to house i.
int rob(const vector<int>& a) {
    int take = 0, skip = 0;                                     // best ending with i taken / not taken
    for (int x : a) { int nt = skip + x; skip = max(skip, take); take = nt; }
    return max(take, skip);
}
// ==== coin-change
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
// ==== knapsack-01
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
// ==== lis
// LC 300: O(n log n) patience sorting. tails[k] = smallest tail of an increasing subsequence of length k+1.
int lengthOfLIS(const vector<int>& a) {
    vector<int> tails;
    for (int x : a) {
        auto it = lower_bound(tails.begin(), tails.end(), x);   // strict increase; upper_bound for non-decreasing
        if (it == tails.end()) tails.push_back(x); else *it = x;
    }
    return tails.size();
}
// ==== lcs-edit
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
// ==== grid-paths
// LC 64: minimum path sum. 2D DP compressed into one row.
int minPathSum(const vector<vector<int>>& g) {
    int R = g.size(), C = g[0].size(); vector<int> dp(C, INT_MAX); dp[0] = 0;
    for (int r = 0; r < R; ++r)
        for (int c = 0; c < C; ++c)
            dp[c] = g[r][c] + (c == 0 ? dp[0] : min(dp[c], dp[c - 1]));
    return dp[C - 1];
}
// ==== word-break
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
// ==== regex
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
// ==== end

int main() {
    assert(rob({2,7,9,3,1}) == 12 && rob({}) == 0 && rob({5}) == 5);
    assert(coinChange({1,2,5}, 11) == 3 && coinChange({2}, 3) == -1 && coinChange({1}, 0) == 0);
    assert(countWays({1,2,5}, 5) == 4 && countWays({2}, 3) == 0);
    assert(knapsack({1,3,4,5}, {1,4,5,7}, 7) == 9);
    assert(canPartition({1,5,11,5}) && !canPartition({1,2,3,5}));
    assert(lengthOfLIS({10,9,2,5,3,7,101,18}) == 4 && lengthOfLIS({7,7,7}) == 1);
    assert(lcs("abcde", "ace") == 3 && lcs("abc", "def") == 0);
    assert(editDistance("horse", "ros") == 3 && editDistance("intention", "execution") == 5 && editDistance("", "ab") == 2);
    assert(minPathSum({{1,3,1},{1,5,1},{4,2,1}}) == 7);
    assert(wordBreak("leetcode", {"leet","code"}) && !wordBreak("catsandog", {"cats","dog","sand","and","cat"}));
    // LIS vs O(n^2) on random arrays
    mt19937 r(5);
    for (int it = 0; it < 200; ++it) {
        int n = r() % 30; vector<int> a(n); for (int& x : a) x = r() % 15;
        vector<int> d(n, 1); int best = 0;
        for (int i = 0; i < n; ++i) { for (int j = 0; j < i; ++j) if (a[j] < a[i]) d[i] = max(d[i], d[j] + 1); best = max(best, d[i]); }
        assert(lengthOfLIS(a) == best);
    }
    assert(!isMatch("aa", "a") && isMatch("aa", "a*") && isMatch("ab", ".*") && isMatch("aab", "c*a*b") && !isMatch("mississippi", "mis*is*p*."));
    puts("dp part 1: all tests passed");
}
