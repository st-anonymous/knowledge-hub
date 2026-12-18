#include <bits/stdc++.h>
using namespace std;

// ==== subarray-sum-k
// LC 560: count subarrays with sum exactly k (values may be negative)
int subarraySum(const vector<int>& a, int k) {
    unordered_map<long long, int> seen{{0, 1}};   // prefix sum -> count
    long long pre = 0; int ans = 0;
    for (int x : a) {
        pre += x;
        if (auto it = seen.find(pre - k); it != seen.end()) ans += it->second;
        ++seen[pre];
    }
    return ans;
}
// ==== contiguous-array
// LC 525: longest subarray with equal 0s and 1s
int findMaxLength(const vector<int>& a) {
    unordered_map<int, int> first{{0, -1}};       // balance -> first index seen
    int bal = 0, best = 0;
    for (int i = 0; i < (int)a.size(); ++i) {
        bal += a[i] ? 1 : -1;
        auto [it, inserted] = first.emplace(bal, i);
        if (!inserted) best = max(best, i - it->second);
    }
    return best;
}
// ==== divisible-by-k
// LC 974: count subarrays whose sum is divisible by k
int subarraysDivByK(const vector<int>& a, int k) {
    vector<int> cnt(k, 0); cnt[0] = 1;
    int pre = 0, ans = 0;
    for (int x : a) {
        pre = ((pre + x) % k + k) % k;              // C++ % can be negative: normalise
        ans += cnt[pre]++;
    }
    return ans;
}
// ==== longest-consecutive
// LC 128: longest run of consecutive integers, O(n)
int longestConsecutive(const vector<int>& a) {
    unordered_set<int> s(a.begin(), a.end());
    int best = 0;
    for (int x : s) {
        if (s.count(x - 1)) continue;               // only start from run beginnings
        int y = x;
        while (s.count(y + 1)) ++y;
        best = max(best, y - x + 1);
    }
    return best;
}
// ==== range-sum-2d
// LC 304: O(1) sub-rectangle sums after O(mn) build
struct NumMatrix {
    vector<vector<long long>> P;                    // P[i+1][j+1] = sum of rows 0..i, cols 0..j
    explicit NumMatrix(const vector<vector<int>>& m)
        : P(m.size() + 1, vector<long long>(m.empty() ? 1 : m[0].size() + 1, 0)) {
        for (size_t i = 0; i < m.size(); ++i)
            for (size_t j = 0; j < m[0].size(); ++j)
                P[i + 1][j + 1] = m[i][j] + P[i][j + 1] + P[i + 1][j] - P[i][j];
    }
    long long sumRegion(int r1, int c1, int r2, int c2) const {
        return P[r2 + 1][c2 + 1] - P[r1][c2 + 1] - P[r2 + 1][c1] + P[r1][c1];
    }
};
// ==== car-pooling
// LC 1094: difference array for range updates, then one prefix pass
bool carPooling(const vector<array<int, 3>>& trips, int capacity) {
    array<int, 1001> diff{};                        // locations 0..1000
    for (auto [n, from, to] : trips) { diff[from] += n; diff[to] -= n; }
    int load = 0;
    for (int d : diff) if ((load += d) > capacity) return false;
    return true;
}
// ==== end

int main() {
    assert(subarraySum({1, 1, 1}, 2) == 2);
    assert(subarraySum({1, -1, 0}, 0) == 3);
    assert(findMaxLength({0, 1, 0}) == 2);
    assert(findMaxLength({0, 1, 1, 1, 1, 1, 0, 0, 0}) == 6);
    assert(subarraysDivByK({4, 5, 0, -2, -3, 1}, 5) == 7);
    assert(longestConsecutive({100, 4, 200, 1, 3, 2}) == 4);
    NumMatrix nm({{3, 0, 1, 4, 2}, {5, 6, 3, 2, 1}, {1, 2, 0, 1, 5}, {4, 1, 0, 1, 7}, {1, 0, 3, 0, 5}});
    assert(nm.sumRegion(2, 1, 4, 3) == 8);
    assert(nm.sumRegion(1, 1, 2, 2) == 11);
    assert(!carPooling({{{2, 1, 5}, {3, 3, 7}}}, 4));
    assert(carPooling({{{2, 1, 5}, {3, 3, 7}}}, 5));
    puts("hashing: all tests passed");
}
