#include <bits/stdc++.h>
using namespace std;

// ==== subsets-dup
// LC 90: subsets with duplicates. Sort, then skip equal siblings at the same depth.
vector<vector<int>> subsetsWithDup(vector<int> a) {
    sort(a.begin(), a.end());
    vector<vector<int>> out; vector<int> cur;
    auto go = [&](auto&& self, int start) -> void {
        out.push_back(cur);
        for (int i = start; i < (int)a.size(); ++i) {
            if (i > start && a[i] == a[i - 1]) continue;        // same value already tried at this depth
            cur.push_back(a[i]); self(self, i + 1); cur.pop_back();
        }
    };
    go(go, 0);
    return out;
}
// ==== permutations-dup
// LC 47: unique permutations. Skip a duplicate unless its earlier twin is in use (keeps twins in order).
vector<vector<int>> permuteUnique(vector<int> a) {
    sort(a.begin(), a.end());
    vector<vector<int>> out; vector<int> cur; vector<bool> used(a.size());
    auto go = [&](auto&& self) -> void {
        if (cur.size() == a.size()) { out.push_back(cur); return; }
        for (int i = 0; i < (int)a.size(); ++i) {
            if (used[i] || (i > 0 && a[i] == a[i - 1] && !used[i - 1])) continue;
            used[i] = true; cur.push_back(a[i]); self(self); cur.pop_back(); used[i] = false;
        }
    };
    go(go);
    return out;
}
// ==== combination-sum
// LC 39: reuse allowed; pass i (not i+1) to allow reuse; prune once candidates exceed the remainder (sorted).
vector<vector<int>> combinationSum(vector<int> c, int target) {
    sort(c.begin(), c.end());
    vector<vector<int>> out; vector<int> cur;
    auto go = [&](auto&& self, int start, int rem) -> void {
        if (rem == 0) { out.push_back(cur); return; }
        for (int i = start; i < (int)c.size() && c[i] <= rem; ++i) {
            cur.push_back(c[i]); self(self, i, rem - c[i]); cur.pop_back();
        }
    };
    go(go, 0, target);
    return out;
}
// ==== n-queens
// LC 51/52: count solutions with bitmasks for columns and both diagonals.
int totalNQueens(int n) {
    int full = (1 << n) - 1, count = 0;
    auto go = [&](auto&& self, int cols, int d1, int d2) -> void {
        if (cols == full) { ++count; return; }
        for (int avail = full & ~(cols | d1 | d2); avail; avail &= avail - 1) {
            int bit = avail & -avail;                           // lowest free position
            self(self, cols | bit, (d1 | bit) << 1 & full, (d2 | bit) >> 1);
        }
    };
    go(go, 0, 0, 0);
    return count;
}
// ==== word-search
// LC 79: grid DFS with in-place marking; restore on the way out.
bool exist(vector<string> b, const string& w) {
    int R = b.size(), C = b[0].size();
    auto dfs = [&](auto&& self, int r, int c, int k) -> bool {
        if (k == (int)w.size()) return true;
        if (r < 0 || c < 0 || r >= R || c >= C || b[r][c] != w[k]) return false;
        char saved = b[r][c]; b[r][c] = '#';
        bool ok = self(self, r + 1, c, k + 1) || self(self, r - 1, c, k + 1) || self(self, r, c + 1, k + 1) || self(self, r, c - 1, k + 1);
        b[r][c] = saved;
        return ok;
    };
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) if (dfs(dfs, r, c, 0)) return true;
    return false;
}
// ==== palindrome-partition
// LC 131: precompute palindrome table so each check is O(1).
vector<vector<string>> partition(const string& s) {
    int n = s.size(); vector<vector<char>> pal(n, vector<char>(n, 0));
    for (int i = n - 1; i >= 0; --i) for (int j = i; j < n; ++j)
        pal[i][j] = s[i] == s[j] && (j - i < 2 || pal[i + 1][j - 1]);
    vector<vector<string>> out; vector<string> cur;
    auto go = [&](auto&& self, int start) -> void {
        if (start == n) { out.push_back(cur); return; }
        for (int end = start; end < n; ++end) if (pal[start][end]) {
            cur.push_back(s.substr(start, end - start + 1)); self(self, end + 1); cur.pop_back();
        }
    };
    go(go, 0);
    return out;
}
// ==== end

int main() {
    assert(subsetsWithDup({1,2,2}).size() == 6);
    assert(permuteUnique({1,1,2}).size() == 3 && permuteUnique({1,2,3}).size() == 6);
    auto cs = combinationSum({2,3,6,7}, 7); assert(cs.size() == 2);
    assert(combinationSum({2,3,5}, 8).size() == 3);
    assert(totalNQueens(4) == 2 && totalNQueens(8) == 92 && totalNQueens(1) == 1);
    vector<string> board{"ABCE","SFCS","ADEE"};
    assert(exist(board, "ABCCED") && exist(board, "SEE") && !exist(board, "ABCB"));
    assert(partition("aab").size() == 2 && partition("a").size() == 1);
    puts("backtracking: all tests passed");
}
