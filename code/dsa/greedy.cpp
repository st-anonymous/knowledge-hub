#include <bits/stdc++.h>
using namespace std;

// ==== merge-intervals
// LC 56: sort by start, merge overlapping.
vector<vector<int>> mergeIntervals(vector<vector<int>> v) {
    sort(v.begin(), v.end());
    vector<vector<int>> out;
    for (auto& iv : v) {
        if (out.empty() || out.back()[1] < iv[0]) out.push_back(iv);
        else out.back()[1] = max(out.back()[1], iv[1]);
    }
    return out;
}
// ==== non-overlapping
// LC 435: max non-overlapping set = sort by END, take earliest finishing (exchange argument). Answer removes the rest.
int eraseOverlapIntervals(vector<vector<int>> v) {
    sort(v.begin(), v.end(), [](auto& a, auto& b) { return a[1] < b[1]; });
    int kept = 0, end = INT_MIN;
    for (auto& iv : v) if (iv[0] >= end) { ++kept; end = iv[1]; }
    return v.size() - kept;
}
// ==== meeting-rooms
// LC 253: rooms needed = max overlap. Sweep line over sorted starts and ends.
int minMeetingRooms(const vector<vector<int>>& v) {
    vector<int> s, e;
    for (auto& iv : v) { s.push_back(iv[0]); e.push_back(iv[1]); }
    sort(s.begin(), s.end()); sort(e.begin(), e.end());
    int rooms = 0, best = 0;
    for (size_t i = 0, j = 0; i < s.size(); ++i) {
        while (j < e.size() && e[j] <= s[i]) { --rooms; ++j; }   // end before start frees a room (half-open)
        best = max(best, ++rooms);
    }
    return best;
}
// ==== jump-game
// LC 45: minimum jumps with BFS-like levels over the farthest reach.
int jump(const vector<int>& a) {
    int jumps = 0, curEnd = 0, far = 0;
    for (int i = 0; i + 1 < (int)a.size(); ++i) {
        far = max(far, i + a[i]);
        if (i == curEnd) { ++jumps; curEnd = far; }
    }
    return jumps;
}
// ==== gas-station
// LC 134: if total gas >= total cost a solution exists; start after the last point where the tank went negative.
int canCompleteCircuit(const vector<int>& gas, const vector<int>& cost) {
    int total = 0, tank = 0, start = 0;
    for (size_t i = 0; i < gas.size(); ++i) {
        total += gas[i] - cost[i]; tank += gas[i] - cost[i];
        if (tank < 0) { start = i + 1; tank = 0; }
    }
    return total >= 0 ? start : -1;
}
// ==== partition-labels
// LC 763: extend the current part to the last occurrence of every char seen.
vector<int> partitionLabels(const string& s) {
    array<int,26> last{}; for (int i = 0; i < (int)s.size(); ++i) last[s[i] - 'a'] = i;
    vector<int> out; int start = 0, end = 0;
    for (int i = 0; i < (int)s.size(); ++i) {
        end = max(end, last[s[i] - 'a']);
        if (i == end) { out.push_back(end - start + 1); start = i + 1; }
    }
    return out;
}
// ==== candy
// LC 135: two passes satisfy left and right neighbour constraints independently, then take the max.
int candy(const vector<int>& r) {
    int n = r.size(); vector<int> c(n, 1);
    for (int i = 1; i < n; ++i) if (r[i] > r[i - 1]) c[i] = c[i - 1] + 1;
    for (int i = n - 2; i >= 0; --i) if (r[i] > r[i + 1]) c[i] = max(c[i], c[i + 1] + 1);
    return accumulate(c.begin(), c.end(), 0);
}
// ==== end

int main() {
    assert((mergeIntervals({{1,3},{2,6},{8,10},{15,18}}) == vector<vector<int>>{{1,6},{8,10},{15,18}}));
    assert((mergeIntervals({{1,4},{4,5}}) == vector<vector<int>>{{1,5}}));
    assert(eraseOverlapIntervals({{1,2},{2,3},{3,4},{1,3}}) == 1 && eraseOverlapIntervals({{1,2},{1,2},{1,2}}) == 2);
    assert(minMeetingRooms({{0,30},{5,10},{15,20}}) == 2 && minMeetingRooms({{7,10},{2,4}}) == 1 && minMeetingRooms({{1,5},{5,10}}) == 1);
    assert(jump({2,3,1,1,4}) == 2 && jump({0}) == 0 && jump({2,3,0,1,4}) == 2);
    assert(canCompleteCircuit({1,2,3,4,5}, {3,4,5,1,2}) == 3 && canCompleteCircuit({2,3,4}, {3,4,3}) == -1);
    assert((partitionLabels("ababcbacadefegdehijhklij") == vector<int>{9,7,8}));
    assert(candy({1,0,2}) == 5 && candy({1,2,2}) == 4);
    // brute-force check of the interval scheduling greedy
    mt19937 rng(9);
    for (int it = 0; it < 300; ++it) {
        int n = 1 + rng() % 8; vector<vector<int>> v;
        for (int i = 0; i < n; ++i) { int a = rng() % 20, b = a + 1 + rng() % 6; v.push_back({a, b}); }
        int bestKeep = 0;
        for (int m = 0; m < (1 << n); ++m) {
            vector<vector<int>> pick; for (int i = 0; i < n; ++i) if (m >> i & 1) pick.push_back(v[i]);
            sort(pick.begin(), pick.end()); bool ok = true;
            for (size_t i = 1; i < pick.size(); ++i) if (pick[i][0] < pick[i - 1][1]) ok = false;
            if (ok) bestKeep = max(bestKeep, (int)pick.size());
        }
        assert(eraseOverlapIntervals(v) == n - bestKeep);
    }
    puts("greedy: all tests passed");
}
