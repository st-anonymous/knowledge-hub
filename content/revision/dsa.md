# Revision: DSA patterns

Read the signal, name the pattern, state the complexity, then code. Then recall the code from the [templates and traps](#rev-dsa-templates) sheet. Full guide: [recognition](#dsa-recognition).

| Signal in the problem | Pattern | Typical complexity |
|---|---|---|
| Best contiguous sum | [Kadane](#dsa-array-page) | O(n) |
| More than n/2 or n/3 copies | [Majority vote](#dsa-array-page), then verify | O(n), O(1) space |
| Three groups in place; values 1..n, missing or duplicate | [Dutch flag, cyclic sort](#dsa-array-page) | O(n), O(1) space |
| Next arrangement; rotate or spiral a matrix | [Next permutation, matrix walks](#dsa-array-page) | O(n) / O(cells) |
| Pair or triple with a target sum, sorted input | [Two pointers](#dsa-window) | O(n) after sort |
| Longest or shortest subarray or substring with a condition | [Sliding window](#dsa-window) | O(n) |
| Count subarrays with sum k, "seen before" | [Prefix sums plus hash map](#dsa-hashing) | O(n) |
| Sorted input, or "minimum value such that…" | [Binary search on answer](#dsa-bsearch) | O(n log range) |
| Count inversions; small integer keys | [Merge sort, counting and radix sort](#dsa-sorting-page) | O(n log n) / O(n + K) |
| Matching, nesting, expressions | [Stack](#dsa-stacks-page) | O(n) |
| "Design a class with O(1) operations" | [Hash map plus vector or lists](#dsa-stacks-page) | O(1) |
| Next greater or smaller, histogram areas | [Monotonic stack](#dsa-mono-stack) | O(n) |
| Top k, k-th largest, merge k lists, running median | [Heaps](#dsa-heaps-topk) | O(n log k) |
| Tree paths, LCA, validate BST, serialise | [Trees and BST](#dsa-trees-bst) | O(n) |
| Many ancestor or LCA queries; an answer for every root | [Binary lifting, rerooting](#dsa-trees-bst) | O(log n) per query / O(n) |
| Grid or graph reachability, levels, topological order | [Graphs: BFS, DFS, topo](#dsa-graphs-page) | O(V + E) |
| Weighted shortest path | [Dijkstra, Bellman-Ford, 0-1 BFS, A*](#dsa-paths-page) | O(E log V) for Dijkstra |
| Connect everything at minimum cost | [Kruskal or Prim](#dsa-union-find-page) | O(E log E) or O(V²) |
| Connectivity with merges, redundant edge, groups | [Union-find](#dsa-union-find-page) | ≈ O(α(n)) per op |
| Mutual reachability; critical links or nodes | [SCC, bridges](#dsa-adv-graphs-page) | O(V + E) |
| Use every edge once; assign pairs; maximum throughput | [Euler path, matching, max flow](#dsa-adv-graphs-page) | O(E) / O(VE) / O(V²E) |
| All combinations, permutations, N-queens, partitions | [Backtracking](#dsa-backtracking-page) | Exponential, prune |
| Prefix queries over words, word search | [Tries](#dsa-tries-page) | O(length) |
| Find a pattern, borders, periods | [KMP, Z-function](#dsa-strings-page) | O(n + m) |
| Compare or repeat substrings; palindromic substring | [Rolling hash; expand or Manacher](#dsa-strings-page) | O(n log n); O(n²) or O(n) |
| Range queries mixed with updates | [Fenwick or segment tree](#dsa-range-page) | O(log n) per op |
| Count ways, min cost, "can we…" with overlapping subproblems | [DP core](#dsa-dp-core) | States × transition |
| Best way to merge or split a range; subsets; digits; per tree node | [Interval, bitmask, digit, tree DP](#dsa-dp-advanced) | Varies |
| Two players play optimally; probability after k steps | [Game and probability DP](#dsa-dp-advanced) | States × moves |
| Intervals, scheduling, "minimum number of…" | [Greedy](#dsa-greedy-page) | O(n log n) |
| n ≤ 20, XOR, modulo 1e9+7 | [Bits and math](#dsa-bits-page) | Varies |
| Subsets with n ≈ 40; recurrence with n ≈ 10^18 | [Meet in the middle; matrix power](#dsa-bits-page) | O(2^(n/2) · n); O(k³ log n) |
| In-place list surgery, cycle, middle | [Linked lists](#dsa-lists-page) | O(n), O(1) space |

## Constraint to complexity

| n up to | Aim for |
|---|---|
| 10 to 12 | O(n!) or O(2^n · n) |
| 20 to 25 | O(2^n) |
| 40 | O(2^(n/2) · n) |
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
