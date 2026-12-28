# Trees and BSTs

Almost every tree problem is one of three shapes: **post-order that returns a value** (heights, sums, "best path"), **pre-order that passes state down** (bounds, path so far), or **BFS by level**. At SDE2/SDE3 the bar is writing these without bugs, explaining the recursion contract in one sentence, and knowing when recursion depth is a problem.

:::tip Recognise it
Before coding, write the function's contract: "returns the best downward path starting at n" or "returns true if the subtree's values are all in (lo, hi)". If you cannot say it in one sentence, the recursion will be wrong.
:::

| Shape | Direction | Examples |
|---|---|---|
| Return a value up (post-order) | Children first | Height, diameter (543), max path sum (124), balanced (110), LCA (236) |
| Pass state down (pre-order) | Parent first | Validate BST (98), path sum (112/113/437), sum root to leaf (129) |
| In-order on a BST | Sorted order | Kth smallest (230), recover BST (99), BST iterator (173) |
| BFS by level | Queue + size snapshot | Right side view (199), zigzag (103), connect next (116) |
| Encode structure | Pre-order + nulls | Serialize (297), subtree check (572), duplicate subtrees (652) |

## Return one thing, update another (LC 124)

The recursion returns what the parent can extend (one branch), while a separate variable records the best path that bends at this node. Diameter (543) is the same code with heights.

```cpp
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
```

## Pass bounds down (LC 98)

Checking only `left < node < right` is the classic bug; each node must respect **all** ancestors, so pass an open interval down. Use `long long` bounds so a node equal to `INT_MAX` is still valid.

```cpp
// LC 98: pass bounds down. Using long long (or nullable bounds) avoids the INT_MIN/INT_MAX edge case.
bool isValidBST(Node* n, long long lo = LLONG_MIN, long long hi = LLONG_MAX) {
    if (!n) return true;
    if (n->val <= lo || n->val >= hi) return false;
    return isValidBST(n->left, lo, n->val) && isValidBST(n->right, n->val, hi);
}
```

## Lowest common ancestor (LC 236)

Return p or q when found; the first node that gets non-null from both sides is the LCA. In a BST (235), walk down from the root instead: O(h) without recursion.

```cpp
// LC 236: lowest common ancestor in a binary tree (not BST). Post-order: the first node where p and q split.
Node* lca(Node* n, Node* p, Node* q) {
    if (!n || n == p || n == q) return n;
    Node* l = lca(n->left, p, q); Node* r = lca(n->right, p, q);
    if (l && r) return n;
    return l ? l : r;
}
```

## Iterative in-order (LC 230)

The explicit stack version is worth knowing by heart: it stops early, avoids recursion depth limits on skewed trees, and is the BST iterator (173) with the loop split across `next()` calls.

```cpp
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
```

## BFS by level (LC 199)

```cpp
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
```

## Serialize and deserialize (LC 297)

Pre-order with null markers uniquely encodes a binary tree. (In-order alone does not; in-order plus pre-order does if values are unique.)

```cpp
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
```

## Prefix sums on a tree path (LC 437)

The array prefix-sum trick from [hashing and prefix sums](#dsa-hashing) works on the root-to-node path, as long as you **undo** the count when you backtrack.

```cpp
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
```

## Rebuild from two traversals (LC 105)

```cpp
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
```

From in-order and **post**-order (LC 106), read the post-order from the back and build the right side first.

## Insert and delete in a BST (LC 701, 450)

```cpp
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
```

Without rebalancing, sorted input degrades the tree to a list with O(n) operations. AVL trees (height difference of at most 1, faster lookups) and red-black trees (at most twice the minimum height, fewer rotations per update) fix this with rotations. Nobody expects you to code the balancing; be able to say which one the libraries use and why.

## Morris traversal: O(1) space (LC 94)

Instead of a stack, temporarily point the in-order predecessor's empty right link at the current node. Each edge is walked a constant number of times, so it stays O(n).

```cpp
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
```

The tree is modified during the walk, so it is not safe with concurrent readers, and stopping early leaves threads behind.

## Binary lifting: k-th ancestor and LCA with many queries (LC 1483)

One LCA query is best answered with the recursion above. For 10^5 queries, precompute the 2^k-th ancestor of every node and jump in powers of two.

```cpp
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
```

The same table can hold the minimum, maximum or sum of the edges along each jump, which answers path queries (LC 2846).

## Rerooting: an answer for every node (LC 834)

If the question is "compute X with each node as the root", do not run n separate DFS passes. Solve it for one root bottom-up, then move the root along each edge top-down in O(1).

```cpp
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
```

## Senior notes

- **Recursion depth:** a skewed tree of 10⁵ nodes can overflow the stack (about 1 MB default on many judges with deep frames). Mention the iterative version or an explicit stack.
- **Balanced BSTs in practice:** `std::map`/`std::set` are red-black trees: O(log n) insert, erase, `lower_bound`. Java's `TreeMap` is the same. Use them for "ordered set with floor/ceiling" problems instead of writing your own.
- **Lambdas recursing in C++20:** `auto f = [&](auto&& self, ...)` is the pattern used above; `std::function` works but is slower.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 543 | Diameter of Binary Tree | Return height, update diameter | Easy |
| 124 | Binary Tree Maximum Path Sum | Drop negative branches | Hard |
| 110 | Balanced Binary Tree | Return -1 as "unbalanced" sentinel | Easy |
| 98 | Validate BST | Bounds, overflow | Medium |
| 99 | Recover BST | In-order, two swapped nodes | Medium |
| 230 | Kth Smallest in BST | Iterative in-order | Medium |
| 236 | LCA of Binary Tree | Post-order split | Medium |
| 105 | Construct from Preorder and Inorder | Hash map of in-order indices | Medium |
| 297 | Serialize and Deserialize | Pre-order with nulls | Hard |
| 437 | Path Sum III | Prefix sums with backtracking | Medium |
| 199 | Right Side View | BFS levels | Medium |
| 662 | Maximum Width | Index nodes, watch overflow | Medium |
| 968 | Binary Tree Cameras | Greedy post-order with 3 states | Hard |
| 337 | House Robber III | Tree DP: return (take, skip) | Medium |
| 94 | Binary Tree Inorder Traversal | Recursive, stack, Morris | Easy |
| 701 / 450 | Insert into / Delete Node in a BST | Successor replacement | Medium |
| 834 | Sum of Distances in Tree | Rerooting | Hard |
| 1483 | Kth Ancestor of a Tree Node | Binary lifting | Hard |
| 2846 | Minimum Edge Weight Equilibrium Queries in a Tree | LCA + counts per weight | Hard |

:::note Tested
Source: `code/dsa/trees.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined` (no leaks: every test tree is freed).
:::
