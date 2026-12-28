# Heaps and top-k

A heap answers "what is the best element right now?" in O(log n) per update. Senior-level heap questions are rarely about the heap itself: they test whether you pick the right **size** (k, not n), the right **direction** (min-heap for top-k largest), and when quickselect or bucket sort beats a heap.

:::tip Recognise it
"k largest / smallest / most frequent", "k-th element", "merge k sorted", "running median", "schedule with cooldown", "always pick the cheapest/biggest available", "meeting rooms needed". If the input is static and you need one k-th element, think quickselect first.
:::

## C++ heap cheat sheet

| Want | Declaration |
|---|---|
| Max-heap | `priority_queue<int> pq;` |
| Min-heap | `priority_queue<int, vector<int>, greater<int>> pq;` |
| Min-heap of pairs (by first, then second) | `priority_queue<P, vector<P>, greater<P>>` |
| Custom order | `auto cmp = [](const T& a, const T& b){ return a.cost > b.cost; }; priority_queue<T, vector<T>, decltype(cmp)> pq(cmp);` |
| Build from vector in O(n) | `priority_queue<int> pq(v.begin(), v.end());` or `make_heap` |

:::warn The comparator is inverted
`priority_queue` puts the element that compares **greatest** on top, so a comparator returning `a > b` gives a min-heap. Say it out loud in the interview; it is the most common bug.
:::

## A heap from scratch

"Implement a priority queue" is a common warm-up. The tree lives in an array, `push` sifts up and `pop` sifts down.

```cpp
// A min-heap from scratch. Children of i are 2i + 1 and 2i + 2, the parent is (i - 1) / 2.
class MinHeap {
    vector<int> a;
    void up(int i) { while (i && a[i] < a[(i - 1) / 2]) { swap(a[i], a[(i - 1) / 2]); i = (i - 1) / 2; } }
    void down(int i) {
        for (int n = a.size(); 2 * i + 1 < n; ) {
            int c = 2 * i + 1; if (c + 1 < n && a[c + 1] < a[c]) ++c;          // smaller child
            if (a[i] <= a[c]) return;
            swap(a[i], a[c]); i = c;
        }
    }
public:
    MinHeap() = default;
    explicit MinHeap(vector<int> v) : a(move(v)) { for (int i = (int)a.size() / 2 - 1; i >= 0; --i) down(i); }   // heapify: O(n)
    void push(int x) { a.push_back(x); up((int)a.size() - 1); }
    int top() const { return a[0]; }
    void pop() { a[0] = a.back(); a.pop_back(); if (!a.empty()) down(0); }
    bool empty() const { return a.empty(); }
};
```

