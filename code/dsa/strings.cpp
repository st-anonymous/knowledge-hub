#include <bits/stdc++.h>
using namespace std;
using ll = long long;

// ==== kmp
// Prefix function: pi[i] = length of the longest proper prefix of p[0..i] that is also its suffix.
vector<int> prefixFunction(const string& p) {
    vector<int> pi(p.size(), 0);
    for (int i = 1, k = 0; i < (int)p.size(); ++i) {
        while (k > 0 && p[i] != p[k]) k = pi[k - 1];            // fall back to the next shorter border
        if (p[i] == p[k]) ++k;
        pi[i] = k;
    }
    return pi;
}
// LC 28 generalised: every start index of p in s, O(n + m). The text pointer never moves back.
vector<int> kmpSearch(const string& s, const string& p) {
    vector<int> pi = prefixFunction(p), out;
    for (int i = 0, k = 0; i < (int)s.size(); ++i) {
        while (k > 0 && s[i] != p[k]) k = pi[k - 1];
        if (s[i] == p[k]) ++k;
        if (k == (int)p.size()) { out.push_back(i - k + 1); k = pi[k - 1]; }   // keep going: overlaps allowed
    }
    return out;
}
// ==== kmp-uses
// LC 459: s is a repeated block if its shortest period n - pi[n-1] divides n.
bool repeatedSubstringPattern(const string& s) {
    int n = s.size(), border = prefixFunction(s).back();
    return border > 0 && n % (n - border) == 0;
}
// LC 214: longest palindromic prefix = longest border of s + '#' + reverse(s). Prepend the rest, reversed.
string shortestPalindrome(const string& s) {
    string r(s.rbegin(), s.rend());
    int keep = prefixFunction(s + '#' + r).back();
    return r.substr(0, s.size() - keep) + s;
}
// ==== z
// Z-function: z[i] = length of the longest common prefix of s and s[i..]. [l, r) is the rightmost match found so far.
vector<int> zFunction(const string& s) {
    int n = s.size(); vector<int> z(n, 0);
    if (n) z[0] = n;
    for (int i = 1, l = 0, r = 0; i < n; ++i) {
        if (i < r) z[i] = min(r - i, z[i - l]);                 // reuse the mirrored value inside [l, r)
        while (i + z[i] < n && s[z[i]] == s[i + z[i]]) ++z[i];
        if (i + z[i] > r) { l = i; r = i + z[i]; }
    }
    return z;
}
// ==== rolling
// Polynomial hash modulo the prime 2^61 - 1 with a random base: any substring hash in O(1).
struct RollingHash {
    static constexpr uint64_t MOD = (1ULL << 61) - 1;
    vector<uint64_t> h, pw;
    static uint64_t mul(uint64_t a, uint64_t b) { return (unsigned __int128)a * b % MOD; }
    static uint64_t base() {
        static const uint64_t b = 256 + mt19937_64(chrono::steady_clock::now().time_since_epoch().count())() % (MOD - 256);
        return b;                                               // random base: inputs cannot be crafted to collide
    }
    explicit RollingHash(const string& s) : h(s.size() + 1, 0), pw(s.size() + 1, 1) {
        for (size_t i = 0; i < s.size(); ++i) {
            h[i + 1] = (mul(h[i], base()) + (unsigned char)s[i] + 1) % MOD;
            pw[i + 1] = mul(pw[i], base());
        }
    }
    uint64_t get(int l, int r) const { return (h[r] + MOD - mul(h[l], pw[r - l])) % MOD; }   // hash of s[l, r)
};
// LC 1044: longest duplicate substring. Length is monotonic, so binary search it and look for a repeated hash.
string longestDupSubstring(const string& s) {
    RollingHash H(s); int n = s.size(), lo = 1, hi = n - 1, bestLen = 0, bestPos = 0;
    while (lo <= hi) {
        int len = (lo + hi) / 2, pos = -1;
        unordered_set<uint64_t> seen;
        for (int i = 0; i + len <= n && pos < 0; ++i) if (!seen.insert(H.get(i, i + len)).second) pos = i;
        if (pos >= 0) { bestLen = len; bestPos = pos; lo = len + 1; } else hi = len - 1;
    }
    return s.substr(bestPos, bestLen);
}
// ==== expand
// LC 5: longest palindromic substring by expanding around each of the 2n - 1 centres. O(n^2) time, O(1) space.
string longestPalindrome(const string& s) {
    int n = s.size(), start = 0, len = 0;
    for (int c = 0; c < 2 * n - 1; ++c) {
        int l = c / 2, r = l + c % 2;                           // even c: odd length; odd c: even length
        while (l >= 0 && r < n && s[l] == s[r]) { --l; ++r; }
        if (r - l - 1 > len) { len = r - l - 1; start = l + 1; }
    }
    return s.substr(start, len);
}
// ==== manacher
// Manacher: longest palindrome around every centre in O(n). Separators make all palindromes odd length.
// p[i] = radius in t = "|a|b|...|", which equals the palindrome's length in s.
vector<int> manacher(const string& s) {
    string t = "|"; for (char c : s) { t += c; t += '|'; }
    int n = t.size(); vector<int> p(n, 0);
    for (int i = 0, c = 0, r = 0; i < n; ++i) {                 // [.., r] is the rightmost palindrome, centred at c
        if (i < r) p[i] = min(r - i, p[2 * c - i]);             // mirror position inside it
        while (i - p[i] - 1 >= 0 && i + p[i] + 1 < n && t[i - p[i] - 1] == t[i + p[i] + 1]) ++p[i];
        if (i + p[i] > r) { c = i; r = i + p[i]; }
    }
    return p;
}
// LC 647: number of palindromic substrings = sum over centres of ceil(length / 2).
ll countSubstrings(const string& s) {
    ll total = 0; for (int len : manacher(s)) total += (len + 1) / 2;
    return total;
}
// ==== aho
// Aho-Corasick: count all occurrences of many lowercase patterns in one pass over the text. Trie + failure links (KMP on a trie).
struct AhoCorasick {
    vector<array<int,26>> next; vector<int> fail; vector<ll> hits;
    AhoCorasick() { newNode(); }
    int newNode() { next.emplace_back(); next.back().fill(0); fail.push_back(0); hits.push_back(0); return (int)next.size() - 1; }
    void insert(const string& w) {
        int cur = 0;
        for (char ch : w) {
            int c = ch - 'a';
            if (!next[cur][c]) { int nn = newNode(); next[cur][c] = nn; }
            cur = next[cur][c];
        }
        ++hits[cur];
    }
    void build() {                                              // BFS: a node's failure link is always shallower
        queue<int> q; for (int v : next[0]) if (v) q.push(v);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            hits[u] += hits[fail[u]];                           // patterns that end here as a proper suffix
            for (int c = 0; c < 26; ++c) {
                int v = next[u][c];
                if (v) { fail[v] = next[fail[u]][c]; q.push(v); }
                else next[u][c] = next[fail[u]][c];             // missing edge: precompute where failure leads
            }
        }
    }
    ll countMatches(const string& text) const {
        ll total = 0; int cur = 0;
        for (char ch : text) { cur = next[cur][ch - 'a']; total += hits[cur]; }
        return total;
    }
};
// ==== end

