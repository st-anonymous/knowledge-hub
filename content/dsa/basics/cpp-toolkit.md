# C++ interview toolkit

Not an STL tutorial: these are the idioms and traps that cost experienced candidates time in a timed round. Everything here compiles with `-std=c++20` and is exercised by tests.

## Heaps and custom comparators

The comparator of `priority_queue` answers "should `a` sit **below** `b`?", which is why `greater<>` gives a min-heap. Lambdas need `decltype(cmp)` and the lambda passed to the constructor.

```cpp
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
```

## Ordered containers and binary search

Use the **member** `lower_bound` on `set` and `map`; `std::lower_bound(s.begin(), s.end(), x)` on a set is O(n) because set iterators aren't random access.

```cpp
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
```

| Need | Use |
|---|---|
| First element ≥ x | `lower_bound` |
| First element > x | `upper_bound` |
| Last element ≤ x (floor) | `prev(upper_bound(x))`, check for `begin()` first |
| Count of x in sorted vector | `upper_bound - lower_bound` |
| Sliding window median or order statistics | `multiset` with a middle iterator, or two heaps |
| k-th smallest with inserts and deletes | `__gnu_pbds::tree` (order statistics tree), if the judge allows GNU extensions |

## Hashing safely

`unordered_map` with the default hash can be forced into O(n) per operation by adversarial input, and `pair` keys have no default hash. A splitmix64-based hash fixes both.

```cpp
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
```

## Sorting

Comparators must be a **strict weak ordering**: `return a < b`, never `a <= b`. A non-strict comparator is undefined behaviour and can crash `std::sort`.

```cpp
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
```

## Numbers

```cpp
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
```

## Checklist before you say "done"

- [ ] Inputs at the limits: empty, one element, all equal, max size, negative values.
- [ ] Integer overflow: sums, products, `mid` computation, `accumulate` initial value.
- [ ] Signed vs unsigned: `v.size() - 1` underflows when the vector is empty. Cast with `(int)v.size()`.
- [ ] Recursion depth: 10^5-deep recursion can overflow the stack; convert DFS to iterative when the depth is unbounded.
- [ ] Pass large containers by `const&`.
- [ ] `endl` flushes; use `'\n'` for big outputs.
