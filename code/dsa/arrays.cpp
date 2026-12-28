#include <bits/stdc++.h>
using namespace std;

// ==== kadane
// LC 53: maximum subarray sum. Either extend the best sum ending at i-1, or start fresh at i.
int maxSubArray(const vector<int>& a) {
    int cur = a[0], best = a[0];
    for (size_t i = 1; i < a.size(); ++i) {
        cur = max(a[i], cur + a[i]);
        best = max(best, cur);
    }
    return best;
}
// ==== kadane-circular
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
// ==== majority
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
// ==== dutch
// LC 75: Dutch national flag. Invariant: [0,lo) are 0, [lo,i) are 1, [i,hi] unknown, (hi,n) are 2.
void sortColors(vector<int>& a) {
    int lo = 0, i = 0, hi = (int)a.size() - 1;
    while (i <= hi) {
        if (a[i] == 0) swap(a[lo++], a[i++]);
        else if (a[i] == 2) swap(a[i], a[hi--]);                // do not advance i: the swapped-in value is unseen
        else ++i;
    }
}
// ==== cyclic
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
// ==== nextperm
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
// ==== matrix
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
// ==== product
// LC 238: product of all other elements, no division. Prefix products left to right, suffix right to left.
vector<int> productExceptSelf(const vector<int>& a) {
    int n = a.size(); vector<int> out(n, 1);
    for (int i = 1; i < n; ++i) out[i] = out[i - 1] * a[i - 1];
    for (int i = n - 1, suffix = 1; i >= 0; --i) { out[i] *= suffix; suffix *= a[i]; }
    return out;
}
// ==== end

int main() {
    assert(maxSubArray({-2,1,-3,4,-1,2,1,-5,4}) == 6 && maxSubArray({-3,-1,-2}) == -1);
    assert(maxSubarraySumCircular({5,-3,5}) == 10 && maxSubarraySumCircular({-3,-2,-3}) == -2);
    assert(maxProduct({2,3,-2,4}) == 6 && maxProduct({-2,3,-4}) == 24 && maxProduct({-2,0,-1}) == 0);
    mt19937 rng(1);
    for (int it = 0; it < 500; ++it) {
        int n = 1 + rng() % 8; vector<int> a(n); for (int& x : a) x = (int)(rng() % 11) - 5;
        int s = INT_MIN, circ = INT_MIN, pr = INT_MIN;
        for (int i = 0; i < n; ++i) { int sum = 0, p = 1;
            for (int len = 1; len <= n; ++len) { sum += a[(i + len - 1) % n]; circ = max(circ, sum);
                if (i + len <= n) { s = max(s, sum); p *= a[i + len - 1]; pr = max(pr, p); } } }
        assert(maxSubArray(a) == s && maxSubarraySumCircular(a) == circ && maxProduct(a) == pr);
        vector<int> b(n); for (int& x : b) x = rng() % 3;
        map<int,int> f; for (int x : b) ++f[x];
        vector<int> want; for (auto [v, c] : f) { if (c > n / 2) assert(majorityElement(b) == v); if (c > n / 3) want.push_back(v); }
        auto got = majorityElementII(b); sort(got.begin(), got.end()); assert(got == want);
        auto c = b, d = b; sortColors(c); sort(d.begin(), d.end()); assert(c == d);
        int miss = 1; while (count(a.begin(), a.end(), miss)) ++miss; assert(firstMissingPositive(a) == miss);
        auto p = a, q = a; nextPermutation(p); next_permutation(q.begin(), q.end()); assert(p == q);
        int k = rng() % 20; p = a; q = a; rotateRight(p, k); rotate(q.begin(), q.end() - k % n, q.end()); assert(p == q);
        auto pe = productExceptSelf(a);
        for (int i = 0; i < n; ++i) { int w = 1; for (int j = 0; j < n; ++j) if (j != i) w *= a[j]; assert(pe[i] == w); }
    }
    assert((findDuplicates({4,3,2,7,8,2,3,1}) == vector<int>{2,3}));
    vector<vector<int>> m{{1,2,3},{4,5,6},{7,8,9}};
    assert((spiralOrder(m) == vector<int>{1,2,3,6,9,8,7,4,5}));
    assert((spiralOrder({{1,2,3,4},{5,6,7,8},{9,10,11,12}}) == vector<int>{1,2,3,4,8,12,11,10,9,5,6,7}));
    assert((spiralOrder({{1},{2},{3}}) == vector<int>{1,2,3}));
    rotateImage(m); assert((m == vector<vector<int>>{{7,4,1},{8,5,2},{9,6,3}}));
    vector<vector<int>> s{{1,4,7},{2,5,8},{3,6,9}};
    for (int x = 1; x <= 9; ++x) assert(searchMatrix(s, x));
    assert(!searchMatrix(s, 0) && !searchMatrix(s, 10));
    puts("arrays: all tests passed");
}