int main() {
    assert((kmpSearch("aaaa", "aa") == vector<int>{0,1,2}) && kmpSearch("abc", "d").empty());
    assert(repeatedSubstringPattern("abab") && !repeatedSubstringPattern("aba") && repeatedSubstringPattern("abcabcabcabc"));
    assert(shortestPalindrome("aacecaaa") == "aaacecaaa" && shortestPalindrome("abcd") == "dcbabcd" && shortestPalindrome("") == "");
    assert(longestDupSubstring("banana") == "ana" && longestDupSubstring("abcd") == "");
    mt19937 rng(9);
    auto rnd = [&](int n) { string s; while (n--) s += char('a' + rng() % 2); return s; };
    for (int it = 0; it < 500; ++it) {
        string s = rnd(1 + rng() % 20), p = rnd(1 + rng() % 4); int n = s.size();
        vector<int> occ; for (int i = 0; i + p.size() <= s.size(); ++i) if (s.compare(i, p.size(), p) == 0) occ.push_back(i);
        assert(kmpSearch(s, p) == occ);
        auto z = zFunction(s); for (int i = 0; i < n; ++i) { int k = 0; while (i + k < n && s[k] == s[i + k]) ++k; assert(z[i] == k); }
        vector<int> viaZ; string j = p + "#" + s; auto zz = zFunction(j);
        for (int i = p.size() + 1; i < (int)j.size(); ++i) if (zz[i] == (int)p.size()) viaZ.push_back(i - p.size() - 1);
        assert(viaZ == occ);
        RollingHash H(s); int best = 0; ll cnt = 0; size_t dup = 0;
        for (int a = 0; a < n; ++a) for (int b = a + 1; b <= n; ++b) {
            string x = s.substr(a, b - a); if (x == string(x.rbegin(), x.rend())) { best = max(best, b - a); ++cnt; }
            if (s.find(x, a + 1) != string::npos) dup = max(dup, x.size());
            for (int c = 0; c + b - a <= n; ++c) assert((H.get(a, b) == H.get(c, c + b - a)) == (x == s.substr(c, b - a)));
        }
        assert((int)longestPalindrome(s).size() == best && countSubstrings(s) == cnt && longestDupSubstring(s).size() == dup);
        auto m = manacher(s); assert(*max_element(m.begin(), m.end()) == best);
        AhoCorasick ac; ll want = 0; for (int k = 0; k < 4; ++k) { string w = rnd(1 + rng() % 4); ac.insert(w); want += kmpSearch(s, w).size(); }
        ac.build(); assert(ac.countMatches(s) == want);
    }
    puts("strings: all tests passed");
}
