# Array techniques

A handful of array tricks come up so often that interviewers treat them as vocabulary: Kadane's algorithm, majority vote, the Dutch national flag, cyclic sort, next permutation and matrix walks. Each is a few lines long. The senior bar is stating the **invariant** that makes it correct, not just recalling the code.

:::tip Recognise it
"Maximum subarray", "appears more than n/2 times", "sort three values in one pass", "values are 1 to n, find the missing or duplicate one in O(1) space", "next greater arrangement", "rotate or spiral a matrix in place". O(1) extra space on an array is the usual hint.
:::

## Which technique?

| Signal | Technique | Cost |
|---|---|---|
| Best contiguous sum, negatives allowed | Kadane | O(n), O(1) |
| Best contiguous sum with a length or sum **condition** | [Sliding window](#dsa-window) or [prefix sums](#dsa-hashing) | O(n) |
| Element with more than n/2 or n/3 copies | Boyer-Moore vote | O(n), O(1) |
| Partition into two or three groups in place | Dutch national flag | O(n), O(1) |
| Values are a permutation of 1..n, with some missing or repeated | Cyclic sort or sign marking | O(n), O(1) |
| Next arrangement in dictionary order | Next permutation | O(n), O(1) |
| Combine everything to the left with everything to the right | Prefix and suffix passes | O(n) |

## Kadane's algorithm (LC 53)

Invariant: `cur` is the best sum of a subarray that **ends at i**. A negative running sum can only hurt what follows, so drop it.

```cpp
// LC 53: maximum subarray sum. Either extend the best sum ending at i-1, or start fresh at i.
int maxSubArray(const vector<int>& a) {
    int cur = a[0], best = a[0];
    for (size_t i = 1; i < a.size(); ++i) {
        cur = max(a[i], cur + a[i]);
        best = max(best, cur);
    }
    return best;
}
```

It is linear DP with one variable: `dp[i] = max(a[i], dp[i-1] + a[i])`. To return the range as well, remember the start each time you restart at `a[i]`.

## Kadane variants (LC 918, 152)

```cpp
// LC 918: circular version. Either a normal subarray, or everything except the minimum subarray.
int maxSubarraySumCircular(const vector<int>& a) {
    int total = 0, curMax = 0, best = INT_MIN, curMin = 0, worst = INT_MAX;
    for (int x : a) {
        curMax = max(x, curMax + x); best = max(best, curMax);
        curMin = min(x, curMin + x); worst = min(worst, curMin);
        total += x;
    }
    return best < 0 ? best : max(best, total - worst);          // all negative: the wrap case would be empty
}
// LC 152: maximum product. A negative number swaps the roles of max and min, so track both.
int maxProduct(const vector<int>& a) {
    int hi = a[0], lo = a[0], best = a[0];
    for (size_t i = 1; i < a.size(); ++i) {
        if (a[i] < 0) swap(hi, lo);
        hi = max(a[i], hi * a[i]);
        lo = min(a[i], lo * a[i]);
        best = max(best, hi);
    }
    return best;
}
```

- **Circular:** a wrapping subarray is the complement of a non-wrapping one, so its best sum is `total - minimum subarray`. If every value is negative, that complement is empty, which the problem does not allow.
- **Product:** a negative value turns the smallest product into the largest, so carry both.
- **2D (max sum rectangle):** fix a pair of rows, collapse the columns between them into one array and run Kadane: O(rows² × cols).

## Boyer-Moore majority vote (LC 169, 229)

Cancel pairs of different values. A value with more than half of the copies cannot be cancelled completely.

```cpp
// LC 169: Boyer-Moore vote. Pair off different values; a value with more than n/2 copies survives.
int majorityElement(const vector<int>& a) {
    int cand = 0, votes = 0;
    for (int x : a) {
        if (votes == 0) cand = x;
        votes += x == cand ? 1 : -1;
    }
    return cand;                                                // verify with a second pass if a majority is not guaranteed
}
// LC 229: all values with more than n/3 copies. At most two can exist, so keep two candidates, then verify.
vector<int> majorityElementII(const vector<int>& a) {
    int c1 = 0, c2 = 0, v1 = 0, v2 = 0;
    for (int x : a) {
        if (v1 && x == c1) ++v1;
        else if (v2 && x == c2) ++v2;
        else if (!v1) { c1 = x; v1 = 1; }
        else if (!v2) { c2 = x; v2 = 1; }
        else { --v1; --v2; }                                    // three different values cancel out
    }
    vector<int> out; int n = a.size();
    if (v1 && count(a.begin(), a.end(), c1) > n / 3) out.push_back(c1);
    if (v2 && count(a.begin(), a.end(), c2) > n / 3) out.push_back(c2);
    return out;
}
```

The vote only gives a **candidate**. If the problem does not guarantee a majority, a second counting pass is required. For "more than n/k", keep k − 1 candidates.

## Dutch national flag (LC 75)

```cpp
// LC 75: Dutch national flag. Invariant: [0,lo) are 0, [lo,i) are 1, [i,hi] unknown, (hi,n) are 2.
void sortColors(vector<int>& a) {
    int lo = 0, i = 0, hi = (int)a.size() - 1;
    while (i <= hi) {
        if (a[i] == 0) swap(a[lo++], a[i++]);
        else if (a[i] == 2) swap(a[i], a[hi--]);                // do not advance i: the swapped-in value is unseen
        else ++i;
    }
}
```

This is the 3-way partition inside [quicksort](#dsa-sorting-page) and [quickselect](#dsa-heaps-topk). The classic bug is advancing `i` after swapping with `hi`.

## Cyclic sort and index marking (LC 41, 442)

When values lie in 1..n, the array itself can act as the hash table: value v belongs at index v − 1.

```cpp
// LC 41: first missing positive in O(n) time and O(1) space. Put value v at index v - 1, then scan.
int firstMissingPositive(vector<int> a) {
    int n = a.size();
    for (int i = 0; i < n; ++i)
        while (a[i] >= 1 && a[i] <= n && a[a[i] - 1] != a[i]) swap(a[i], a[a[i] - 1]);
    for (int i = 0; i < n; ++i) if (a[i] != i + 1) return i + 1;
    return n + 1;
}
// LC 442: values 1..n, find those that appear twice. The sign of a[v-1] is a "seen v" flag.
vector<int> findDuplicates(vector<int> a) {
    vector<int> out;
    for (int x : vector<int>(a)) {
        int i = abs(x) - 1;
        if (a[i] < 0) out.push_back(i + 1); else a[i] = -a[i];
    }
    return out;
}
```

The `while` inside the `for` is still O(n): every swap puts at least one value in its final place, so there are at most n swaps. The condition compares **values** (`a[a[i] - 1] != a[i]`), not indices, or duplicates loop forever.

If the array must not be modified, [Floyd's cycle detection](#dsa-lists-page) solves "find the duplicate" (LC 287) by treating `i → a[i]` as a linked list.

## Next permutation and rotation (LC 31, 189)

```cpp
// LC 31: next permutation in lexicographic order, in place.
void nextPermutation(vector<int>& a) {
    int i = (int)a.size() - 2;
    while (i >= 0 && a[i] >= a[i + 1]) --i;                     // pivot: last position that can still grow
    if (i >= 0) {
        int j = (int)a.size() - 1;
        while (a[j] <= a[i]) --j;                               // smallest larger value in the descending suffix
        swap(a[i], a[j]);
    }
    reverse(a.begin() + i + 1, a.end());                        // make the suffix as small as possible
}
// LC 189: rotate right by k with three reversals, O(1) space.
void rotateRight(vector<int>& a, int k) {
    k %= (int)a.size();
    reverse(a.begin(), a.end());
    reverse(a.begin(), a.begin() + k);
    reverse(a.begin() + k, a.end());
}
```

Why it works: the suffix after the pivot is descending, so it is already at its maximum. Grow the pivot by the smallest possible amount, then reset the suffix to its minimum by reversing it.

## Prefix and suffix passes (LC 238)

```cpp
// LC 238: product of all other elements, no division. Prefix products left to right, suffix right to left.
vector<int> productExceptSelf(const vector<int>& a) {
    int n = a.size(); vector<int> out(n, 1);
    for (int i = 1; i < n; ++i) out[i] = out[i - 1] * a[i - 1];
    for (int i = n - 1, suffix = 1; i >= 0; --i) { out[i] *= suffix; suffix *= a[i]; }
    return out;
}
```

## Matrix walks (LC 48, 54, 240)

```cpp
// LC 48: rotate an n x n matrix 90 degrees clockwise in place = transpose, then reverse each row.
void rotateImage(vector<vector<int>>& m) {
    int n = m.size();
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) swap(m[i][j], m[j][i]);
    for (auto& row : m) reverse(row.begin(), row.end());
}
// LC 54: spiral order with four shrinking borders.
vector<int> spiralOrder(const vector<vector<int>>& m) {
    vector<int> out;
    int top = 0, bottom = (int)m.size() - 1, left = 0, right = (int)m[0].size() - 1;
    while (top <= bottom && left <= right) {
        for (int c = left; c <= right; ++c) out.push_back(m[top][c]);
        ++top;
        for (int r = top; r <= bottom; ++r) out.push_back(m[r][right]);
        --right;
        if (top <= bottom) { for (int c = right; c >= left; --c) out.push_back(m[bottom][c]); --bottom; }
        if (left <= right) { for (int r = bottom; r >= top; --r) out.push_back(m[r][left]); ++left; }
    }
    return out;
}
// LC 240: rows and columns both sorted. From the top-right corner each step discards a row or a column.
bool searchMatrix(const vector<vector<int>>& m, int target) {
    int r = 0, c = (int)m[0].size() - 1;
    while (r < (int)m.size() && c >= 0) {
        if (m[r][c] == target) return true;
        m[r][c] > target ? --c : ++r;
    }
    return false;
}
```

Rotate counter-clockwise by transposing and then reversing the **columns**. In the spiral, the two `if` checks matter for a single remaining row or column; without them, cells are printed twice.

## Pitfalls

- **Initialise Kadane with `a[0]`,** not 0, or an all-negative array returns 0.
- **Products overflow quickly:** check the constraints and use `long long`.
- **Skipping verification** after the majority vote.
- **`k` larger than n** in rotations: take `k %= n` first.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 53 | Maximum Subarray | Kadane | Medium |
| 918 | Maximum Sum Circular Subarray | Total minus minimum | Medium |
| 152 | Maximum Product Subarray | Track min and max | Medium |
| 1186 | Maximum Subarray Sum with One Deletion | Two Kadane states | Medium |
| 121 | Best Time to Buy and Sell Stock | Kadane on daily differences | Easy |
| 169 / 229 | Majority Element I / II | Vote, verify | Easy / Medium |
| 75 | Sort Colors | Dutch flag | Medium |
| 41 | First Missing Positive | Cyclic sort | Hard |
| 442 / 448 | Find All Duplicates / Disappeared Numbers | Sign marking | Medium / Easy |
| 287 | Find the Duplicate Number | Floyd, array is read-only | Medium |
| 31 | Next Permutation | Pivot, swap, reverse | Medium |
| 189 | Rotate Array | Three reversals | Medium |
| 238 | Product of Array Except Self | Prefix and suffix | Medium |
| 48 / 54 / 73 | Rotate Image / Spiral Matrix / Set Matrix Zeroes | In-place matrix work | Medium |

## Quick check

:::q[mid] Why does Kadane's algorithm give the right answer?
Every subarray ends somewhere, so the answer is the maximum over i of the best sum ending at i. That best sum either starts at i or extends the best sum ending at i − 1, and nothing else is possible. Taking the larger of the two at each step is therefore exact.
:::

:::q[senior] How do you find the majority element in a distributed stream split over many machines?
Run Boyer-Moore per shard and send (candidate, votes) to a reducer. Merging two results works like the algorithm itself: equal candidates add votes; different ones subtract and the larger survives. A second pass counts the final candidate exactly. For "top items above n/k", the generalisation with k − 1 counters is the Misra-Gries summary, which is also mergeable.
:::

:::q[senior] First missing positive must run in O(n) time with O(1) space. Why is it allowed to use the input as a hash table?
The answer is always in 1..n+1, because n slots cannot hold more than n different positives. So only values 1..n matter, and there are exactly n indices to record them in. Placing v at index v − 1 (or marking its sign) stores the "seen" bit without extra memory. Say that it modifies the input, and ask whether that is acceptable.
:::

:::note Tested
Source: `code/dsa/arrays.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. The one-dimensional solutions are cross-checked against brute force or the standard library on 500 random arrays.
:::
