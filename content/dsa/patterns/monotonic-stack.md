# Monotonic stack

A stack kept in increasing or decreasing order answers "nearest smaller or greater element on each side" for every index in O(n) total. That single primitive solves spans, histogram areas, contribution counting and greedy digit removal.

:::tip Recognise it
"Next greater / smaller element", "how many days until", "largest rectangle", "sum over all subarrays of min or max", "remove k digits to get the smallest number". Brute force is O(n²) by scanning left or right from each index.
:::

## The primitive

Each index is pushed and popped once, so the loop is O(n) despite the inner `while`. When an index is popped, the element causing the pop is its answer.

```cpp
// For each i, the index of the next element strictly greater (or n). Stack holds indices with decreasing values.
vector<int> nextGreater(const vector<int>& a) {
    int n = a.size(); vector<int> nxt(n, n); vector<int> st;
    for (int i = 0; i < n; ++i) {
        while (!st.empty() && a[st.back()] < a[i]) { nxt[st.back()] = i; st.pop_back(); }
        st.push_back(i);
    }
    return nxt;
}
```

| You want | Keep the stack | Pop while |
|---|---|---|
| Next greater | Decreasing values | `a[top] < a[i]` |
| Next smaller | Increasing values | `a[top] > a[i]` |
| Previous greater or smaller | Same stack; answer is the top **after** popping | |

## Spans (LC 739)

```cpp
// LC 739: days until a warmer temperature
vector<int> dailyTemperatures(const vector<int>& t) {
    vector<int> nxt = nextGreater(t), out(t.size());
    for (int i = 0; i < (int)t.size(); ++i) out[i] = nxt[i] == (int)t.size() ? 0 : nxt[i] - i;
    return out;
}
```

## Largest rectangle in a histogram (LC 84)

When a bar is popped, the current index is its first smaller bar on the right and the new top is its first smaller on the left, so its widest rectangle is known. A zero sentinel at the end flushes the stack.

```cpp
// LC 84: largest rectangle in a histogram. Each bar is the minimum of the widest window bounded by smaller bars.
long long largestRectangleArea(vector<int> h) {
    h.push_back(0);                                              // sentinel flushes the stack
    vector<int> st; long long best = 0;
    for (int i = 0; i < (int)h.size(); ++i) {
        while (!st.empty() && h[st.back()] >= h[i]) {
            long long height = h[st.back()]; st.pop_back();
            int left = st.empty() ? -1 : st.back();
            best = max(best, height * (i - left - 1));
        }
        st.push_back(i);
    }
    return best;
}
```

## 2D: maximal rectangle (LC 85)

Build a histogram of consecutive 1s per row and reuse LC 84: O(rows × cols).

```cpp
// LC 85: largest rectangle of 1s in a binary matrix = histogram per row
int maximalRectangle(const vector<string>& g) {
    if (g.empty()) return 0;
    vector<int> h(g[0].size(), 0); long long best = 0;
    for (const string& row : g) {
        for (size_t j = 0; j < row.size(); ++j) h[j] = row[j] == '1' ? h[j] + 1 : 0;
        best = max(best, largestRectangleArea(h));
    }
    return (int)best;
}
```

## Contribution technique (LC 907)

Instead of enumerating subarrays, count for each element how many subarrays it is the minimum of: (distance to previous smaller) × (distance to next smaller). Use strict on one side and non-strict on the other so equal values are counted exactly once.

```cpp
// LC 907: sum of min over all subarrays. Count how many subarrays each element is the minimum of.
int sumSubarrayMins(const vector<int>& a) {
    const long long MOD = 1'000'000'007;
    int n = a.size(); vector<int> left(n), right(n), st;
    for (int i = 0; i < n; ++i) {                                // previous smaller (strict)
        while (!st.empty() && a[st.back()] >= a[i]) st.pop_back();
        left[i] = st.empty() ? -1 : st.back(); st.push_back(i);
    }
    st.clear();
    for (int i = n - 1; i >= 0; --i) {                           // next smaller or equal: breaks ties once
        while (!st.empty() && a[st.back()] > a[i]) st.pop_back();
        right[i] = st.empty() ? n : st.back(); st.push_back(i);
    }
    long long ans = 0;
    for (int i = 0; i < n; ++i) ans = (ans + (long long)a[i] * (i - left[i]) % MOD * (right[i] - i)) % MOD;
    return (int)ans;
}
```

## Greedy with a stack (LC 402)

To make the smallest number, a digit should be removed when a smaller digit follows it. An increasing stack does exactly that.

```cpp
// LC 402: remove k digits to make the smallest number. Greedy with an increasing stack.
string removeKdigits(const string& num, int k) {
    string st;
    for (char c : num) {
        while (k && !st.empty() && st.back() > c) { st.pop_back(); --k; }
        st.push_back(c);
    }
    st.resize(st.size() - min<size_t>(k, st.size()));            // still k left: drop from the end
    size_t nz = st.find_first_not_of('0');
    return nz == string::npos ? "0" : st.substr(nz);
}
```

## Pitfalls

- **Ties:** decide strict vs non-strict comparisons deliberately; contribution problems double count if both sides are non-strict.
- **Store indices, not values,** so you can compute widths and distances.
- **Leftovers:** elements still on the stack have no next greater or smaller; give them the sentinel answer (n or −1).
- **Overflow:** areas and contribution sums need `long long` and often a modulus.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 496 / 503 | Next Greater Element I / II | Circular array: iterate 2n | Medium |
| 739 | Daily Temperatures | Spans | Medium |
| 901 | Online Stock Span | Streaming, store (price, span) | Medium |
| 84 | Largest Rectangle in Histogram | Both boundaries on pop | Hard |
| 85 | Maximal Rectangle | Histogram per row | Hard |
| 42 | Trapping Rain Water | Stack variant of two pointers | Hard |
| 907 | Sum of Subarray Minimums | Contribution, ties | Medium |
| 2104 | Sum of Subarray Ranges | Max contribution minus min contribution | Medium |
| 402 | Remove K Digits | Greedy increasing stack | Medium |
| 316 | Remove Duplicate Letters | Greedy plus last occurrence | Medium |
| 853 | Car Fleet | Sort then stack of arrival times | Medium |
| 1856 | Maximum Subarray Min-Product | Prefix sums plus boundaries | Medium |

## Quick check

:::q[mid] Why is the monotonic stack O(n) when it has a nested loop?
Each index is pushed exactly once and popped at most once, so the total work of all inner `while` iterations across the whole run is at most n. Amortised O(1) per element.
:::

:::q[senior] Sum of (max − min) over all subarrays in O(n)?
Compute the sum of subarray maximums and the sum of subarray minimums separately with the contribution technique (previous and next greater for max, previous and next smaller for min, strict on one side), then subtract. Each is O(n) with monotonic stacks.
:::

:::note Tested
Every solution on this page compiles with `g++ -std=c++20 -Wall -Wextra` and passes the LeetCode sample cases under AddressSanitizer and UBSan.
:::
