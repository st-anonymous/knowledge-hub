# Binary search and search on the answer

At senior level binary search is rarely "find x in a sorted array". It is a tool for **any monotonic yes/no question**: "can we finish with speed k?", "is there a split with max sum ≤ cap?". Recognising that shape, and writing one bug-free template, is the skill.

:::tip Recognise it
"Minimise the maximum", "maximise the minimum", "smallest k such that…", a huge answer range (up to 10^9 or 10^18) with a feasibility check that's easy in O(n). Or sorted or rotated data with an O(log n) requirement.
:::

## One template for everything

Frame every problem as: **find the first x where `ok(x)` becomes true**, where `ok` is false…false, true…true. Then the loop never changes; only the range and predicate do.

```cpp
// Find the first x in [lo, hi] where ok(x) is true, given ok is false...false true...true.
// Returns hi + 1 if never true. Works for any monotonic predicate, not just arrays.
template <class F>
long long firstTrue(long long lo, long long hi, F ok) {
    long long ans = hi + 1;
    while (lo <= hi) {
        long long mid = lo + (hi - lo) / 2;
        if (ok(mid)) { ans = mid; hi = mid - 1; }
        else lo = mid + 1;
    }
    return ans;
}
```

| Question | Range | Predicate |
|---|---|---|
| First index with a[i] ≥ t (lower bound) | [0, n−1] | `a[i] >= t` |
| Minimum speed to finish in h hours | [1, max] | hours(speed) ≤ h |
| Minimise largest subarray sum with m parts | [max, sum] | parts(cap) ≤ m |
| Maximise minimum distance between k items | first true of "not feasible" minus 1, or flip to last-true | placeable(d) |
| Smallest divisor with sum ≤ threshold | [1, max] | sum(ceil(a/d)) ≤ threshold |

For "maximise" problems, search for the first infeasible value and subtract one, or write the mirror `lastTrue`.

## Rotated arrays (LC 33)

```cpp
// LC 33: search in a rotated sorted array (distinct values). One half is always sorted.
int searchRotated(const vector<int>& a, int target) {
    int lo = 0, hi = (int)a.size() - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == target) return mid;
        if (a[lo] <= a[mid]) {                                   // left half sorted
            if (a[lo] <= target && target < a[mid]) hi = mid - 1; else lo = mid + 1;
        } else {                                                 // right half sorted
            if (a[mid] < target && target <= a[hi]) lo = mid + 1; else hi = mid - 1;
        }
    }
    return -1;
}
```

## Search on the answer: Koko (LC 875)

```cpp
// LC 875: minimum eating speed to finish all piles within h hours. Binary search on the answer.
int minEatingSpeed(const vector<int>& piles, int h) {
    int maxPile = *max_element(piles.begin(), piles.end());
    return (int)firstTrue(1, maxPile, [&](long long k) {
        long long hours = 0;
        for (int p : piles) hours += (p + k - 1) / k;            // ceil division
        return hours <= h;
    });
}
```

## Minimise the maximum: Split Array (LC 410)

Classic SDE2/3 question. The predicate uses a greedy that is optimal for a fixed cap: keep adding to the current part until it would overflow.

```cpp
// LC 410: split into m subarrays minimising the largest sum. "Minimise the maximum" -> search the answer.
int splitArray(const vector<int>& a, int m) {
    long long lo = *max_element(a.begin(), a.end()), hi = accumulate(a.begin(), a.end(), 0LL);
    return (int)firstTrue(lo, hi, [&](long long cap) {
        int parts = 1; long long cur = 0;
        for (int x : a) {
            if (cur + x > cap) { ++parts; cur = 0; }
            cur += x;
        }
        return parts <= m;                                       // greedy packing is optimal for a fixed cap
    });
}
```

## Partition search: median of two sorted arrays (LC 4)

Binary search over how many elements the smaller array contributes to the left half. The left half is valid when both cross-pairs are ordered.

