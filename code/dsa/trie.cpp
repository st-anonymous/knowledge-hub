#include <bits/stdc++.h>
using namespace std;

// ==== trie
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
// ==== wildcard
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
// ==== word-search-ii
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
// ==== xor-trie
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
// ==== end

int main() {
    Trie t; for (string w : {"apple", "app", "apply", "bat"}) t.insert(w);
    assert(t.search("app") && !t.search("ap") && t.countPrefix("app") == 3 && t.countPrefix("b") == 1 && t.countPrefix("c") == 0);
    WordDictionary d; d.addWord("bad"); d.addWord("dad"); d.addWord("mad");
    assert(!d.search("pad") && d.search("bad") && d.search(".ad") && d.search("b..") && !d.search("b."));
    auto f = findWords({"oaan","etae","ihkr","iflv"}, {"oath","pea","eat","rain"});
    assert((f == vector<string>{"eat","oath"}));
    assert((findWords({"ab"}, {"ab","ba","abc"}) == vector<string>{"ab","ba"}));
    assert(findMaximumXOR({3,10,5,25,2,8}) == 28);
    assert(findMaximumXOR({14,70,53,83,49,91,36,80,92,51,66,70}) == 127);
    puts("tries: all tests passed");
}
