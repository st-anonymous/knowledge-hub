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
    puts("bits and math: all tests passed");
}
