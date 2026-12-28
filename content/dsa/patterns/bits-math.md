# Bit manipulation and math

These come up as warm-ups or as the trick inside a bigger problem: a bitmask DP state, a modular answer, a uniform sample. Interviewers expect you to know the handful of identities cold and to say the overflow and modulo rules without being asked.

:::tip Recognise it
"Every element appears twice except one", "all subsets of n ≤ 20 items", "answer modulo 1e9+7", "count primes", "sample uniformly from a stream". Constraints like n ≤ 20 almost always mean a bitmask.
:::

## Identities to know cold

| Expression | Meaning |
|---|---|
| `x & (x - 1)` | Clear the lowest set bit (power of two test: `x && !(x & (x-1))`) |
| `x & -x` | Isolate the lowest set bit (Fenwick trees use this) |
| `a ^ a = 0`, `a ^ 0 = a` | Pairs cancel, order does not matter |
| `mask >> i & 1` | Is bit i set |
| `mask \| (1 << i)`, `mask & ~(1 << i)` | Set, clear bit i |
| `(s - 1) & mask` | Next smaller submask of mask |
| `std::popcount`, `std::countr_zero`, `std::bit_width` | C++20 `<bit>`, prefer these on unsigned types |

:::warn Pitfalls
`1 << 31` on a signed int is undefined behaviour before C++20 and overflows anyway: use `1u << i` or `1LL << i`. Right shift of a negative signed number is arithmetic. `x & -x` on `INT_MIN` overflows: work in `unsigned`.
:::

## XOR tricks (LC 136, 137, 260)

```cpp
// Core identities: x & (x-1) clears lowest set bit; x & -x isolates it; XOR cancels pairs.
int popcount(unsigned x) { int c = 0; while (x) { x &= x - 1; ++c; } return c; }   // same as __builtin_popcount / std::popcount
int singleNumber(const vector<int>& a) { int x = 0; for (int v : a) x ^= v; return x; }   // LC 136
// LC 137: every number appears 3 times except one. Count each bit modulo 3.
int singleNumberIII(const vector<int>& a) {
    int ones = 0, twos = 0;
    for (int v : a) { ones = (ones ^ v) & ~twos; twos = (twos ^ v) & ~ones; }
    return ones;
}
// LC 260: two singles. Split by any bit where they differ.
pair<int,int> twoSingles(const vector<int>& a) {
    unsigned x = 0; for (int v : a) x ^= v;
    unsigned low = x & (~x + 1);
    int p = 0, q = 0;
    for (int v : a) ((unsigned)v & low) ? p ^= v : q ^= v;
    return {min(p, q), max(p, q)};
}
```

The LC 137 version is a two-bit counter per bit position: `ones` and `twos` hold the count mod 3. Say that sentence in the interview, then write it.

## Submask enumeration

```cpp
// Enumerate all submasks of a mask: the (s - 1) & mask trick. Total over all masks is O(3^n).
vector<int> submasks(int mask) {
    vector<int> out;
    for (int s = mask; ; s = (s - 1) & mask) { out.push_back(s); if (s == 0) break; }
    return out;
}
```

