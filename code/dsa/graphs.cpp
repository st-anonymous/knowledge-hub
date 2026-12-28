#include <bits/stdc++.h>
using namespace std;

// ==== grid-bfs
// LC 994 shape: multi-source BFS on a grid. All sources start at distance 0; BFS layers = minutes.
int orangesRotting(vector<vector<int>> g) {
    int R = g.size(), C = g[0].size(), fresh = 0; queue<pair<int,int>> q;
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) {
        if (g[r][c] == 2) q.push({r, c});
        else if (g[r][c] == 1) ++fresh;
    }
    int minutes = 0; const int dr[] = {1,-1,0,0}, dc[] = {0,0,1,-1};
    while (!q.empty() && fresh > 0) {
        for (int sz = q.size(); sz--; ) {
            auto [r, c] = q.front(); q.pop();
            for (int d = 0; d < 4; ++d) {
                int nr = r + dr[d], nc = c + dc[d];
                if (nr < 0 || nc < 0 || nr >= R || nc >= C || g[nr][nc] != 1) continue;
                g[nr][nc] = 2; --fresh; q.push({nr, nc});        // mark when pushed, not when popped
            }
        }
        ++minutes;
    }
    return fresh == 0 ? minutes : -1;
}
// ==== components
// LC 200: count islands with iterative DFS (no recursion depth risk on 10^6 cells).
int numIslands(vector<string> g) {
    int R = g.size(), C = g[0].size(), count = 0;
    vector<pair<int,int>> st;
    for (int r = 0; r < R; ++r) for (int c = 0; c < C; ++c) {
        if (g[r][c] != '1') continue;
        ++count; g[r][c] = '0'; st.push_back({r, c});
        while (!st.empty()) {
            auto [x, y] = st.back(); st.pop_back();
            for (auto [dx, dy] : {pair{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && ny >= 0 && nx < R && ny < C && g[nx][ny] == '1') { g[nx][ny] = '0'; st.push_back({nx, ny}); }
            }
        }
    }
    return count;
}
// ==== topo-kahn
// LC 210: course order with Kahn's algorithm. Returns empty if there is a cycle.
vector<int> findOrder(int n, const vector<pair<int,int>>& prereq) {   // (course, needs)
    vector<vector<int>> adj(n); vector<int> indeg(n, 0);
    for (auto [a, b] : prereq) { adj[b].push_back(a); ++indeg[a]; }
    queue<int> q; for (int i = 0; i < n; ++i) if (indeg[i] == 0) q.push(i);
    vector<int> order;
    while (!q.empty()) {
        int u = q.front(); q.pop(); order.push_back(u);
        for (int v : adj[u]) if (--indeg[v] == 0) q.push(v);
    }
    return (int)order.size() == n ? order : vector<int>{};
}
// ==== cycle-dfs
// Directed cycle detection with three colours: 0 = unvisited, 1 = on the current path, 2 = done.
bool hasCycle(int n, const vector<vector<int>>& adj) {
    vector<int> color(n, 0);
    auto dfs = [&](auto&& self, int u) -> bool {
        color[u] = 1;
        for (int v : adj[u]) {
            if (color[v] == 1) return true;                        // back edge
            if (color[v] == 0 && self(self, v)) return true;
        }
        color[u] = 2;
        return false;
    };
    for (int i = 0; i < n; ++i) if (color[i] == 0 && dfs(dfs, i)) return true;
    return false;
}
// ==== bipartite
// LC 785: two-colouring with BFS; handles disconnected graphs.
bool isBipartite(const vector<vector<int>>& g) {
    vector<int> side(g.size(), -1);
    for (int s = 0; s < (int)g.size(); ++s) {
        if (side[s] != -1) continue;
        side[s] = 0; queue<int> q; q.push(s);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            for (int v : g[u]) {
                if (side[v] == -1) { side[v] = side[u] ^ 1; q.push(v); }
                else if (side[v] == side[u]) return false;
            }
        }
    }
    return true;
}
// ==== word-ladder
// LC 127: shortest transformation. BFS over implicit graph; generate neighbours by changing one letter.
int ladderLength(const string& begin, const string& end, const vector<string>& words) {
    unordered_set<string> dict(words.begin(), words.end());
    if (!dict.count(end)) return 0;
    queue<string> q; q.push(begin); dict.erase(begin);
    for (int steps = 1; !q.empty(); ++steps) {
        for (int sz = q.size(); sz--; ) {
            string w = q.front(); q.pop();
            if (w == end) return steps;
            for (char& ch : w) {
                char orig = ch;
                for (char c = 'a'; c <= 'z'; ++c) {
                    ch = c;
                    if (dict.erase(w)) q.push(w);                   // erase = mark visited
                }
                ch = orig;
            }
        }
    }
    return 0;
}
// ==== clone
// LC 133: clone a graph with a hash map from original to copy (handles cycles).
struct GNode { int val; vector<GNode*> nb; GNode(int v) : val(v) {} };
GNode* cloneGraph(GNode* start) {
    if (!start) return nullptr;
    unordered_map<GNode*, GNode*> copy; copy[start] = new GNode(start->val);
    queue<GNode*> q; q.push(start);
    while (!q.empty()) {
        GNode* u = q.front(); q.pop();
        for (GNode* v : u->nb) {
            if (!copy.count(v)) { copy[v] = new GNode(v->val); q.push(v); }
            copy[u]->nb.push_back(copy[v]);
        }
    }
    return copy[start];
}
// ==== bidirectional
// LC 127 with bidirectional BFS: always expand the smaller frontier; stop when the two meet.
int ladderLengthBidirectional(const string& begin, const string& end, const vector<string>& words) {
    unordered_set<string> dict(words.begin(), words.end());
    if (!dict.count(end)) return 0;
    unordered_set<string> a{begin}, b{end}; dict.erase(begin); dict.erase(end);
    for (int steps = 1; !a.empty() && !b.empty(); ++steps) {
        if (a.size() > b.size()) swap(a, b);
        unordered_set<string> next;
        for (string w : a)
            for (char& ch : w) {
                char orig = ch;
                for (char c = 'a'; c <= 'z'; ++c) {
                    ch = c;
                    if (c != orig && b.count(w)) return steps + 1;
                    if (dict.erase(w)) next.insert(w);
                }
                ch = orig;
            }
        a = move(next);
    }
    return 0;
}
// ==== end

