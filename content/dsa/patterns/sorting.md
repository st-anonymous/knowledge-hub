# Sorting algorithms

You will almost always call `std::sort`, but interviewers still ask how sorting works, because it tests recursion, partitioning, stability and lower bounds in one topic. The practical skill is spotting problems that are **modified sorts**: counting inversions inside merge sort, or beating O(n log n) when the keys are small integers.

:::tip Recognise it
"Count pairs i < j with a condition on the values" → merge sort or a [Fenwick tree](#dsa-range-page). "Values are small integers", "O(n) required" → counting, radix or bucket sort. "Data does not fit in memory" → external merge sort. "k-th element only" → [quickselect](#dsa-heaps-topk), not a full sort.
:::

## Comparison table

| Algorithm | Best | Average | Worst | Extra space | Stable |
|---|---|---|---|---|---|
| Insertion | O(n) | O(n²) | O(n²) | O(1) | Yes |
| Selection | O(n²) | O(n²) | O(n²) | O(1) | No |
| Bubble (with early exit) | O(n) | O(n²) | O(n²) | O(1) | Yes |
| Merge | O(n log n) | O(n log n) | O(n log n) | O(n) | Yes |
| Quick | O(n log n) | O(n log n) | O(n²) | O(log n) stack | No |
| Heap | O(n log n) | O(n log n) | O(n log n) | O(1) | No |
| Counting (keys 0..K−1) | O(n + K) | O(n + K) | O(n + K) | O(n + K) | Yes |
| Radix (d digits, base B) | O(d(n + B)) | O(d(n + B)) | O(d(n + B)) | O(n + B) | Yes |
| Bucket (evenly spread keys) | O(n) | O(n) | O(n²) | O(n) | Depends on the inner sort |

**Lower bound:** a comparison sort must tell n! orders apart, and each comparison gives one bit, so it needs at least log₂(n!) = Θ(n log n) comparisons. Counting and radix sort avoid the bound because they read digits instead of comparing.

## Merge sort (LC 912)

```cpp
// LC 912: merge sort. Stable, O(n log n) always, O(n) extra space.
void mergeSort(vector<int>& a, vector<int>& buf, int lo, int hi) {    // sorts [lo, hi)
    if (hi - lo < 2) return;
    int mid = lo + (hi - lo) / 2;
    mergeSort(a, buf, lo, mid); mergeSort(a, buf, mid, hi);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) buf[k++] = a[j] < a[i] ? a[j++] : a[i++];    // take left on ties: stable
    while (i < mid) buf[k++] = a[i++];
    while (j < hi) buf[k++] = a[j++];
    copy(buf.begin() + lo, buf.begin() + hi, a.begin() + lo);
}
```

## Counting inversions while merging

The merge step already knows how many left elements are larger than the right element being placed. The same trick solves reverse pairs (LC 493, with a separate counting loop before each merge) and count of smaller numbers after self (LC 315).

```cpp
// Count pairs i < j with a[i] > a[j]. When a right element is placed, it jumps over every left element still waiting.
ll countInversions(vector<int>& a, vector<int>& buf, int lo, int hi) {
    if (hi - lo < 2) return 0;
    int mid = lo + (hi - lo) / 2;
    ll inv = countInversions(a, buf, lo, mid) + countInversions(a, buf, mid, hi);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (a[j] < a[i]) { inv += mid - i; buf[k++] = a[j++]; }
        else buf[k++] = a[i++];
    }
    while (i < mid) buf[k++] = a[i++];
    while (j < hi) buf[k++] = a[j++];
    copy(buf.begin() + lo, buf.begin() + hi, a.begin() + lo);
    return inv;
}
```

## Quicksort

```cpp
// Quicksort with a random pivot and 3-way partition. Recurse into the smaller side only: O(log n) stack.
void quickSort(vector<int>& a, int lo, int hi, mt19937& rng) {        // sorts [lo, hi]
    while (lo < hi) {
        int p = a[lo + rng() % (hi - lo + 1)];
        int lt = lo, i = lo, gt = hi;
        while (i <= gt) {
            if (a[i] < p) swap(a[lt++], a[i++]);
            else if (a[i] > p) swap(a[i], a[gt--]);
            else ++i;
        }
        if (lt - lo < hi - gt) { quickSort(a, lo, lt - 1, rng); lo = gt + 1; }
        else { quickSort(a, gt + 1, hi, rng); hi = lt - 1; }
    }
}
```

- **Random pivot** makes the O(n²) case vanishingly unlikely for any input; a fixed first-element pivot hits it on sorted data.
- **3-way partition** keeps arrays with many equal values fast.
- **Recursing into the smaller side** and looping on the larger one bounds the stack at O(log n).

## Heapsort

```cpp
// Heapsort: build a max-heap in O(n), then move the root to the end n times. In place, not stable.
void siftDown(vector<int>& a, int i, int n) {
    while (true) {
        int big = i, l = 2 * i + 1, r = l + 1;
        if (l < n && a[l] > a[big]) big = l;
        if (r < n && a[r] > a[big]) big = r;
        if (big == i) return;
        swap(a[i], a[big]); i = big;
    }
}
void heapSort(vector<int>& a) {
    int n = a.size();
    for (int i = n / 2 - 1; i >= 0; --i) siftDown(a, i, n);
    for (int end = n - 1; end > 0; --end) { swap(a[0], a[end]); siftDown(a, 0, end); }
}
```

Building the heap bottom-up is O(n), not O(n log n): half of the nodes are leaves and do no work, a quarter move at most one level, and so on. The sum converges to about 2n.

## Counting sort and radix sort

```cpp
// Counting sort by a key in [0, K). Prefix counts give each key's end position; the backward pass keeps it stable.
template <class T, class Key>
vector<T> countingSort(const vector<T>& a, int K, Key key) {
    vector<int> pos(K, 0);
    for (const T& x : a) ++pos[key(x)];
    partial_sum(pos.begin(), pos.end(), pos.begin());
    vector<T> out(a.size());
    for (int i = (int)a.size() - 1; i >= 0; --i) out[--pos[key(a[i])]] = a[i];
    return out;
}
```

```cpp
// LSD radix sort for 32-bit ints: four stable counting passes, one byte at a time. O(4 * (n + 256)).
vector<int> radixSort(const vector<int>& a) {
    vector<unsigned> u(a.size());
    transform(a.begin(), a.end(), u.begin(), [](int x) { return (unsigned)x ^ 0x80000000u; });   // flip sign: negatives first
    for (int shift = 0; shift < 32; shift += 8)
        u = countingSort(u, 256, [&](unsigned x) { return (x >> shift) & 255; });
    vector<int> out(a.size());
    transform(u.begin(), u.end(), out.begin(), [](unsigned x) { return (int)(x ^ 0x80000000u); });
    return out;
}
```

Radix sort relies on each pass being **stable**: when two numbers tie on the current byte, the order from the lower bytes must survive.

## Buckets and the pigeonhole idea (LC 164)

```cpp
// LC 164: maximum gap between sorted neighbours in O(n). The answer is at least ceil((hi-lo)/(n-1)),
// so with buckets of that width it always lies between buckets, never inside one.
int maximumGap(const vector<int>& a) {
    int n = a.size(); if (n < 2) return 0;
    auto [mn, mx] = minmax_element(a.begin(), a.end());
    ll lo = *mn, hi = *mx; if (lo == hi) return 0;
    ll width = max(1LL, (hi - lo + n - 2) / (n - 1));
    vector<pair<ll,ll>> b((hi - lo) / width + 1, {LLONG_MAX, LLONG_MIN});      // min and max per bucket
    for (ll x : a) { auto& [bl, bh] = b[(x - lo) / width]; bl = min(bl, x); bh = max(bh, x); }
    ll best = 0, prev = lo;
    for (auto [bl, bh] : b) if (bl != LLONG_MAX) { best = max(best, bl - prev); prev = bh; }
    return (int)best;
}
```

[Top K frequent elements](#dsa-heaps-topk) (LC 347) is the other classic: use the frequency as the bucket index, because it cannot exceed n.

## Custom order (LC 179)

```cpp
// LC 179: arrange numbers to form the largest value. Compare the two concatenations.
string largestNumber(const vector<int>& a) {
    vector<string> s; for (int x : a) s.push_back(to_string(x));
    sort(s.begin(), s.end(), [](const string& x, const string& y) { return x + y > y + x; });
    if (s.empty() || s[0] == "0") return "0";
    return accumulate(s.begin(), s.end(), string());
}
```

The comparator is valid because "x+y > y+x" is a consistent (transitive) order. A comparator that is not a strict weak ordering is undefined behaviour in `std::sort`; see the [C++ toolkit](#dsa-cpp).

## What the standard libraries use

| Library call | Algorithm | Stable |
|---|---|---|
| C++ `std::sort` | Introsort in the common implementations: quicksort that switches to heapsort when it gets too deep, with insertion sort for small ranges. O(n log n) worst case is guaranteed since C++11 | No |
| C++ `std::stable_sort` | Merge sort; O(n log n) with a buffer, O(n log² n) without | Yes |
| C++ `std::nth_element` | Introselect, O(n) on average | No |
| Java `Arrays.sort(int[])` | Dual-pivot quicksort | Not relevant for primitives |
| Java `Arrays.sort(Object[])`, `List.sort` | TimSort: merge sort that uses runs already in order | Yes |

## Pitfalls

- **Stability:** sorting by a second key and then by the first only works if the second pass is stable.
- **Counting sort with a huge range:** O(n + K) is worse than O(n log n) when K is far larger than n.
- **`a - b` comparators** overflow. Compare, do not subtract.
- **`mid` and boundary mixing:** choose half-open `[lo, hi)` or closed `[lo, hi]` and keep to it.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 912 | Sort an Array | Write merge, heap or quick by hand | Medium |
| 88 | Merge Sorted Array | Fill from the back | Easy |
| 148 | Sort List | Merge sort on a [linked list](#dsa-lists-page) | Medium |
| 315 | Count of Smaller Numbers After Self | Merge sort or Fenwick | Hard |
| 493 | Reverse Pairs | Count before merging | Hard |
| 327 | Count of Range Sum | Merge sort on prefix sums | Hard |
| 164 | Maximum Gap | Buckets or radix | Medium |
| 179 | Largest Number | Concatenation comparator | Medium |
| 274 | H-Index | Counting sort by citations | Medium |
| 451 | Sort Characters By Frequency | Bucket by frequency | Medium |
| 324 | Wiggle Sort II | Median plus 3-way partition | Medium |
| 56 | Merge Intervals | Sort first; see [greedy](#dsa-greedy-page) | Medium |

## Quick check

:::q[mid] When would you choose merge sort over quicksort?
When you need stability, a guaranteed O(n log n), sequential access (linked lists, files on disk), or natural parallelism. Quicksort usually wins on in-memory arrays because it works in place and is cache friendly.
:::

:::q[senior] Sort 1 TB of records with 16 GB of memory.
External merge sort. Read about 12 GB at a time, sort in memory and write sorted runs (roughly 80 to 90 of them). Then do a k-way merge with a [min-heap](#dsa-heaps-topk) of one cursor per run, using large read buffers so the disk access stays sequential. One merge pass is enough here: 90 runs with 100 MB buffers need about 9 GB. To go faster, split by key range over several machines and sort each range independently, which is how a MapReduce or Spark sort works.
:::

:::q[senior] Sort 100 million 32-bit integers. Can you beat std::sort?
Yes, with LSD radix sort: four passes over the data with 256 counters each, so the work is linear. It needs a second buffer of the same size (400 MB here) and flips the sign bit so negatives come first. If the values lie in a small range, a single counting sort is better still. Measure it, because memory bandwidth, not the operation count, is the limit at this size.
:::

:::note Tested
Source: `code/dsa/sorting.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Every sort is checked against `std::sort`, and the inversion count against brute force, on 500 random arrays.
:::
