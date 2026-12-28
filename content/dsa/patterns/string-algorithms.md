# String algorithms

Most string questions are really [sliding window](#dsa-window), [hashing](#dsa-hashing) or [DP](#dsa-dp-core). This page covers the rest: finding a pattern in linear time, comparing substrings in O(1), and palindromes. You rarely have to write Manacher under pressure, but you should know what each tool does and be able to code KMP and rolling hash.

:::tip Recognise it
"Find all occurrences" or "is it a repeated block" → prefix function or Z-function. "Compare many substrings", "longest repeated substring" → rolling hash plus [binary search](#dsa-bsearch). "Palindromic substring" → expand around the centre. "Many patterns, one text" → Aho-Corasick.
:::

## Which tool?

| Tool | Answers | Cost |
|---|---|---|
| Prefix function (KMP) | Pattern search, borders, shortest period | O(n + m) |
| Z-function | Match length of every suffix against the start of the string | O(n) |
| Rolling hash (Rabin-Karp) | Equality of any two substrings, with tiny error probability | O(n) build, O(1) compare |
| Expand around centre | Longest or number of palindromic substrings | O(n²), O(1) space |
| Manacher | Longest palindrome at every centre | O(n) |
| [Trie](#dsa-tries-page) | Prefix queries over many words | O(length) |
| Aho-Corasick | All matches of many patterns in one pass | O(text + patterns + matches) |
| Suffix array + LCP | Repeated, distinct or common substrings | O(n log n) build |

## KMP: the prefix function (LC 28)

`pi[i]` is the length of the longest **border** of `p[0..i]`: a proper prefix that is also a suffix. On a mismatch after k matched characters, the last `pi[k-1]` characters already match the start of the pattern, so the search continues from there and the text pointer never moves back.

```cpp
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
```

It is O(n + m) because `k` grows by at most one per character and every fallback shrinks it.

### Borders solve more than search (LC 459, 214)

```cpp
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
```

The separator `#` must not occur in the input, or a border could cross it. The period fact is worth remembering: the shortest period of s is `n - pi[n-1]`.

## Z-function

```cpp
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
```

To search with it, compute Z on `pattern + '#' + text` and report positions where the value equals the pattern length. Z and prefix function solve the same problems; use the one you can write without thinking.

## Rolling hash (LC 1044)

Treat the string as a number in some base, modulo a large prime. The hash of `s[l, r)` comes from two prefix hashes, exactly like a prefix sum.

```cpp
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
```

- **Collisions:** two different substrings can share a hash. With modulus 2^61 − 1 and a random base, the chance for one pair is about n / 2^61. With a modulus near 10^9 and 10^5 substrings, a collision is likely (the birthday paradox), so use two moduli or verify matches.
- **Never** use a fixed base with modulus 2^64: Thue-Morse strings break it.

## Palindromes (LC 5, 647)

Expanding around each centre is the expected interview answer: O(n²) worst case, no extra memory, hard to get wrong.

```cpp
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
```

Manacher makes it linear by reusing the mirror image inside the rightmost palindrome found so far:

```cpp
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
```

For a palindromic **subsequence**, use [interval DP](#dsa-dp-advanced); for **partitioning**, precompute a palindrome table ([backtracking](#dsa-backtracking-page)).

## Aho-Corasick: many patterns at once

Build a trie of all patterns, then add failure links with a BFS. A failure link points to the longest proper suffix of the current text that is still a prefix of some pattern, which is the KMP idea on a trie.

```cpp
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
```

Used in content filters, intrusion detection and `fgrep`. For one query per character over a stream (LC 1032), a trie of reversed words is a simpler alternative.

## Suffix array in two sentences

Sort all suffixes; the LCP array stores the common prefix length of neighbours. The maximum LCP is the longest repeated substring, and `n(n+1)/2 - sum(LCP)` is the number of distinct substrings.

## Pitfalls

- **Empty pattern:** decide what to return; KMP with an empty pattern reads out of bounds.
- **Concatenation without a separator** gives borders longer than the pattern.
- **`substr` in a loop** copies: an O(n²) scan silently becomes O(n³).
- **`char` may be signed:** cast to `unsigned char` before using it as an index or in a hash.
- **Unicode:** these algorithms work on bytes or code units. Ask which alphabet the input uses.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 28 | Find the Index of the First Occurrence | KMP | Easy |
| 459 | Repeated Substring Pattern | Period from borders | Easy |
| 1392 | Longest Happy Prefix | Prefix function directly | Hard |
| 214 | Shortest Palindrome | Border of s + # + reverse | Hard |
| 686 | Repeated String Match | How many copies are enough | Medium |
| 2223 | Sum of Scores of Built Strings | Sum of the Z-function | Hard |
| 187 | Repeated DNA Sequences | Fixed-length hash or 2-bit encoding | Medium |
| 718 | Maximum Length of Repeated Subarray | DP, or hash + binary search | Medium |
| 1044 | Longest Duplicate Substring | Hash + binary search | Hard |
| 5 / 647 | Longest Palindromic Substring / Palindromic Substrings | Expand or Manacher | Medium |
| 1960 | Maximum Product of the Length of Two Palindromic Substrings | Manacher + prefix maxima | Hard |
| 1032 | Stream of Characters | Reversed trie or Aho-Corasick | Hard |

## Quick check

:::q[mid] Why is KMP better than the naive search, and when does it not matter?
Naive search restarts the pattern after every mismatch, which is O(n·m) on inputs like "aaaa…b". KMP never re-reads the text, so it is O(n + m) and works on a stream. On ordinary text, naive search usually fails on the first character or two, so library functions with simple heuristics are just as fast.
:::

:::q[senior] How do you find the longest common substring of two strings of length 10^5?
The O(n·m) DP is too slow. Binary search the length L: if a common substring of length L exists, so does one of length L − 1. For each L, put all rolling hashes of the first string in a set and look up those of the second. O((n + m) log n). A suffix array of `a + '#' + b`, or a suffix automaton, does it without the hash risk.
:::

:::q[senior] You must scan every incoming message for 50,000 banned phrases. How?
Aho-Corasick: build the automaton once from all phrases, then scan each message in one pass whose cost does not depend on the number of phrases. Rebuild it in the background when the list changes and swap the pointer atomically. Follow-ups: normalise case and Unicode first, check word boundaries to avoid false positives, and compress the transition table if memory matters.
:::

:::note Tested
Source: `code/dsa/strings.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. Every algorithm is checked against brute force on 500 random strings.
:::