int main() {
    assert(orangesRotting({{2,1,1},{1,1,0},{0,1,1}}) == 4);
    assert(orangesRotting({{2,1,1},{0,1,1},{1,0,1}}) == -1);
    assert(orangesRotting({{0,2}}) == 0);
    assert(numIslands({"11000","11000","00100","00011"}) == 3);
    auto ord = findOrder(4, {{1,0},{2,0},{3,1},{3,2}});
    assert(ord.size() == 4 && ord[0] == 0 && ord[3] == 3);
    assert(findOrder(2, {{0,1},{1,0}}).empty());
    assert(hasCycle(3, {{1},{2},{0}}) && !hasCycle(3, {{1,2},{2},{}}));
    assert(isBipartite({{1,3},{0,2},{1,3},{0,2}}) && !isBipartite({{1,2,3},{0,2},{0,1,3},{0,2}}));
    assert(ladderLength("hit", "cog", {"hot","dot","dog","lot","log","cog"}) == 5);
    assert(ladderLength("hit", "cog", {"hot","dot","dog","lot","log"}) == 0);
    vector<GNode*> ns; for (int i = 1; i <= 4; ++i) ns.push_back(new GNode(i));
    auto link = [&](int a, int b) { ns[a]->nb.push_back(ns[b]); ns[b]->nb.push_back(ns[a]); };
    link(0,1); link(1,2); link(2,3); link(3,0);
    GNode* c = cloneGraph(ns[0]);
    assert(c != ns[0] && c->val == 1 && c->nb.size() == 2 && c->nb[0]->val == 2 && c->nb[0]->nb[0] == c);
    unordered_set<GNode*> seen; vector<GNode*> st{c};
    while (!st.empty()) { auto u = st.back(); st.pop_back(); if (!seen.insert(u).second) continue; for (auto v : u->nb) st.push_back(v); }
    assert(seen.size() == 4);
    for (auto u : seen) delete u;
    for (auto u : ns) delete u;
    {
        mt19937 g(2);
        auto word = [&] { string s; for (int i = 0; i < 3; ++i) s += char('a' + g() % 3); return s; };
        for (int it = 0; it < 500; ++it) {
            vector<string> w; for (int i = 0; i < 9; ++i) w.push_back(word());
            string a = word(), b = word(); if (a == b) continue;
            assert(ladderLength(a, b, w) == ladderLengthBidirectional(a, b, w));
        }
    }
    puts("graphs: all tests passed");
}
