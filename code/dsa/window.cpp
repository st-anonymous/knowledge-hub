#include <bits/stdc++.h>
using namespace std;

// ==== three-sum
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
// ==== trap
// LC 42: water trapped. Move the side with the lower wall: its level is already decided.
int trap(const vector<int>& h) {
    int l = 0, r = (int)h.size() - 1, lmax = 0, rmax = 0, water = 0;
    while (l < r) {
        if (h[l] < h[r]) { lmax = max(lmax, h[l]); water += lmax - h[l]; ++l; }
        else             { rmax = max(rmax, h[r]); water += rmax - h[r]; --r; }
    }
    return water;
}
// ==== longest-unique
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
// ==== min-window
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
// ==== window-max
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
// ==== k-distinct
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
// ==== end

int main() {
    auto t = threeSum({-1, 0, 1, 2, -1, -4});
    assert((t == vector<array<int, 3>>{{-1, -1, 2}, {-1, 0, 1}}));
    assert(trap({0, 1, 0, 2, 1, 0, 1, 3, 2, 1, 2, 1}) == 6);
    assert(trap({4, 2, 0, 3, 2, 5}) == 9);
    assert(lengthOfLongestSubstring("abcabcbb") == 3);
    assert(lengthOfLongestSubstring("pwwkew") == 3);
    assert(lengthOfLongestSubstring("abba") == 2);
    assert(minWindow("ADOBECODEBANC", "ABC") == "BANC");
    assert(minWindow("a", "aa") == "");
    assert((maxSlidingWindow({1, 3, -1, -3, 5, 3, 6, 7}, 3) == vector<int>{3, 3, 5, 5, 6, 7}));
    assert(subarraysWithKDistinct({1, 2, 1, 2, 3}, 2) == 7);
    assert(subarraysWithKDistinct({1, 2, 1, 3, 4}, 3) == 3);
    puts("window: all tests passed");
}