Iterating all masks and all their submasks costs O(3^n), not O(4^n): each element is in neither, the submask only, or both. That bound is what makes "DP over subsets" (assigning tasks to workers, partitioning into groups) feasible for n ≤ 15 or so. See [bitmask DP](#dsa-dp-advanced).

## Number theory toolkit

```cpp
ll gcd_(ll a, ll b) { while (b) { a %= b; swap(a, b); } return a; }
ll powmod(ll b, ll e, ll m) {                       // fast exponentiation: O(log e)
    ll r = 1 % m; b %= m;
    while (e) { if (e & 1) r = r * b % m; b = b * b % m; e >>= 1; }
    return r;
}
vector<int> sieve(int n) {                          // primes up to n in O(n log log n)
    vector<char> comp(n + 1, 0); vector<int> ps;
    for (int i = 2; i <= n; ++i) {
        if (comp[i]) continue;
        ps.push_back(i);
        for (ll j = (ll)i * i; j <= n; j += i) comp[j] = 1;
    }
    return ps;
}
// nCr mod prime with precomputed factorials and Fermat inverses
struct Comb {
    static constexpr ll MOD = 1'000'000'007;
    vector<ll> f, inv;
    explicit Comb(int n) : f(n + 1), inv(n + 1) {
        f[0] = 1; for (int i = 1; i <= n; ++i) f[i] = f[i - 1] * i % MOD;
        inv[n] = powmod(f[n], MOD - 2, MOD);
        for (int i = n; i > 0; --i) inv[i - 1] = inv[i] * i % MOD;
    }
    ll C(int n, int r) const { return r < 0 || r > n ? 0 : f[n] * inv[r] % MOD * inv[n - r] % MOD; }
};
```

- Multiply then take mod with `long long`: `a * b % MOD` is safe while both are below 2^31.
- Division under a prime modulus is multiplication by the inverse, `b^(MOD-2)` by Fermat.
- Subtraction: `(a - b + MOD) % MOD`, because `%` of a negative number is negative in C++.
- gcd and lcm: `std::gcd`, `std::lcm` exist; `lcm = a / gcd(a,b) * b` to avoid overflow.

Fermat needs a prime modulus. Extended Euclid gives an inverse for any modulus m with gcd(a, m) = 1:

```cpp
// Extended Euclid: returns g = gcd(a, b) and sets x, y so that a*x + b*y = g. Gives inverses for any modulus coprime to a.
ll egcd(ll a, ll b, ll& x, ll& y) {
    if (!b) { x = 1; y = 0; return a; }
    ll x1, y1, g = egcd(b, a % b, x1, y1);
    x = y1; y = x1 - a / b * y1;
    return g;
}
ll inverse(ll a, ll m) { ll x, y; return egcd(a, m, x, y) == 1 ? (x % m + m) % m : -1; }     // -1: no inverse exists
```

## Matrix power: recurrences with huge n

"n up to 10^18" rules out O(n). Write the recurrence as a matrix that maps one state vector to the next, and raise it to the n-th power by squaring. This covers Fibonacci, tiling problems (LC 790) and counting walks of length n in a graph (the n-th power of the adjacency matrix).

```cpp
// Matrix power: any linear recurrence of order k in O(k^3 log n). Fibonacci is {{1,1},{1,0}}^n.
using Mat = vector<vector<ll>>;
Mat matmul(const Mat& A, const Mat& B, ll mod) {
    int n = A.size(); Mat C(n, vector<ll>(n, 0));
    for (int i = 0; i < n; ++i) for (int k = 0; k < n; ++k) for (int j = 0; j < n; ++j) C[i][j] = (C[i][j] + A[i][k] * B[k][j]) % mod;
    return C;
}
Mat matpow(Mat A, ll e, ll mod) {
    int n = A.size(); Mat R(n, vector<ll>(n, 0)); for (int i = 0; i < n; ++i) R[i][i] = 1;
    for (; e; e >>= 1) { if (e & 1) R = matmul(R, A, mod); A = matmul(A, A, mod); }
    return R;
}
ll fib(ll n, ll mod) { return matpow({{1, 1}, {1, 0}}, n, mod)[0][1]; }
```

## Meet in the middle (LC 1755)

For n around 40, 2^40 subsets are too many, but two halves of 2^20 are not. Enumerate both halves, sort one and look up the best partner for each sum of the other: O(2^(n/2) · n).

```cpp
// LC 1755: subset sum closest to goal, n up to 40. Meet in the middle: 2^(n/2) sums per half, sort one, binary search it.
int minAbsDifference(const vector<int>& a, int goal) {
    auto sums = [](const vector<int>& v) {
        vector<ll> s{0};
        for (int x : v) { size_t m = s.size(); for (size_t i = 0; i < m; ++i) s.push_back(s[i] + x); }
        return s;
    };
    auto mid = a.begin() + a.size() / 2;
    vector<ll> L = sums({a.begin(), mid}), R = sums({mid, a.end()});
    sort(R.begin(), R.end());
    ll best = LLONG_MAX;
    for (ll x : L) {
        auto it = lower_bound(R.begin(), R.end(), goal - x);    // the closest partner is this one or the one before
        if (it != R.end()) best = min(best, abs(x + *it - goal));
        if (it != R.begin()) best = min(best, abs(x + *prev(it) - goal));
    }
    return (int)best;
}
```

## Reservoir sampling

```cpp
// Reservoir sampling (LC 382 idea): uniform sample of k from a stream of unknown length.
vector<int> reservoir(const vector<int>& stream, int k, mt19937& rng) {
    vector<int> res;
    for (int i = 0; i < (int)stream.size(); ++i) {
        if (i < k) res.push_back(stream[i]);
        else { int j = rng() % (i + 1); if (j < k) res[j] = stream[i]; }
    }
    return res;
}
```

Why it is uniform: item i (0-based, i ≥ k) enters with probability k/(i+1), and each later item j evicts a given slot with probability 1/(j+1). The product telescopes to k/n for every item. This is the answer to "sample k log lines from a stream of unknown size" in a system design round too.

## Shuffling and rejection sampling (LC 384, 470)

```cpp
// LC 384: Fisher-Yates shuffle. Position i gets a uniform pick from the i + 1 values not yet placed: all n! orders equally likely.
void shuffleArray(vector<int>& a, mt19937& rng) {
    for (int i = (int)a.size() - 1; i > 0; --i) swap(a[i], a[uniform_int_distribution<int>(0, i)(rng)]);
}
// LC 470: rand10 from rand7 by rejection. Two rolls give a uniform value in 0..48; keep 0..39, otherwise roll again.
template <class F> int rand10(F rand7) {
    while (true) { int v = (rand7() - 1) * 7 + rand7() - 1; if (v < 40) return v % 10 + 1; }
}
```

Swapping each position with a random index from the **whole** array is a well-known bug: it has n^n equally likely outcomes, which n! does not divide for n > 2, so some orders come up more often. For a weighted pick (LC 528), binary search a random number in the prefix sums.

## Geometry basics (LC 587)

The cross product covers most interview geometry without floating point: its sign gives the turn direction, zero means collinear, and its absolute value is twice the area of the triangle.

```cpp
// LC 587: convex hull (Andrew's monotone chain), O(n log n). cross > 0 means the turn o -> a -> b is to the left.
using P = pair<ll,ll>;
ll cross(P o, P a, P b) { return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first); }
vector<P> convexHull(vector<P> p) {                             // counter-clockwise, without collinear border points
    sort(p.begin(), p.end()); p.erase(unique(p.begin(), p.end()), p.end());
    if (p.size() < 3) return p;
    vector<P> h;
    for (int pass = 0; pass < 2; ++pass) {                      // lower hull, then upper hull over the reversed order
        size_t base = h.size();
        for (P q : p) {
            while (h.size() >= base + 2 && cross(h[h.size() - 2], h.back(), q) <= 0) h.pop_back();
            h.push_back(q);
        }
        h.pop_back();                                           // the last point starts the other half
        reverse(p.begin(), p.end());
    }
    return h;
}
```

For "maximum points on a line" (LC 149), count slopes from each point as reduced fractions (divide by the gcd, fix the sign), never as doubles.

## Questions

:::q[mid] How do you find the one number that appears once when all others appear three times, in O(1) space?
Count each of the 32 bits modulo 3, either with an explicit loop over bits or with the `ones`/`twos` state machine. The bits whose count is 1 mod 3 form the answer. A hash map works but is O(n) space.
:::

:::q[mid] Two numbers appear once and all others twice. Find both.
XOR everything to get `a ^ b`, which is nonzero. Pick any set bit (lowest is easiest), split the array into numbers with and without that bit, and XOR each group. Each group contains exactly one of the singles.
:::

:::q[senior] When does a bitmask approach stop being viable, and what do you do instead?
2^n states with an O(n) transition is about 2·10^7 at n = 20, fine; n = 25 is already 8·10^8. Past that, look for meet in the middle (split into two halves of 2^(n/2), combine with sorting or hashing), or a structural insight that removes the exponential (greedy, DP over a smaller dimension).
:::

:::q[senior] The answer must be returned modulo 1e9+7 and involves division. How do you handle it?
Precompute factorials and inverse factorials up to n, with one Fermat inverse of n! and a backward pass. Then nCr is three multiplications. This only works because the modulus is prime; for a composite modulus use extended Euclid and check gcd = 1.
:::

:::q[mid] How would you pick a random line from a file too big for memory, in one pass?
Reservoir sampling with k = 1: keep line i with probability 1/(i+1). The kept line is uniform over all lines seen so far at every point.
:::

## Practice set

LC 136, 137, 260, 191, 338 (counting bits DP), 268 (missing number), 190 (reverse bits), 78 (subsets by mask), 1986 or 698 (bitmask partition), 50 (pow), 204 (count primes), 382, 398, 1922 (count good numbers, fast power), 1755 and 2035 (meet in the middle), 790 (tiling, matrix power), 384 (shuffle), 470 (rejection sampling), 528 (weighted pick), 149 (points on a line), 587 (convex hull).

:::note Tested
Source: `code/dsa/bits.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Meet in the middle, inverses and the hull are checked on 200 random inputs, and the random functions with frequency counts.
:::
