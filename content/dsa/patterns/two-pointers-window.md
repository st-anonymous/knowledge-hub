# Two pointers and sliding window

Two pointers exploit order (sorted input, or a monotonic condition) to cut an O(n²) search to O(n). Sliding window is the special case where both pointers move forward over a contiguous range. The senior-level variants: "exactly K" via "at most K", monotonic deques, and knowing when the pattern is invalid.

:::tip Recognise it
Contiguous subarray or substring, and a condition that stays true (or false) as the window grows: "at most K distinct", "no repeats", "sum ≤ S with positive values". Or a sorted array and a pair or triplet target.
:::

## Which variant?

| Shape | Movement | Typical problems |
|---|---|---|
| Opposite ends | l from left, r from right, move the side that can't improve | Pair sum in sorted array, container with most water, trapping rain water |
| Fixed-size window | Add right, drop left each step | Max of window, anagram search, averages |
| Variable window, longest | Grow right; shrink left while invalid; record after shrinking | Longest substring without repeats, at most K distinct |
| Variable window, shortest | Grow right; while valid, record and shrink | Minimum window substring, minimum size subarray sum |
| Count windows | Count of valid windows ending at r is `r - l + 1` | Subarrays with at most K distinct, product less than K |

## Template: variable window

```cpp
int l = 0;
for (int r = 0; r < n; ++r) {
    add(a[r]);
    while (invalid()) remove(a[l++]);
    best = max(best, r - l + 1);      // for "longest"; for "count" use ans += r - l + 1
}
```

## Opposite ends: 3Sum (LC 15)

Sort, fix the first element, then two pointers. The duplicate skipping is where most bugs live.

```cpp
// LC 15: all unique triplets summing to 0. Sort, fix one, two pointers on the rest. O(n^2)
vector<array<int, 3>> threeSum(vector<int> a) {
    sort(a.begin(), a.end());
    vector<array<int, 3>> out;
    int n = a.size();
    for (int i = 0; i < n - 2; ++i) {
        if (i && a[i] == a[i - 1]) continue;        // skip duplicate anchors
        if (a[i] > 0) break;
        int l = i + 1, r = n - 1;
        while (l < r) {
            int s = a[i] + a[l] + a[r];
            if (s < 0) ++l;
            else if (s > 0) --r;
            else {
                out.push_back({a[i], a[l], a[r]});
                while (l < r && a[l] == a[l + 1]) ++l;
                while (l < r && a[r] == a[r - 1]) --r;
                ++l; --r;
            }
        }
    }
    return out;
}
```

## Opposite ends: Trapping Rain Water (LC 42)

The side with the lower maximum wall determines the water level at that pointer, so it can be settled and moved. O(n) time, O(1) space; compare with the prefix-max arrays approach (O(n) space) and the monotonic stack approach.

```cpp
// LC 42: water trapped. Move the side with the lower wall: its level is already decided.
int trap(const vector<int>& h) {
    int l = 0, r = (int)h.size() - 1, lmax = 0, rmax = 0, water = 0;
    while (l < r) {
        if (h[l] < h[r]) { lmax = max(lmax, h[l]); water += lmax - h[l]; ++l; }
        else             { rmax = max(rmax, h[r]); water += rmax - h[r]; --r; }
    }
    return water;
}
```

## Longest window: no repeating characters (LC 3)

Instead of shrinking one step at a time, jump `left` past the previous occurrence. Note the `>= left` check: an old occurrence outside the window must not move `left` backwards (the "abba" case).

```cpp
// LC 3: longest substring without repeating characters. Variable window, jump left on repeat.
int lengthOfLongestSubstring(const string& s) {
    array<int, 256> last; last.fill(-1);
    int best = 0, left = 0;
    for (int i = 0; i < (int)s.size(); ++i) {
        unsigned char c = s[i];
        if (last[c] >= left) left = last[c] + 1;
        last[c] = i;
        best = max(best, i - left + 1);
    }
    return best;
}
```

## Shortest window: Minimum Window Substring (LC 76)

Track how many required characters are still `missing`. The counts can go negative for surplus characters, which is what lets the left side shrink correctly.

```cpp
// LC 76: smallest window of s containing all chars of t (with multiplicity). O(|s| + |t|)
string minWindow(const string& s, const string& t) {
    array<int, 128> need{};
    for (char c : t) ++need[c];
    int missing = t.size(), bestL = 0, bestLen = INT_MAX;
    for (int l = 0, r = 0; r < (int)s.size(); ++r) {
        if (need[s[r]]-- > 0) --missing;           // a needed char entered
        while (missing == 0) {                     // valid: shrink from the left
            if (r - l + 1 < bestLen) { bestLen = r - l + 1; bestL = l; }
            if (++need[s[l++]] > 0) ++missing;     // a needed char left
        }
    }
    return bestLen == INT_MAX ? "" : s.substr(bestL, bestLen);
}
```

