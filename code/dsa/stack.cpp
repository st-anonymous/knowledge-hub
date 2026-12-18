#include <bits/stdc++.h>
using namespace std;

// ==== next-greater
// For each i, the index of the next element strictly greater (or n). Stack holds indices with decreasing values.
vector<int> nextGreater(const vector<int>& a) {
    int n = a.size(); vector<int> nxt(n, n); vector<int> st;
    for (int i = 0; i < n; ++i) {
        while (!st.empty() && a[st.back()] < a[i]) { nxt[st.back()] = i; st.pop_back(); }
        st.push_back(i);
    }
    return nxt;
}
// ==== daily-temps
// LC 739: days until a warmer temperature
vector<int> dailyTemperatures(const vector<int>& t) {
    vector<int> nxt = nextGreater(t), out(t.size());
    for (int i = 0; i < (int)t.size(); ++i) out[i] = nxt[i] == (int)t.size() ? 0 : nxt[i] - i;
    return out;
}
// ==== histogram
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
// ==== maximal-rectangle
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
// ==== subarray-mins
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
// ==== remove-k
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
// ==== end

int main() {
    assert((nextGreater({2, 1, 2, 4, 3}) == vector<int>{3, 2, 3, 5, 5}));
    assert((dailyTemperatures({73, 74, 75, 71, 69, 72, 76, 73}) == vector<int>{1, 1, 4, 2, 1, 1, 0, 0}));
    assert(largestRectangleArea({2, 1, 5, 6, 2, 3}) == 10);
    assert(largestRectangleArea({2, 4}) == 4);
    assert(maximalRectangle({"10100", "10111", "11111", "10010"}) == 6);
    assert(sumSubarrayMins({3, 1, 2, 4}) == 17);
    assert(sumSubarrayMins({11, 81, 94, 43, 3}) == 444);
    assert(removeKdigits("1432219", 3) == "1219");
    assert(removeKdigits("10200", 1) == "200");
    assert(removeKdigits("10", 2) == "0");
    puts("monotonic stack: all tests passed");
}
