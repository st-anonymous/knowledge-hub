#include <bits/stdc++.h>
using namespace std;

// ==== heaps
void heaps() {
    priority_queue<int> maxh;                                   // max-heap by default
    priority_queue<int, vector<int>, greater<int>> minh;        // min-heap
    auto cmp = [](const pair<int,int>& a, const pair<int,int>& b) {
        return a.second > b.second;                             // "a goes below b": min by .second
    };
    priority_queue<pair<int,int>, vector<pair<int,int>>, decltype(cmp)> byDist(cmp);
    byDist.push({1, 5}); byDist.push({2, 3});
    assert(byDist.top().first == 2);
    maxh.push(3); minh.push(3);
}
// ==== ordered
void ordered() {
    vector<int> v{1, 3, 3, 5, 8};
    auto lo = lower_bound(v.begin(), v.end(), 3) - v.begin();  // first >= 3 -> 1
    auto hi = upper_bound(v.begin(), v.end(), 3) - v.begin();  // first  > 3 -> 3
    assert(lo == 1 && hi == 3);

    set<int> s{10, 20, 30};
    auto it = s.lower_bound(15);                               // member function: O(log n)
    assert(*it == 20 && *prev(it) == 10);

    multiset<int> ms{5, 5, 7};
    ms.erase(ms.find(5));                                       // erase ONE copy; ms.erase(5) removes all
    assert(ms.count(5) == 1);

    map<int, int> m{{1, 10}, {5, 50}};
    auto f = m.upper_bound(3);                                  // floor/ceiling queries on keys
    assert(f->first == 5 && prev(f)->first == 1);
}
// ==== hashing
struct SplitMix {                                               // collision-resistant hash for unordered_map
    static uint64_t mix(uint64_t x) {
        x += 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }
    size_t operator()(uint64_t x) const {
        static const uint64_t seed = chrono::steady_clock::now().time_since_epoch().count();
        return mix(x + seed);
    }
};
struct PairHash {                                               // pair keys need a hash
    size_t operator()(const pair<int,int>& p) const {
        return SplitMix{}(((uint64_t)(uint32_t)p.first << 32) | (uint32_t)p.second);
    }
};
void hashing() {
    unordered_map<long long, int, SplitMix> freq;
    freq.reserve(1 << 16);                                      // avoid rehashing
    freq[42]++;
    unordered_set<pair<int,int>, PairHash> seen{{1, 2}};
    assert(seen.count({1, 2}) && freq[42] == 1);
}
// ==== sorting
void sorting() {
    vector<array<int, 3>> iv{{3, 5, 0}, {1, 4, 1}, {1, 2, 2}};
    sort(iv.begin(), iv.end(), [](const auto& a, const auto& b) {
        if (a[0] != b[0]) return a[0] < b[0];
        return a[1] > b[1];                                     // ties: larger end first
    });                                                         // comparator must be a strict weak order: never <=
    assert(iv[0][1] == 4);

    vector<int> idx(5); iota(idx.begin(), idx.end(), 0);
    vector<int> val{9, 1, 7, 1, 3};
    stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return val[a] < val[b]; });
    assert(idx[0] == 1 && idx[1] == 3);                         // argsort, ties keep order
}
// ==== numeric
void numeric() {
    const long long MOD = 1'000'000'007;
    long long a = 1'000'000'000, b = 1'000'000'000;
    long long prod = a * b % MOD;                               // int * int would overflow first
    assert(prod == 49);
    int mid = 0 + (INT_MAX - 0) / 2;                            // lo + (hi - lo) / 2 avoids overflow
    assert(mid > 0);
    vector<int> v{1, 2, 3};
    long long total = accumulate(v.begin(), v.end(), 0LL);      // 0LL, not 0: accumulator type
    assert(total == 6 && gcd(12, 18) == 6 && lcm(4, 6) == 12);
    assert(__builtin_popcount(13u) == 3 && __builtin_ctz(8u) == 3);
}
// ==== end

int main() { heaps(); ordered(); hashing(); sorting(); numeric(); puts("toolkit: all tests passed"); }