## Monotonic deque: Sliding Window Maximum (LC 239)

Keep indices whose values are decreasing. The front is the window's max; anything smaller behind a newer, larger value can never be the max again. Each index enters and leaves once: O(n).

```cpp
// LC 239: max of every window of size k. Monotonic deque of indices, values decreasing. O(n)
vector<int> maxSlidingWindow(const vector<int>& a, int k) {
    deque<int> dq; vector<int> out;
    for (int i = 0; i < (int)a.size(); ++i) {
        if (!dq.empty() && dq.front() <= i - k) dq.pop_front();   // out of window
        while (!dq.empty() && a[dq.back()] <= a[i]) dq.pop_back(); // dominated
        dq.push_back(i);
        if (i >= k - 1) out.push_back(a[dq.front()]);
    }
    return out;
}
```

## Exactly K = at most K − at most (K−1) (LC 992)

"Exactly K distinct" isn't monotonic (adding an element can move you from K to K+1 and removing from K to K−1), so a single window can't count it. "At most K" is monotonic, and the difference gives exactly K.

```cpp
// LC 992: subarrays with exactly K distinct = atMost(K) - atMost(K-1)
long long atMost(const vector<int>& a, int k) {
    unordered_map<int, int> cnt; long long res = 0;
    for (int l = 0, r = 0; r < (int)a.size(); ++r) {
        if (cnt[a[r]]++ == 0) --k;
        while (k < 0) if (--cnt[a[l++]] == 0) ++k;
        res += r - l + 1;                          // every subarray ending at r starting in [l, r]
    }
    return res;
}
long long subarraysWithKDistinct(const vector<int>& a, int k) { return atMost(a, k) - atMost(a, k - 1); }
```

## When the pattern breaks

- **Negative numbers with sum conditions:** use prefix sums (see [hashing and prefix sums](#dsa-hashing)), or prefix plus monotonic deque for "at least K".
- **Non-contiguous selection:** that's DP or greedy, not a window.
- **Condition not monotonic in window size:** transform it (at most K trick) or choose another approach.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 15 | 3Sum | Duplicates | Medium |
| 16 / 18 | 3Sum Closest / 4Sum | Generalise k-sum | Medium |
| 11 | Container With Most Water | Greedy pointer move proof | Medium |
| 42 | Trapping Rain Water | Two pointers or stack | Hard |
| 3 | Longest Substring Without Repeating Characters | Jump left | Medium |
| 424 | Longest Repeating Character Replacement | Window valid if len − maxFreq ≤ k | Medium |
| 1004 | Max Consecutive Ones III | At most k zeros | Medium |
| 76 | Minimum Window Substring | Missing counter | Hard |
| 239 | Sliding Window Maximum | Monotonic deque | Hard |
| 992 | Subarrays with K Different Integers | Exactly = atMost difference | Hard |
| 713 | Subarray Product Less Than K | Count windows | Medium |
| 30 | Substring with Concatenation of All Words | Word-sized steps | Hard |
| 480 | Sliding Window Median | Two multisets | Hard |

## Quick check

:::q[mid] In Container With Most Water, why is it safe to move the shorter line?
The area is limited by the shorter line. Moving the taller line inward can only shrink the width while the height stays capped by the shorter line, so no better answer can involve the shorter line with any other partner inside. Discarding it loses nothing.
:::

:::q[senior] How would you compute the median of every window of size k?
Maintain two balanced multisets (or two heaps with lazy deletion): a max-side for the lower half and a min-side for the upper half. Insert the new element, erase the outgoing one, rebalance so sizes differ by at most one, and read the median from the tops. O(n log k). In C++ a single `multiset` with an iterator to the middle also works, moving the iterator on each insert and erase.
:::

:::q[senior] Why does "exactly K distinct" need the at-most trick?
Sliding windows require that once a window is invalid, every larger window with the same left end is also invalid. "At most K distinct" has that property; "exactly K" doesn't (a window with K distinct can be followed by valid and invalid extensions in any order relative to the left end). Counting at most K and subtracting at most K−1 turns it into two monotonic problems.
:::

:::note Tested
Every solution on this page compiles with `g++ -std=c++20 -Wall -Wextra` and passes the LeetCode sample cases under AddressSanitizer and UBSan.
:::
