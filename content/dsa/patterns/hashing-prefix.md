# Hashing and prefix sums

The workhorse pattern for subarray questions. At senior level the easy cases are assumed; interviewers probe negatives (where sliding windows break), modular arithmetic, 2D extensions and the "first occurrence" vs "count" distinction.

:::tip Recognise it
"Count or find subarrays whose sum / balance / remainder equals something", values can be **negative**, n up to 10^5 so O(n) or O(n log n). If all values are positive and the condition is monotonic, a sliding window is usually simpler.
:::

## The core identity

sum(i+1..j) = P[j] − P[i], where P is the prefix sum. "A subarray ending at j with sum k" becomes "an earlier prefix equal to P[j] − k". Store earlier prefixes in a hash map as you scan.

| Question asks for | Store in the map | Seed |
|---|---|---|
| Number of subarrays | prefix value → count | `{0: 1}` |
| Longest subarray | prefix value → **first** index | `{0: -1}` |
| Shortest subarray | prefix value → **last** index | `{0: -1}` |
| Divisible by k | prefix mod k → count (normalise negatives) | `cnt[0] = 1` |

## Count subarrays with sum k (LC 560)

```cpp
// LC 560: count subarrays with sum exactly k (values may be negative)
int subarraySum(const vector<int>& a, int k) {
    unordered_map<long long, int> seen{{0, 1}};   // prefix sum -> count
    long long pre = 0; int ans = 0;
    for (int x : a) {
        pre += x;
        if (auto it = seen.find(pre - k); it != seen.end()) ans += it->second;
        ++seen[pre];
    }
    return ans;
}
```

Why not a sliding window: with negative numbers, extending the window can decrease the sum, so "shrink when too big" is wrong.

## Longest balanced subarray (LC 525)

Map 0 to −1 and 1 to +1; a balanced subarray is a zero-sum subarray. Keep the **first** index each balance was seen to maximise length.

```cpp
// LC 525: longest subarray with equal 0s and 1s
int findMaxLength(const vector<int>& a) {
    unordered_map<int, int> first{{0, -1}};       // balance -> first index seen
    int bal = 0, best = 0;
    for (int i = 0; i < (int)a.size(); ++i) {
        bal += a[i] ? 1 : -1;
        auto [it, inserted] = first.emplace(bal, i);
        if (!inserted) best = max(best, i - it->second);
    }
    return best;
}
```

## Divisible by k (LC 974)

Two prefixes with the same remainder bound a subarray divisible by k. In C++ and Java `%` keeps the sign of the dividend, so normalise.

```cpp
// LC 974: count subarrays whose sum is divisible by k
int subarraysDivByK(const vector<int>& a, int k) {
    vector<int> cnt(k, 0); cnt[0] = 1;
    int pre = 0, ans = 0;
    for (int x : a) {
        pre = ((pre + x) % k + k) % k;              // C++ % can be negative: normalise
        ans += cnt[pre]++;
    }
    return ans;
}
```

## Hash set for O(n) "sorting" (LC 128)

Only start counting from numbers with no predecessor; each number is visited at most twice, so O(n) despite the nested loop.

```cpp
// LC 128: longest run of consecutive integers, O(n)
int longestConsecutive(const vector<int>& a) {
    unordered_set<int> s(a.begin(), a.end());
    int best = 0;
    for (int x : s) {
        if (s.count(x - 1)) continue;               // only start from run beginnings
        int y = x;
        while (s.count(y + 1)) ++y;
        best = max(best, y - x + 1);
    }
    return best;
}
```

## 2D prefix sums (LC 304)

Inclusion-exclusion: add the two overlapping rectangles, subtract their overlap. Use `long long` when values or sizes are large.

