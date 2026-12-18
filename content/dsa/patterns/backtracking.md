# Backtracking

Backtracking is DFS over a tree of choices: choose, recurse, un-choose. Every problem in this family reduces to three decisions: **what is the state**, **what are the choices at each step**, and **when do you prune**. Senior signal: handling duplicates correctly, pruning early, and stating the exponential complexity honestly.

:::tip Recognise it
"All", "every", "list all combinations / permutations / partitions / placements", small n (≤ 15 to 20). If the question asks only for a **count** or an **optimum**, check whether DP applies first; backtracking enumerates, DP aggregates.
:::

## The template

```text
go(state):
    if state is complete: record it; return
    for choice in choices(state):
        if not valid(choice): continue       # prune
        apply(choice)
        go(state)
        undo(choice)                          # restore exactly
```

| Family | Choices | Avoid duplicates by |
|---|---|---|
| Subsets / combinations | Next index ≥ start | Sort; skip `a[i] == a[i-1]` when `i > start` |
| Permutations | Any unused index | Sort; skip a twin unless the previous twin is used |
| Combination sum with reuse | Index ≥ current (pass `i`, not `i + 1`) | Sorted candidates; break when too big |
| Partitions | Next cut position | Precompute validity (palindrome table) |
| Grid paths | 4 neighbours | Mark in place, restore after |
| Placement (N-Queens, Sudoku) | Free cells | Bitmasks for constraints |

## Subsets with duplicates (LC 90)

```cpp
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
```

## Unique permutations (LC 47)

```cpp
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
```

## Combination sum (LC 39)

Sorting makes the `break` valid: once a candidate exceeds the remainder, all later ones do too.

```cpp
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
```

## N-Queens with bitmasks (LC 52)

Three masks track attacked columns and diagonals; shifting the diagonal masks per row keeps every validity check O(1).

```cpp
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
```

## Word search (LC 79)

Mark the cell in place instead of a visited set, and restore it on return. For many words, use a trie ([tries](#dsa-tries-page), LC 212).

```cpp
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
```

## Palindrome partitioning (LC 131)

```cpp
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
```

## Complexity, honestly

| Problem | Output size / time |
|---|---|
| Subsets | 2^n subsets, O(n × 2^n) to copy them |
| Permutations | n! permutations, O(n × n!) |
| N-Queens | Roughly O(n!) with pruning |
| Word search | O(R × C × 3^L) for word length L |

Say these out loud; interviewers expect you to know that backtracking is exponential and why the constraints are small.

## Pitfalls

- **Forgetting to undo** a change (or undoing in the wrong order).
- **Copying the path on every call** instead of push and pop: turns O(n) per leaf into much more.
- **Duplicate results** from equal values: sort and apply the right skip rule for the family.
- **Pruning after recursing** instead of before.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 78 / 90 | Subsets I / II | Duplicates rule | Medium |
| 46 / 47 | Permutations I / II | Used array, twins rule | Medium |
| 39 / 40 | Combination Sum I / II | Reuse vs no reuse, duplicates | Medium |
| 216 | Combination Sum III | Fixed size | Medium |
| 17 | Letter Combinations of a Phone Number | Mapping | Medium |
| 22 | Generate Parentheses | Count open and close | Medium |
| 131 | Palindrome Partitioning | Precomputed table | Medium |
| 93 | Restore IP Addresses | Segment validity | Medium |
| 79 | Word Search | In-place marking | Medium |
| 51 / 52 | N-Queens | Bitmasks | Hard |
| 37 | Sudoku Solver | Most constrained cell first | Hard |
| 698 | Partition to K Equal Sum Subsets | Sort descending, prune equal buckets | Medium |
| 301 | Remove Invalid Parentheses | BFS by removals, or DFS with counts | Hard |

:::note Tested
Source: `code/dsa/backtrack.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`.
:::
