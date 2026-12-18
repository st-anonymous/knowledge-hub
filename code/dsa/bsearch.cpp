#include <bits/stdc++.h>
using namespace std;

// ==== template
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
// ==== rotated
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
// ==== koko
// LC 875: minimum eating speed to finish all piles within h hours. Binary search on the answer.
int minEatingSpeed(const vector<int>& piles, int h) {
    int maxPile = *max_element(piles.begin(), piles.end());
    return (int)firstTrue(1, maxPile, [&](long long k) {
        long long hours = 0;
        for (int p : piles) hours += (p + k - 1) / k;            // ceil division
        return hours <= h;
    });
}
// ==== split-array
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
// ==== median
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
// ==== real-valued
// Square root to 1e-6 by iterating a fixed number of times (no epsilon comparisons needed).
double sqrtBisect(double x) {
    double lo = 0, hi = max(1.0, x);
    for (int it = 0; it < 100; ++it) {
        double mid = (lo + hi) / 2;
        (mid * mid < x ? lo : hi) = mid;
    }
    return lo;
}
// ==== end

int main() {
    vector<int> v{1, 3, 3, 5, 8};
    assert(firstTrue(0, 4, [&](long long i) { return v[i] >= 3; }) == 1);
    assert(firstTrue(0, 4, [&](long long i) { return v[i] > 8; }) == 5);
    assert(searchRotated({4, 5, 6, 7, 0, 1, 2}, 0) == 4);
    assert(searchRotated({4, 5, 6, 7, 0, 1, 2}, 3) == -1);
    assert(searchRotated({1}, 1) == 0);
    assert(minEatingSpeed({3, 6, 7, 11}, 8) == 4);
    assert(minEatingSpeed({30, 11, 23, 4, 20}, 5) == 30);
    assert(splitArray({7, 2, 5, 10, 8}, 2) == 18);
    assert(splitArray({1, 2, 3, 4, 5}, 2) == 9);
    assert(findMedianSortedArrays({1, 3}, {2}) == 2.0);
    assert(findMedianSortedArrays({1, 2}, {3, 4}) == 2.5);
    assert(findMedianSortedArrays({}, {1}) == 1.0);
    assert(fabs(sqrtBisect(2) - 1.41421356) < 1e-6);
    puts("binary search: all tests passed");
}