```cpp
// LC 304: O(1) sub-rectangle sums after O(mn) build
struct NumMatrix {
    vector<vector<long long>> P;                    // P[i+1][j+1] = sum of rows 0..i, cols 0..j
    explicit NumMatrix(const vector<vector<int>>& m)
        : P(m.size() + 1, vector<long long>(m.empty() ? 1 : m[0].size() + 1, 0)) {
        for (size_t i = 0; i < m.size(); ++i)
            for (size_t j = 0; j < m[0].size(); ++j)
                P[i + 1][j + 1] = m[i][j] + P[i][j + 1] + P[i + 1][j] - P[i][j];
    }
    long long sumRegion(int r1, int c1, int r2, int c2) const {
        return P[r2 + 1][c2 + 1] - P[r1][c2 + 1] - P[r2 + 1][c1] + P[r1][c1];
    }
};
```

## Difference arrays (LC 1094)

The inverse of a prefix sum: many range updates in O(1) each, then one prefix pass to materialise. Use for "add x to range [l, r)" batches, booking and capacity problems, sweep lines.

```cpp
// LC 1094: difference array for range updates, then one prefix pass
bool carPooling(const vector<array<int, 3>>& trips, int capacity) {
    array<int, 1001> diff{};                        // locations 0..1000
    for (auto [n, from, to] : trips) { diff[from] += n; diff[to] -= n; }
    int load = 0;
    for (int d : diff) if ((load += d) > capacity) return false;
    return true;
}
```

## Pitfalls seniors are expected to avoid

- **Overflow:** prefix sums of 10^5 values up to 10^9 overflow `int`. Use `long long`.
- **Map seeding:** forgetting `{0: 1}` misses subarrays that start at index 0.
- **Order of operations:** query the map *before* inserting the current prefix, or a zero-length subarray gets counted.
- **unordered_map worst case:** adversarial inputs can force collisions (a known Codeforces hack). In interviews mention a custom hash (splitmix64) or `map` as fallback.
- **First vs last index:** for "longest", never overwrite the stored index.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 560 | Subarray Sum Equals K | Count with negatives | Medium |
| 525 | Contiguous Array | Balance transform | Medium |
| 974 | Subarray Sums Divisible by K | Modular prefix | Medium |
| 523 | Continuous Subarray Sum | Mod plus length ≥ 2 (store first index) | Medium |
| 128 | Longest Consecutive Sequence | Hash set, O(n) | Medium |
| 304 | Range Sum Query 2D | 2D prefix | Medium |
| 1074 | Number of Submatrices That Sum to Target | 2D to 1D reduction plus LC 560 | Hard |
| 1094 | Car Pooling | Difference array | Medium |
| 370 / 1109 | Range Addition / Corporate Flight Bookings | Difference array | Medium |
| 325 | Maximum Size Subarray Sum Equals k | First index | Medium |
| 862 | Shortest Subarray with Sum at Least K | Prefix plus monotonic deque (negatives) | Hard |
| 438 | Find All Anagrams in a String | Frequency hashing in a window | Medium |

## Quick check

:::q[mid] Why does a sliding window fail for "subarray sum equals k" when values can be negative?
A window relies on monotonicity: adding an element only increases the sum, removing only decreases it, so you know which side to move. With negatives, adding can decrease the sum, so you can't decide whether to grow or shrink. Prefix sums with a hash map don't need monotonicity.
:::

:::q[senior] How do you count submatrices summing to a target in O(rows² × cols)?
Fix a pair of rows (top, bottom); collapse the columns between them into a 1D array of column sums (using per-column prefix sums, O(1) per column). Now it's "count subarrays with sum target" on that array, solved with a prefix-sum hash map in O(cols). Total O(rows² × cols); iterate over the smaller dimension squared.
:::

:::q[senior] Shortest subarray with sum at least K when values can be negative (LC 862)?
Compute prefix sums. Scan j while keeping a deque of indices with increasing prefix values. While P[j] − P[deque.front] ≥ K, record the length and pop the front (no later j can do better with it). Before pushing j, pop from the back any index with prefix ≥ P[j] (it is never a better start). O(n).
:::

:::note Tested
Every solution on this page compiles with `g++ -std=c++20 -Wall -Wextra` and passes the LeetCode sample cases under AddressSanitizer and UBSan.
:::