```cpp
// LC 4: median of two sorted arrays in O(log(min(m, n))). Partition the smaller array.
double findMedianSortedArrays(const vector<int>& A, const vector<int>& B) {
    if (A.size() > B.size()) return findMedianSortedArrays(B, A);
    int m = A.size(), n = B.size(), half = (m + n + 1) / 2, lo = 0, hi = m;
    while (lo <= hi) {
        int i = (lo + hi) / 2, j = half - i;                     // i from A, j from B on the left side
        int aL = i ? A[i - 1] : INT_MIN, aR = i < m ? A[i] : INT_MAX;
        int bL = j ? B[j - 1] : INT_MIN, bR = j < n ? B[j] : INT_MAX;
        if (aL <= bR && bL <= aR) {
            if ((m + n) % 2) return max(aL, bL);
            return (max(aL, bL) + (double)min(aR, bR)) / 2;
        }
        if (aL > bR) hi = i - 1; else lo = i + 1;
    }
    return 0;                                                    // unreachable for valid input
}
```

## Real-valued search

For doubles, iterate a fixed number of times instead of comparing with an epsilon: 100 halvings is far below double precision.

```cpp
// Square root to 1e-6 by iterating a fixed number of times (no epsilon comparisons needed).
double sqrtBisect(double x) {
    double lo = 0, hi = max(1.0, x);
    for (int it = 0; it < 100; ++it) {
        double mid = (lo + hi) / 2;
        (mid * mid < x ? lo : hi) = mid;
    }
    return lo;
}
```

## Pitfalls

- **Overflow in mid:** `lo + (hi - lo) / 2`, and `long long` ranges when the answer can exceed 2^31.
- **Infinite loops:** come from mixing `lo < hi` with `hi = mid` and `lo = mid`. The first-true template with `ans` avoids it.
- **Non-monotonic predicate:** prove monotonicity out loud ("if speed k works, any faster speed works").
- **Predicate overflow:** hours can exceed `int` when k is small; use `long long`.
- **Duplicates in rotated arrays (LC 81):** when `a[lo] == a[mid] == a[hi]`, you can only shrink both ends by one, giving O(n) worst case.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 34 | Find First and Last Position | Two bounds | Medium |
| 33 / 81 | Search in Rotated Sorted Array I / II | Sorted half; duplicates | Medium |
| 153 | Find Minimum in Rotated Sorted Array | Compare with `a[hi]` | Medium |
| 162 | Find Peak Element | Binary search on slope | Medium |
| 875 | Koko Eating Bananas | Search on answer | Medium |
| 1011 | Capacity to Ship Packages Within D Days | Same as 410 | Medium |
| 410 | Split Array Largest Sum | Minimise the maximum | Hard |
| 1482 | Minimum Number of Days to Make m Bouquets | Search on days | Medium |
| 1552 | Magnetic Force Between Two Balls | Maximise the minimum | Medium |
| 4 | Median of Two Sorted Arrays | Partition search | Hard |
| 378 | Kth Smallest Element in a Sorted Matrix | Search on value, count ≤ mid | Medium |
| 2141 | Maximum Running Time of N Computers | Search on answer with capped sums | Hard |

## Quick check

:::q[mid] How do you know a problem can be solved by binary search on the answer?
The answer lies in a known numeric range, and there is a feasibility check that is monotonic in the answer: if x works, every larger (or smaller) x works too. And the check is cheap, usually O(n), so the total is O(n log range).
:::

:::q[senior] Why is the greedy check in Split Array correct?
For a fixed cap, packing elements into the current part until adding the next would exceed the cap minimises the number of parts: any valid partition can be transformed into the greedy one without increasing the count (an exchange argument: moving an element earlier never hurts later parts). So "greedy parts ≤ m" exactly decides feasibility.
:::

:::q[senior] Kth smallest in an n×n sorted matrix in better than O(k log n)?
Binary search on the value range [min, max]: for a candidate v, count elements ≤ v in O(n) by walking from the bottom-left corner (move right while ≤ v, adding the column height; else move up). The first v with count ≥ k is the answer. O(n log(max − min)).
:::

:::note Tested
Every solution on this page compiles with `g++ -std=c++20 -Wall -Wextra` and passes the LeetCode sample cases under AddressSanitizer and UBSan.
:::
