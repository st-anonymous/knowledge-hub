#include <bits/stdc++.h>
using namespace std;
using ll = long long;

// ==== bit-tricks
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
// ==== subsets-mask
// Enumerate all submasks of a mask: the (s - 1) & mask trick. Total over all masks is O(3^n).
vector<int> submasks(int mask) {
    vector<int> out;
    for (int s = mask; ; s = (s - 1) & mask) { out.push_back(s); if (s == 0) break; }
    return out;
}
// ==== math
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
// ==== reservoir
// Reservoir sampling (LC 382 idea): uniform sample of k from a stream of unknown length.
vector<int> reservoir(const vector<int>& stream, int k, mt19937& rng) {
    vector<int> res;
    for (int i = 0; i < (int)stream.size(); ++i) {
        if (i < k) res.push_back(stream[i]);
        else { int j = rng() % (i + 1); if (j < k) res[j] = stream[i]; }
    }
    return res;
}
// ==== mitm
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
// ==== matpow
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
// ==== egcd
// Extended Euclid: returns g = gcd(a, b) and sets x, y so that a*x + b*y = g. Gives inverses for any modulus coprime to a.
ll egcd(ll a, ll b, ll& x, ll& y) {
    if (!b) { x = 1; y = 0; return a; }
    ll x1, y1, g = egcd(b, a % b, x1, y1);
    x = y1; y = x1 - a / b * y1;
    return g;
}
ll inverse(ll a, ll m) { ll x, y; return egcd(a, m, x, y) == 1 ? (x % m + m) % m : -1; }     // -1: no inverse exists
// ==== random
// LC 384: Fisher-Yates shuffle. Position i gets a uniform pick from the i + 1 values not yet placed: all n! orders equally likely.
void shuffleArray(vector<int>& a, mt19937& rng) {
    for (int i = (int)a.size() - 1; i > 0; --i) swap(a[i], a[uniform_int_distribution<int>(0, i)(rng)]);
}
// LC 470: rand10 from rand7 by rejection. Two rolls give a uniform value in 0..48; keep 0..39, otherwise roll again.
template <class F> int rand10(F rand7) {
    while (true) { int v = (rand7() - 1) * 7 + rand7() - 1; if (v < 40) return v % 10 + 1; }
}
// ==== geometry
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
// ==== end

int main() {
    assert(popcount(0b1011'0000) == 3 && popcount(0) == 0 && popcount(~0u) == 32);
    assert(singleNumber({4,1,2,1,2}) == 4);
    assert(singleNumberIII({2,2,3,2}) == 3 && singleNumberIII({0,1,0,1,0,1,-99}) == -99);
    assert((twoSingles({1,2,1,3,2,5}) == pair{3,5}));
    auto sm = submasks(0b101); sort(sm.begin(), sm.end()); assert((sm == vector<int>{0,1,4,5}));
    assert(gcd_(84, 36) == 12 && powmod(2, 10, 1000) == 24 && powmod(3, 0, 7) == 1);
    auto ps = sieve(30); assert((ps == vector<int>{2,3,5,7,11,13,17,19,23,29}));
    Comb cb(1000); assert(cb.C(5, 2) == 10 && cb.C(1000, 0) == 1 && cb.C(4, 5) == 0);
    assert(cb.C(1000, 500) == 159835829);
    // reservoir: each element chosen with probability k/n (statistical check)
    mt19937 rng(11); vector<int> stream(20); iota(stream.begin(), stream.end(), 0); vector<int> hits(20, 0);
    for (int t = 0; t < 20000; ++t) for (int v : reservoir(stream, 5, rng)) ++hits[v];
    for (int h : hits) assert(abs(h - 5000) < 400);                    // expected 20000 * 5/20
    assert(minAbsDifference({5,-7,3,5}, 6) == 0 && minAbsDifference({7,-9,15,-2}, -5) == 1 && minAbsDifference({1,2,3}, -7) == 7);
    for (int it = 0; it < 200; ++it) {
        int n = 1 + rng() % 10, goal = (int)(rng() % 201) - 100; vector<int> a(n); for (int& x : a) x = (int)(rng() % 101) - 50;
        int best = INT_MAX; for (int m = 0; m < 1 << n; ++m) { int s = 0; for (int i = 0; i < n; ++i) if (m >> i & 1) s += a[i]; best = min(best, abs(s - goal)); }
        assert(minAbsDifference(a, goal) == best);
        ll p = 1 + rng() % 50, q = 2 + rng() % 50, inv = inverse(p, q); assert(gcd(p, q) == 1 ? p * inv % q == 1 % q : inv == -1);
        // hull: every point is left of or on every hull edge, and every hull point is an input point
        vector<P> pts(3 + rng() % 8); for (auto& [x, y] : pts) { x = rng() % 6; y = rng() % 6; }
        auto h = convexHull(pts); if (h.size() >= 3) for (size_t i = 0; i < h.size(); ++i) { assert(count(pts.begin(), pts.end(), h[i])); assert(cross(h[i], h[(i + 1) % h.size()], h[(i + 2) % h.size()]) > 0); for (P z : pts) assert(cross(h[i], h[(i + 1) % h.size()], z) >= 0); }
    }
    assert((convexHull({{0,0},{1,1},{2,2}}) == vector<P>{{0,0},{2,2}}) && convexHull({{0,0},{2,0},{2,2},{0,2},{1,1},{1,0}}).size() == 4);
    ll fa = 0, fb = 1; for (int i = 0; i < 100; ++i) { assert(fib(i, 1'000'000'007) == fa); ll c = (fa + fb) % 1'000'000'007; fa = fb; fb = c; }
    map<vector<int>, int> perms; for (int t = 0; t < 24000; ++t) { vector<int> a{1,2,3,4}; shuffleArray(a, rng); ++perms[a]; }
    assert(perms.size() == 24); for (auto& [k, c] : perms) assert(abs(c - 1000) < 200);
    vector<int> r10(11, 0); for (int t = 0; t < 20000; ++t) ++r10[rand10([&] { return uniform_int_distribution<int>(1, 7)(rng); })];
    for (int v = 1; v <= 10; ++v) assert(abs(r10[v] - 2000) < 300);
    puts("bits and math: all tests passed");
}
