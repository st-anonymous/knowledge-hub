#include <bits/stdc++.h>
using namespace std;

// ==== top-k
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
// ==== quickselect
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
// ==== k-way-merge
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
// ==== median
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
// ==== scheduler
// LC 621: task scheduler. Greedy formula: the most frequent task sets the frame.
int leastInterval(const vector<char>& tasks, int n) {
    array<int,26> f{};
    for (char c : tasks) ++f[c - 'A'];
    int mx = *max_element(f.begin(), f.end());
    int countMax = count(f.begin(), f.end(), mx);
    return max<int>(tasks.size(), (mx - 1) * (n + 1) + countMax);
}
// ==== ipo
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
// ==== binary-heap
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
// ==== end

int main() {
    auto t = topKFrequent({1,1,1,2,2,3}, 2); sort(t.begin(), t.end());
    assert((t == vector<int>{1,2}));
    assert(findKthLargest({3,2,1,5,6,4}, 2) == 5);
    assert(findKthLargest({3,2,3,1,2,4,5,5,6}, 4) == 4);
    assert(findKthLargest(vector<int>(1000, 7), 500) == 7);
    // random check against sort
    mt19937 r(1);
    for (int it = 0; it < 200; ++it) {
        int n = 1 + r() % 50; vector<int> a(n); for (int& x : a) x = r() % 20;
        int k = 1 + r() % n; vector<int> s = a; sort(s.rbegin(), s.rend());
        assert(findKthLargest(a, k) == s[k - 1]);
    }
    assert((mergeKSorted({{1,4,5},{1,3,4},{2,6},{}}) == vector<int>{1,1,2,3,4,4,5,6}));
    MedianFinder m; m.add(1); m.add(2); assert(m.median() == 1.5); m.add(3); assert(m.median() == 2);
    m.add(-5); m.add(100); assert(m.median() == 2);
    assert(leastInterval({'A','A','A','B','B','B'}, 2) == 8);
    assert(leastInterval({'A','C','A','B','D','B'}, 1) == 6);
    assert(findMaximizedCapital(2, 0, {1,2,3}, {0,1,1}) == 4);
    {
        mt19937 g(5);
        for (int it = 0; it < 200; ++it) {
            vector<int> v(g() % 20); for (int& x : v) x = g() % 10;
            MinHeap h(v); priority_queue<int, vector<int>, greater<int>> pq(v.begin(), v.end());
            for (int op = 0; op < 40; ++op) {
                if (g() % 2 || pq.empty()) { int x = g() % 10; h.push(x); pq.push(x); } else { h.pop(); pq.pop(); }
                assert(h.empty() == pq.empty() && (pq.empty() || h.top() == pq.top()));
            }
        }
    }
    puts("heaps: all tests passed");
}
