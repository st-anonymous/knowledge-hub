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
    puts("trees: all tests passed");
}
