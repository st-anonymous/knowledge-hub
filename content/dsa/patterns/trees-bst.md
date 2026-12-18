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

## Senior notes

- **Recursion depth:** a skewed tree of 10⁵ nodes can overflow the stack (about 1 MB default on many judges with deep frames). Mention the iterative version or an explicit stack.
- **Morris traversal** gives O(1) extra space in-order by temporarily threading right pointers; know that it exists and that it mutates the tree during traversal.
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

:::note Tested
Source: `code/dsa/trees.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined` (no leaks: every test tree is freed).
:::
