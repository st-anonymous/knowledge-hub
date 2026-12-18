# Tries and string search

A trie stores strings by shared prefixes, so prefix queries cost O(length of the prefix) regardless of how many words exist. It is the right tool for autocomplete, prefix counting, matching many words at once (word search II), and, as a **binary** trie, for maximum XOR problems.

:::tip Recognise it
"Starts with", "prefix", "dictionary of words to match against a grid or stream", "autocomplete top results", "wildcard character", "maximum XOR of pairs".
:::

## Implementation choices

| Option | Pros | Cons |
|---|---|---|
| `array<int,26>` children in a vector pool (below) | Fast, cache friendly, no pointer leaks | 26 ints per node; lowercase only |
| `unordered_map<char,int>` children | Any alphabet, sparse | Slower, more memory per edge |
| Pointers with `new` | Textbook | Leaks unless freed; worse locality |

Store counts on nodes (`passCount` for words through the node, `endCount` for words ending there) to answer prefix counts and support deletion.

```cpp
// Array-of-children trie for lowercase words. Pool allocation (vector of nodes) avoids leaks and is cache friendly.
struct Trie {
    struct Node { array<int,26> next; int endCount = 0, passCount = 0; Node() { next.fill(-1); } };
    vector<Node> nodes{Node()};
    void insert(const string& w) {
        int cur = 0;
        for (char ch : w) {
            int c = ch - 'a';
            if (nodes[cur].next[c] == -1) { nodes[cur].next[c] = nodes.size(); nodes.emplace_back(); }
            cur = nodes[cur].next[c]; ++nodes[cur].passCount;
        }
        ++nodes[cur].endCount;
    }
    int walk(const string& s) const {
        int cur = 0;
        for (char ch : s) { cur = nodes[cur].next[ch - 'a']; if (cur == -1) return -1; }
        return cur;
    }
    bool search(const string& w) const { int n = walk(w); return n != -1 && nodes[n].endCount > 0; }
    int countPrefix(const string& p) const { int n = walk(p); return n == -1 ? 0 : (p.empty() ? 0 : nodes[n].passCount); }
};
```

## Wildcards (LC 211)

Branch only at `.`; follow a single child otherwise.

```cpp
// LC 211: '.' matches any letter: DFS branches only at wildcards.
struct WordDictionary {
    Trie t;
    void addWord(const string& w) { t.insert(w); }
    bool search(const string& w) const { return dfs(0, w, 0); }
    bool dfs(int node, const string& w, size_t i) const {
        if (i == w.size()) return t.nodes[node].endCount > 0;
        if (w[i] != '.') { int nx = t.nodes[node].next[w[i] - 'a']; return nx != -1 && dfs(nx, w, i + 1); }
        for (int nx : t.nodes[node].next) if (nx != -1 && dfs(nx, w, i + 1)) return true;
        return false;
    }
};
```

## Word search II (LC 212)

Searching each word separately repeats work. Insert all words into one trie and walk the grid once; remove found words and prune exhausted branches so later searches skip them.

```cpp
// LC 212: put all words in a trie and DFS the grid once; prune nodes that are exhausted.
vector<string> findWords(vector<string> b, const vector<string>& words) {
    struct N { array<int,26> nx; int word = -1; int alive = 0; N() { nx.fill(-1); } };
    vector<N> T(1);
    for (int wi = 0; wi < (int)words.size(); ++wi) {
        int cur = 0; T[0].alive++;
        for (char ch : words[wi]) {
            int c = ch - 'a';
            if (T[cur].nx[c] == -1) { T[cur].nx[c] = T.size(); T.emplace_back(); }
            cur = T[cur].nx[c]; T[cur].alive++;
        }
        T[cur].word = wi;
    }
    int R = b.size(), C = b[0].size(); vector<string> out;
    auto dfs = [&](auto&& self, int r, int c, int node) -> int {          // returns words found below
        if (r < 0 || c < 0 || r >= R || c >= C || b[r][c] == '#') return 0;
        int nx = T[node].nx[b[r][c] - 'a'];
        if (nx == -1 || T[nx].alive == 0) return 0;
        int found = 0;
        if (T[nx].word != -1) { out.push_back(words[T[nx].word]); T[nx].word = -1; found = 1; }
        char saved = b[r][c]; b[r][c] = '#';
        found += self(self, r + 1, c, nx) + self(self, r - 1, c, nx) + self(self, r, c + 1, nx) + self(self, r, c - 1, nx);
        b[r][c] = saved;
        T[nx].alive -= found;                                   // prune: nothing left to find here
        return found;
    };
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) dfs(dfs, r, c, 0);
    sort(out.begin(), out.end());
    return out;
}
```

## Binary trie for XOR (LC 421)

Insert numbers bit by bit from the top; to maximise XOR with `x`, prefer the child with the opposite bit at each level. O(n × 31).

```cpp
// LC 421: maximum XOR of two numbers. Binary trie on bits, greedily take the opposite bit.
int findMaximumXOR(const vector<int>& a) {
    vector<array<int,2>> T(1, {-1, -1}); int best = 0;
    for (int x : a) {
        int cur = 0, q = 0, alt = 0;
        for (int b = 30; b >= 0; --b) {                         // insert x
            int bit = (x >> b) & 1;
            if (T[cur][bit] == -1) { T[cur][bit] = T.size(); T.push_back({-1, -1}); }
            cur = T[cur][bit];
        }
        for (int b = 30; b >= 0; --b) {                         // query best partner for x
            int want = ((x >> b) & 1) ^ 1;
            if (T[q][want] != -1) { alt |= (1 << b); q = T[q][want]; }
            else q = T[q][want ^ 1];
        }
        best = max(best, alt);
    }
    return best;
}
```

## Related string tools (name them, know when)

| Tool | Use |
|---|---|
| **KMP prefix function** | Find a pattern in a text in O(n + m); also "shortest palindrome" (LC 214), repeated substring |
| **Z-function** | All occurrences of a pattern; string periods |
| **Rolling hash (Rabin-Karp)** | Many substring comparisons, longest duplicate substring (with binary search) |
| **Aho-Corasick** | Many patterns over a stream (trie + failure links); content filters |
| **Suffix array / automaton** | Advanced; mention only if asked |

## Tries in system design

Autocomplete services keep a trie (or a sorted list per prefix) with the **top-k completions cached at each node**, built offline from query logs and served from memory, sharded by prefix. Updates are batched. Covered in the autocomplete HLD.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 208 | Implement Trie | Basics | Medium |
| 211 | Design Add and Search Words | Wildcards | Medium |
| 212 | Word Search II | Trie + grid DFS + pruning | Hard |
| 648 | Replace Words | Shortest root prefix | Medium |
| 677 | Map Sum Pairs | Sums on nodes | Medium |
| 1268 | Search Suggestions System | Top 3 per prefix (or sort + binary search) | Medium |
| 421 | Maximum XOR of Two Numbers | Binary trie | Medium |
| 1707 | Maximum XOR With an Element From Array | Offline queries sorted by limit | Hard |
| 336 | Palindrome Pairs | Reversed words in a trie | Hard |
| 28 | Find the Index of the First Occurrence | KMP | Easy |
| 214 | Shortest Palindrome | Prefix function | Hard |
| 1044 | Longest Duplicate Substring | Binary search + rolling hash | Hard |

:::note Tested
Source: `code/dsa/trie.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`.
:::
