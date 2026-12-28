#include <bits/stdc++.h>
using namespace std;

struct Node { int val; Node *left = nullptr, *right = nullptr; Node(int v) : val(v) {} };
// build from level order with INT_MIN as null (test helper)
Node* build(const vector<int>& v) {
    if (v.empty() || v[0] == INT_MIN) return nullptr;
    vector<Node*> nodes; for (int x : v) nodes.push_back(x == INT_MIN ? nullptr : new Node(x));
    for (size_t i = 0, c = 1; i < nodes.size() && c < nodes.size(); ++i) {
        if (!nodes[i]) continue;
        if (c < nodes.size()) nodes[i]->left = nodes[c++];
        if (c < nodes.size()) nodes[i]->right = nodes[c++];
    }
    return nodes[0];
}
void freeTree(Node* r) { if (!r) return; freeTree(r->left); freeTree(r->right); delete r; }
const int N = INT_MIN;

// ==== return-pair
// LC 124: max path sum. The recursion returns the best "downward" path; the answer is updated with the "bend" path.
int maxPathSum(Node* root) {
    int best = INT_MIN;
    auto down = [&](auto&& self, Node* n) -> int {
        if (!n) return 0;
        int l = max(0, self(self, n->left)), r = max(0, self(self, n->right));   // drop negative branches
        best = max(best, n->val + l + r);                       // path bending at n
        return n->val + max(l, r);                              // only one side can extend upward
    };
    down(down, root);
    return best;
}
// ==== validate-bst
// LC 98: pass bounds down. Using long long (or nullable bounds) avoids the INT_MIN/INT_MAX edge case.
bool isValidBST(Node* n, long long lo = LLONG_MIN, long long hi = LLONG_MAX) {
    if (!n) return true;
    if (n->val <= lo || n->val >= hi) return false;
    return isValidBST(n->left, lo, n->val) && isValidBST(n->right, n->val, hi);
}
// ==== lca
// LC 236: lowest common ancestor in a binary tree (not BST). Post-order: the first node where p and q split.
Node* lca(Node* n, Node* p, Node* q) {
    if (!n || n == p || n == q) return n;
    Node* l = lca(n->left, p, q); Node* r = lca(n->right, p, q);
    if (l && r) return n;
    return l ? l : r;
}
// ==== kth-iterative
// LC 230: k-th smallest in a BST. Iterative in-order with an explicit stack: stops early, O(h + k).
int kthSmallest(Node* root, int k) {
    vector<Node*> st; Node* cur = root;
    while (cur || !st.empty()) {
        while (cur) { st.push_back(cur); cur = cur->left; }
        cur = st.back(); st.pop_back();
        if (--k == 0) return cur->val;
        cur = cur->right;
    }
    return -1;
}
// ==== level-order
// LC 199: right side view. BFS level by level; the size snapshot separates levels.
vector<int> rightSideView(Node* root) {
    vector<int> out; if (!root) return out;
    queue<Node*> q; q.push(root);
    while (!q.empty()) {
        int sz = q.size();
        for (int i = 0; i < sz; ++i) {
            Node* n = q.front(); q.pop();
            if (i == sz - 1) out.push_back(n->val);
            if (n->left) q.push(n->left);
            if (n->right) q.push(n->right);
        }
    }
    return out;
}
// ==== serialize
// LC 297: serialize with pre-order and '#' for null. Pre-order + nulls is enough to rebuild uniquely.
string serialize(Node* n) {
    if (!n) return "#";
    return to_string(n->val) + "," + serialize(n->left) + "," + serialize(n->right);
}
Node* deserialize(const string& s) {
    stringstream ss(s); string tok;
    auto rec = [&](auto&& self) -> Node* {
        getline(ss, tok, ',');
        if (tok == "#") return nullptr;
        Node* n = new Node(stoi(tok));
        n->left = self(self); n->right = self(self);
        return n;
    };
    return rec(rec);
}
// ==== path-sum-prefix
// LC 437: count downward paths summing to target. Prefix sums on the root-to-node path, undone on backtrack.
int pathSum(Node* root, long long target) {
    unordered_map<long long,int> seen{{0, 1}};
    auto dfs = [&](auto&& self, Node* n, long long sum) -> int {
        if (!n) return 0;
        sum += n->val;
        int cnt = seen.count(sum - target) ? seen[sum - target] : 0;
        ++seen[sum];
        cnt += self(self, n->left, sum) + self(self, n->right, sum);
        --seen[sum];                                            // backtrack: path no longer includes n
        return cnt;
    };
    return dfs(dfs, root, 0);
}
// ==== build
// LC 105: rebuild from pre-order and in-order (unique values). The next pre-order value is the root; in-order splits the sides.
Node* buildTree(const vector<int>& pre, const vector<int>& in) {
    unordered_map<int,int> at; for (int i = 0; i < (int)in.size(); ++i) at[in[i]] = i;
    int next = 0;
    auto rec = [&](auto&& self, int lo, int hi) -> Node* {      // in-order range [lo, hi)
        if (lo == hi) return nullptr;
        Node* n = new Node(pre[next++]); int mid = at[n->val];
        n->left = self(self, lo, mid); n->right = self(self, mid + 1, hi);     // left first: pre-order visits it first
        return n;
    };
    return rec(rec, 0, in.size());
}
// ==== bst-edit
// LC 701 and LC 450: insert into and delete from a BST, O(h). Both return the new root of the subtree.
Node* insertBST(Node* n, int x) {
    if (!n) return new Node(x);
    if (x < n->val) n->left = insertBST(n->left, x); else n->right = insertBST(n->right, x);
    return n;
}
Node* deleteBST(Node* n, int x) {
    if (!n) return nullptr;
    if (x < n->val) n->left = deleteBST(n->left, x);
    else if (x > n->val) n->right = deleteBST(n->right, x);
    else if (!n->left || !n->right) { Node* child = n->left ? n->left : n->right; delete n; return child; }
    else {                                                      // two children: copy the in-order successor, delete it below
        Node* s = n->right; while (s->left) s = s->left;
        n->val = s->val; n->right = deleteBST(n->right, s->val);
    }
    return n;
}
// ==== morris
// Morris in-order: O(n) time, O(1) extra space. Thread each left subtree's rightmost node to the current node, then unthread.
vector<int> morrisInorder(Node* cur) {
    vector<int> out;
    while (cur) {
        if (!cur->left) { out.push_back(cur->val); cur = cur->right; continue; }
        Node* pred = cur->left; while (pred->right && pred->right != cur) pred = pred->right;
        if (!pred->right) { pred->right = cur; cur = cur->left; }              // first visit: add the thread, go left
        else { pred->right = nullptr; out.push_back(cur->val); cur = cur->right; }   // back via the thread: restore the tree
    }
    return out;
}
// ==== lifting
// Binary lifting on a rooted tree: up[k][v] = the 2^k-th ancestor of v. O(n log n) build, O(log n) per query.
struct Lifting {
    int LOG; vector<int> depth; vector<vector<int>> up;
    Lifting(const vector<vector<int>>& adj, int root) : LOG(bit_width(adj.size())), depth(adj.size(), 0), up(LOG, vector<int>(adj.size(), root)) {
        vector<int> order{root};                                // BFS: no recursion depth risk
        for (size_t i = 0; i < order.size(); ++i) {
            int u = order[i];
            for (int k = 1; k < LOG; ++k) up[k][u] = up[k - 1][up[k - 1][u]];   // parents are finished first
            for (int v : adj[u]) if (v != up[0][u]) { up[0][v] = u; depth[v] = depth[u] + 1; order.push_back(v); }
        }
    }
    int kthAncestor(int v, int k) const {                       // LC 1483
        if (k > depth[v]) return -1;
        for (int b = 0; b < LOG; ++b) if (k >> b & 1) v = up[b][v];
        return v;
    }
    int lca(int a, int b) const {
        if (depth[a] < depth[b]) swap(a, b);
        a = kthAncestor(a, depth[a] - depth[b]);
        if (a == b) return a;
        for (int k = LOG - 1; k >= 0; --k) if (up[k][a] != up[k][b]) { a = up[k][a]; b = up[k][b]; }
        return up[0][a];                                        // both now sit just below the LCA
    }
    int dist(int a, int b) const { return depth[a] + depth[b] - 2 * depth[lca(a, b)]; }
};
// ==== reroot
// LC 834: sum of distances from every node, by rerooting. Moving the root from u to child v brings size[v] nodes one step
// closer and pushes the other n - size[v] one step away.
vector<int> sumOfDistances(int n, const vector<vector<int>>& adj) {
    vector<int> size(n, 1), ans(n, 0), parent(n, -1), order{0};
    for (size_t i = 0; i < order.size(); ++i) for (int v : adj[order[i]]) if (v != parent[order[i]]) { parent[v] = order[i]; order.push_back(v); }
    for (int i = n - 1; i > 0; --i) {                           // children before parents: sizes, and the answer for the root
        int v = order[i], p = parent[v];
        size[p] += size[v]; ans[p] += ans[v] + size[v];
    }
    for (int i = 1; i < n; ++i) { int v = order[i]; ans[v] = ans[parent[v]] - size[v] + (n - size[v]); }   // parents first
    return ans;
}
// ==== end