Building from n items by sifting down from the last parent is O(n); n separate pushes cost O(n log n). [Heapsort](#dsa-sorting-page) uses the same sift-down.

## Top-k with a size-k heap (LC 347)

To keep the k **largest**, use a **min**-heap of size k: the root is the weakest of the current top k, so evicting it is O(log k). Total O(n log k), memory O(k), and it works on a stream.

```cpp
// LC 347: k most frequent. Min-heap of size k: O(n log k). Bucket sort gives O(n).
vector<int> topKFrequent(const vector<int>& nums, int k) {
    unordered_map<int,int> freq;
    for (int x : nums) ++freq[x];
    using P = pair<int,int>;                                    // (count, value)
    priority_queue<P, vector<P>, greater<P>> minHeap;           // smallest count on top
    for (auto& [v, c] : freq) {
        minHeap.push({c, v});
        if ((int)minHeap.size() > k) minHeap.pop();             // evict the weakest
    }
    vector<int> out;
    while (!minHeap.empty()) { out.push_back(minHeap.top().second); minHeap.pop(); }
    return out;
}
```

## Quickselect (LC 215)

Expected O(n), worst O(n²) (random pivot makes it vanishingly unlikely; introselect bounds it). A **3-way partition** keeps it linear when many values are equal. In C++, `nth_element` does this for you; write it by hand only if asked.

```cpp
// LC 215: k-th largest in expected O(n). Iterative Hoare-style partition with random pivot.
int findKthLargest(vector<int> a, int k) {
    int target = a.size() - k, lo = 0, hi = a.size() - 1;     // index in ascending order
    mt19937 rng(42);
    while (true) {
        int p = a[lo + rng() % (hi - lo + 1)];
        // 3-way partition: [lo,lt) < p, [lt,gt] == p, (gt,hi] > p  -- handles many duplicates
        int lt = lo, i = lo, gt = hi;
        while (i <= gt) {
            if (a[i] < p) swap(a[lt++], a[i++]);
            else if (a[i] > p) swap(a[i], a[gt--]);
            else ++i;
        }
        if (target < lt) hi = lt - 1;
        else if (target > gt) lo = gt + 1;
        else return p;
    }
}
```

| Approach | Time | Memory | Streaming? |
|---|---|---|---|
| Sort | O(n log n) | O(1) to O(n) | No |
| Size-k heap | O(n log k) | O(k) | Yes |
| Quickselect / `nth_element` | O(n) expected | In place | No |
| Bucket sort by frequency | O(n) | O(n) | No |

## K-way merge (LC 23)

One cursor per list in a min-heap. Used everywhere in systems: LSM-tree compaction, external sort, merging sorted shards.

```cpp
// LC 23 shape: merge k sorted lists. Heap holds one cursor per list: O(N log k).
vector<int> mergeKSorted(const vector<vector<int>>& lists) {
    using T = tuple<int,int,int>;                               // (value, list, index)
    priority_queue<T, vector<T>, greater<T>> pq;
    for (int i = 0; i < (int)lists.size(); ++i) if (!lists[i].empty()) pq.push({lists[i][0], i, 0});
    vector<int> out;
    while (!pq.empty()) {
        auto [v, li, idx] = pq.top(); pq.pop();
        out.push_back(v);
        if (idx + 1 < (int)lists[li].size()) pq.push({lists[li][idx + 1], li, idx + 1});
    }
    return out;
}
```

## Two heaps: running median (LC 295)

Max-heap for the lower half, min-heap for the upper half, sizes differ by at most one. Push through both heaps to keep order, then rebalance.

```cpp
// LC 295: running median with two heaps. lo = max-heap of the smaller half, hi = min-heap of the larger half.
class MedianFinder {
    priority_queue<int> lo;
    priority_queue<int, vector<int>, greater<int>> hi;
public:
    void add(int x) {
        lo.push(x);
        hi.push(lo.top()); lo.pop();                            // largest of lo moves up: keeps order
        if (hi.size() > lo.size()) { lo.push(hi.top()); hi.pop(); }   // lo may hold one extra
    }
    double median() const {
        return lo.size() > hi.size() ? lo.top() : (lo.top() + (double)hi.top()) / 2.0;
    }
};
```

Follow-up: sliding window median (LC 480) needs deletions; use two `multiset`s (erase by iterator) or lazy deletion with a hash map of pending removals.

## Greedy with a heap

Task scheduler (LC 621) has a closed form: the most frequent task defines (max − 1) frames of size n + 1.

```cpp
// LC 621: task scheduler. Greedy formula: the most frequent task sets the frame.
int leastInterval(const vector<char>& tasks, int n) {
    array<int,26> f{};
    for (char c : tasks) ++f[c - 'A'];
    int mx = *max_element(f.begin(), f.end());
    int countMax = count(f.begin(), f.end(), mx);
    return max<int>(tasks.size(), (mx - 1) * (n + 1) + countMax);
}
```

"Unlock, then take the best" (LC 502 IPO): sort by requirement, push newly affordable items into a max-heap, pop the best. The same shape solves course schedule III (630), minimum refuelling stops (871) and the meeting rooms family.

```cpp
// LC 502: IPO. Sort by capital; a max-heap of profits you can currently afford. Classic "unlock then pick best".
int findMaximizedCapital(int k, int w, const vector<int>& profits, const vector<int>& capital) {
    vector<pair<int,int>> proj;
    for (int i = 0; i < (int)profits.size(); ++i) proj.push_back({capital[i], profits[i]});
    sort(proj.begin(), proj.end());
    priority_queue<int> avail; size_t i = 0;
    while (k--) {
        while (i < proj.size() && proj[i].first <= w) avail.push(proj[i++].second);
        if (avail.empty()) break;
        w += avail.top(); avail.pop();
    }
    return w;
}
```

## Pitfalls

- **Wrong heap direction** for top-k (max-heap of all n is O(n log n) and O(n) memory).
- **Stale entries:** in Dijkstra-like or lazy-deletion problems, skip popped items whose value no longer matches the current best.
- **Pairs compare lexicographically**, so ties break by the second element; make sure that is what you want.
- **Overflow** in sums of profits or costs: `long long`.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 215 | Kth Largest Element | Quickselect vs heap | Medium |
| 347 | Top K Frequent Elements | Heap or bucket sort | Medium |
| 692 | Top K Frequent Words | Custom comparator with ties | Medium |
| 973 | K Closest Points | Max-heap of size k | Medium |
| 23 | Merge k Sorted Lists | K-way merge | Hard |
| 378 | Kth Smallest in Sorted Matrix | Heap or binary search on value | Medium |
| 295 | Find Median from Data Stream | Two heaps | Hard |
| 480 | Sliding Window Median | Deletions: multisets | Hard |
| 621 | Task Scheduler | Formula or simulation | Medium |
| 767 | Reorganize String | Greedy max-heap | Medium |
| 502 | IPO | Unlock then pick best | Hard |
| 253 | Meeting Rooms II | Min-heap of end times | Medium |
| 871 | Minimum Number of Refueling Stops | Unlock then pick best | Hard |

:::note Tested
Source: `code/dsa/heaps.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Quickselect is checked against sorting on 200 random arrays.
:::
