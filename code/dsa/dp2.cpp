#include <bits/stdc++.h>
using namespace std;

// ==== interval-dp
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
// ==== palindrome-dp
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
// ==== stock-state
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
// ==== tree-dp
// LC 337: house robber on a tree. Each node returns {best if robbed, best if not robbed}.
struct Node { int val; Node *l = nullptr, *r = nullptr; Node(int v) : val(v) {} };
pair<int,int> robTree(Node* n) {
    if (!n) return {0, 0};
    auto [lr, ls] = robTree(n->l); auto [rr, rs] = robTree(n->r);
    return {n->val + ls + rs, max(lr, ls) + max(rr, rs)};
}
// ==== bitmask-dp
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
// ==== digit-dp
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
// ==== game
// LC 486 / 877: two players take from either end. dp[l][r] = best score difference (mover minus opponent) on a[l..r].
bool firstPlayerWins(const vector<int>& a) {
    int n = a.size(); vector<int> dp(a);                        // length 1: take it
    for (int len = 2; len <= n; ++len)
        for (int l = 0; l + len <= n; ++l)
            dp[l] = max(a[l] - dp[l + 1], a[l + len - 1] - dp[l]);   // after my move the opponent becomes the mover
    return dp[0] >= 0;
}
// ==== deque-dp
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
// ==== prob-dp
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
// ==== end

int main() {
    assert(maxCoins({3,1,5,8}) == 167 && maxCoins({1,5}) == 10);
    assert(longestPalindromeSubseq("bbbab") == 4 && longestPalindromeSubseq("cbbd") == 2);
    assert(maxProfitCooldown({1,2,3,0,2}) == 3 && maxProfitCooldown({1}) == 0);
    assert(maxProfitK(2, {3,2,6,5,0,3}) == 7 && maxProfitK(2, {2,4,1}) == 2);
    Node* t = new Node(3); t->l = new Node(2); t->r = new Node(3); t->l->r = new Node(3); t->r->r = new Node(1);
    auto [a, b] = robTree(t); assert(max(a, b) == 7);
    delete t->l->r; delete t->r->r; delete t->l; delete t->r; delete t;
    assert(shortestPathLength({{1,2,3},{0},{0},{0}}) == 4);
    assert(shortestPathLength({{1},{0,2,4},{1,3,4},{2},{1,2}}) == 4);
    assert(minSessions({1,2,3}, 3) == 2 && minSessions({3,1,3,1,1}, 8) == 2 && minSessions({1,2,3,4,5}, 15) == 1);
    for (long long N : {0LL, 9LL, 10LL, 11LL, 100LL, 1234LL, 5000LL}) {      // brute force cross-check
        long long brute = 0;
        for (long long x = 0; x <= N; ++x) { string d = to_string(x); bool ok = true; for (size_t i = 1; i < d.size(); ++i) if (d[i] == d[i-1]) ok = false; brute += ok; }
        assert(countNoAdjacentEqual(N) == brute);
    }
    assert(!firstPlayerWins({1,5,2}) && firstPlayerWins({1,5,233,7}) && firstPlayerWins({5,3,4,5}));
    assert(maxResult({1,-1,-2,4,-7,3}, 2) == 7 && maxResult({10,-5,-2,4,0,3}, 3) == 17 && maxResult({1,-5,-20,4,-1,3,-6,-3}, 2) == 0);
    assert(abs(knightProbability(3, 2, 0, 0) - 0.0625) < 1e-9 && abs(knightProbability(1, 0, 0, 0) - 1) < 1e-9);
    {
        mt19937 g(4);
        for (int it = 0; it < 300; ++it) {
            int n = 1 + g() % 9, k = 1 + g() % 4; vector<int> a(n), dp(n, INT_MIN); for (int& x : a) x = (int)(g() % 21) - 10;
            dp[0] = a[0]; for (int i = 1; i < n; ++i) for (int j = max(0, i - k); j < i; ++j) dp[i] = max(dp[i], dp[j] + a[i]);
            assert(maxResult(a, k) == dp[n - 1]);
            for (int& x : a) x = abs(x);
            auto play = [&](auto&& self, int l, int r) -> int { return l > r ? 0 : max(a[l] - self(self, l + 1, r), a[r] - self(self, l, r - 1)); };
            assert(firstPlayerWins(a) == (play(play, 0, n - 1) >= 0));
        }
    }
    puts("dp part 2: all tests passed");
}
