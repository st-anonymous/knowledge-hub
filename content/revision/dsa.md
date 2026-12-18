# Revision: DSA patterns

Read the signal, name the pattern, state the complexity, then code. Full guide: [recognition](#dsa-recognition).

| Signal in the problem | Pattern | Typical complexity |
|---|---|---|
| Pair or triple with a target sum, sorted input | [Two pointers](#dsa-window) | O(n) after sort |
| Longest or shortest subarray or substring with a condition | [Sliding window](#dsa-window) | O(n) |
| Count subarrays with sum k, "seen before" | [Prefix sums plus hash map](#dsa-hashing) | O(n) |
| Sorted input, or "minimum value such that…" | [Binary search on answer](#dsa-bsearch) | O(n log range) |
| Next greater or smaller, histogram areas | [Monotonic stack](#dsa-mono-stack) | O(n) |
| Top k, k-th largest, merge k lists, running median | [Heaps](#dsa-heaps-topk) | O(n log k) |
| Tree paths, LCA, validate BST, serialise | [Trees and BST](#dsa-trees-bst) | O(n) |
| Grid or graph reachability, levels, topological order | [Graphs: BFS, DFS, topo](#dsa-graphs-page) | O(V + E) |
| Weighted shortest path, minimum spanning tree | [Dijkstra, Bellman-Ford, MST](#dsa-paths-page) | O(E log V) |
| Connectivity with merges, redundant edge, groups | [Union-find](#dsa-union-find-page) | ≈ O(α(n)) per op |
| All combinations, permutations, N-queens, partitions | [Backtracking](#dsa-backtracking-page) | Exponential, prune |
| Prefix queries over words, word search | [Tries](#dsa-tries-page) | O(length) |
| Count ways, min cost, "can we…" with overlapping subproblems | [DP core](#dsa-dp-core) | States × transition |
| Intervals, LIS in O(n log n), bitmask, digit, tree DP | [Advanced DP](#dsa-dp-advanced) | Varies |
| Intervals, scheduling, "minimum number of…" | [Greedy](#dsa-greedy-page) | O(n log n) |
| n ≤ 20, XOR, modulo 1e9+7 | [Bits and math](#dsa-bits-page) | Varies |
| In-place list surgery, cycle, middle | [Linked lists](#dsa-lists-page) | O(n), O(1) space |

## Constraint to complexity

| n up to | Aim for |
|---|---|
| 10 to 12 | O(n!) or O(2^n · n) |
| 20 to 25 | O(2^n) |
| 500 | O(n^3) |
| 5,000 | O(n^2) |
| 10^5 to 10^6 | O(n log n) or O(n) |
| 10^9 or more | O(log n) or O(1), math |

## In the round

1. Restate, ask about input size, duplicates, negatives, empty input.
2. Give the brute force and its complexity in one sentence.
3. Name the pattern and the better complexity before coding.
4. Code in [C++](#dsa-cpp) with clear names; use `long long` when sums can overflow.
5. Dry-run one normal and one edge case out loud, then state final complexity.