int main() {
    Node* t = build({-10,9,20,N,N,15,7}); assert(maxPathSum(t) == 42); freeTree(t);
    t = build({-3}); assert(maxPathSum(t) == -3); freeTree(t);
    t = build({5,1,4,N,N,3,6}); assert(!isValidBST(t)); freeTree(t);
    t = build({2,1,3}); assert(isValidBST(t)); freeTree(t);
    t = build({INT_MAX}); assert(isValidBST(t)); freeTree(t);
    t = build({3,5,1,6,2,0,8,N,N,7,4});
    Node *p = t->left, *q = t->left->right->right;              // 5 and 4
    assert(lca(t, p, q) == p);
    assert(lca(t, t->left, t->right) == t);
    assert((rightSideView(t) == vector<int>{3,1,8,4}));
    string s = serialize(t); Node* u = deserialize(s); assert(serialize(u) == s); freeTree(u); freeTree(t);
    t = build({5,3,6,2,4,N,N,1}); assert(kthSmallest(t, 3) == 3); assert(kthSmallest(t, 1) == 1); freeTree(t);
    t = build({10,5,-3,3,2,N,11,3,-2,N,1}); assert(pathSum(t, 8) == 3); freeTree(t);
    {
        Node* b = buildTree({3,9,20,15,7}, {9,3,15,20,7}); assert(serialize(b) == "3,9,#,#,20,15,#,#,7,#,#");
        string before = serialize(b); assert((morrisInorder(b) == vector<int>{9,3,15,20,7}) && serialize(b) == before); freeTree(b);
        mt19937 rng(21);
        for (int it = 0; it < 200; ++it) {
            Node* root = nullptr; set<int> s;
            for (int op = 0; op < 40; ++op) {
                int x = rng() % 15;
                if (rng() % 2) { if (s.insert(x).second) root = insertBST(root, x); } else { s.erase(x); root = deleteBST(root, x); }
                assert(morrisInorder(root) == vector<int>(s.begin(), s.end()) && isValidBST(root));
            }
            freeTree(root);
            int n = 1 + rng() % 12; vector<vector<int>> adj(n), d(n, vector<int>(n, 99)); vector<int> par(n, -1);
            for (int i = 0; i < n; ++i) d[i][i] = 0;
            for (int i = 1; i < n; ++i) { int p = rng() % i; par[i] = p; adj[i].push_back(p); adj[p].push_back(i); d[i][p] = d[p][i] = 1; }
            for (int k = 0; k < n; ++k) for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) d[i][j] = min(d[i][j], d[i][k] + d[k][j]);
            Lifting L(adj, 0); auto sod = sumOfDistances(n, adj);
            for (int i = 0; i < n; ++i) {
                assert(sod[i] == accumulate(d[i].begin(), d[i].end(), 0));
                for (int j = 0; j < n; ++j) assert(L.dist(i, j) == d[i][j]);
                for (int k = 0, v = i; k <= n; ++k) { assert(L.kthAncestor(i, k) == v); if (v != -1) v = par[v]; }
            }
        }
    }
    puts("trees: all tests passed");
}
