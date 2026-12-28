#include <bits/stdc++.h>
using namespace std;
using ll = long long;

// ==== merge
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
// ==== inversions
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
// ==== quick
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
// ==== heap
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
// ==== counting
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
// ==== radix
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
// ==== bucket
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
// ==== largest
// LC 179: arrange numbers to form the largest value. Compare the two concatenations.
string largestNumber(const vector<int>& a) {
    vector<string> s; for (int x : a) s.push_back(to_string(x));
    sort(s.begin(), s.end(), [](const string& x, const string& y) { return x + y > y + x; });
    if (s.empty() || s[0] == "0") return "0";
    return accumulate(s.begin(), s.end(), string());
}
// ==== end

int main() {
    mt19937 rng(7);
    for (int it = 0; it < 500; ++it) {
        int n = rng() % 40, range = it % 2 ? 5 : 1000000000; vector<int> a(n);
        for (int& x : a) x = (int)(rng() % (2u * range + 1)) - range;
        auto want = a; sort(want.begin(), want.end());
        ll brute = 0; for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) brute += a[i] > a[j];
        int gap = 0; for (int i = 1; i < n; ++i) gap = max<ll>(gap, min<ll>(INT_MAX, (ll)want[i] - want[i - 1]));
        vector<int> buf(n);
        auto b = a; mergeSort(b, buf, 0, n); assert(b == want);
        b = a; assert(countInversions(b, buf, 0, n) == brute && b == want);
        b = a; quickSort(b, 0, n - 1, rng); assert(b == want);
        b = a; heapSort(b); assert(b == want);
        assert(radixSort(a) == want);
        assert(maximumGap(a) == gap);
    }
    vector<pair<int,char>> p{{2,'a'},{1,'b'},{2,'c'},{1,'d'}};
    auto q = countingSort(p, 3, [](auto& x) { return x.first; });
    assert((q == vector<pair<int,char>>{{1,'b'},{1,'d'},{2,'a'},{2,'c'}}));
    assert((radixSort({INT_MAX, -1, 0, INT_MIN}) == vector<int>{INT_MIN, -1, 0, INT_MAX}));
    assert(largestNumber({3,30,34,5,9}) == "9534330" && largestNumber({0,0}) == "0");
    puts("sorting: all tests passed");
}
