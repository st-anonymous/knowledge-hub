# Pattern recognition and the senior approach

At SDE2/SDE3 the problem itself is rarely the differentiator; how you get there is. Interviewers look for a fast path from constraints to approach, a clear explanation of the trade-off, clean code on the first pass, and your own testing.

## Read the constraints first

The input size tells you the complexity budget (roughly 10^8 simple operations per second):

| n up to | Target complexity | Usual approaches |
|---|---|---|
| 10 to 12 | O(n!) or O(2^n · n) | Permutations, backtracking |
| 20 to 25 | O(2^n) | Subsets, bitmask DP |
| Around 40 | O(2^(n/2) · n) | [Meet in the middle](#dsa-bits-page) |
| 100 to 500 | O(n³) | Interval DP, Floyd–Warshall |
| 1,000 to 5,000 | O(n²) | 2D DP, all pairs |
| 10^5 to 10^6 | O(n log n) or O(n) | Sorting, heaps, binary search, two pointers, prefix sums, hashing, union-find |
| 10^9 and above | O(log n) or O(1) | Binary search on the answer, math |

## Signals to patterns

| The problem says | Think of |
|---|---|
| Best contiguous sum, majority element, values 1..n in O(1) space | [Array techniques](#dsa-array-page): Kadane, vote, cyclic sort |
| Contiguous subarray or substring, monotonic condition | [Sliding window](#dsa-window) |
| Subarray sum or count with negatives | [Prefix sums plus hash map](#dsa-hashing) |
| Sorted input, pair or triplet target | [Two pointers](#dsa-window) |
| "Minimum possible maximum", "at least X days" | [Binary search on the answer](#dsa-bsearch) |
| Next greater or smaller element, spans, histograms | [Monotonic stack](#dsa-mono-stack) |
| Matching, nesting, expressions; "design a class with O(1) operations" | [Stacks, queues and design](#dsa-stacks-page) |
| Top k, k-th largest, merge k sorted, streaming median | [Heaps](#dsa-heaps-topk) |
| Count pairs i < j by value; small integer keys | [Modified sorts](#dsa-sorting-page) |
| Range queries mixed with updates | [Fenwick or segment tree](#dsa-range-page) |
| Dependencies, ordering of tasks | [Topological sort](#dsa-graphs-page) |
| Connected components, merging groups, cycle detection in undirected graphs | [Union-find](#dsa-union-find-page) |
| Mutual reachability, single points of failure, use every edge once, assignment | [Advanced graphs](#dsa-adv-graphs-page) |
| Shortest path, unweighted grid | BFS; weighted: [Dijkstra](#dsa-paths-page); 0/1 weights: 0-1 BFS |
| All combinations, subsets, placements | [Backtracking](#dsa-backtracking-page) |
| Optimal value with overlapping choices | [DP](#dsa-dp-core): identify state, transition, base case |
| Two players playing optimally, probability after k steps | [Game or probability DP](#dsa-dp-advanced) |
| Prefix lookups, word search, autocomplete | [Trie](#dsa-tries-page) |
| Pattern search, repeated substring, palindromic substring | [String algorithms](#dsa-strings-page) |
| Intervals: merge, insert, meeting rooms | [Greedy](#dsa-greedy-page): sort by start (or end), sweep, heap |

## How a senior runs the 45 minutes

1. **Clarify (2 to 3 min):** input sizes, value ranges (negatives? duplicates?), output format, edge cases. Restate the problem with a small example.
2. **Brute force out loud (1 min):** name it and its complexity; it shows you understand the problem and gives a fallback.
3. **Optimise (5 to 10 min):** say which pattern and why the constraints demand it. Agree on the approach before coding.
4. **Code (15 min):** clean names, small helpers, no premature micro-optimisation. Narrate key decisions, not every line.
5. **Test (5 min):** dry-run a normal case and two edge cases by hand. Find your own bugs before the interviewer does.
6. **Complexity and follow-ups:** time and space, then what changes for streaming input, huge data, or concurrency.

:::tip What separates SDE3 answers
Discussing alternatives with trade-offs (heap vs quickselect vs bucket sort for top-k), proving why a greedy choice is safe, and connecting to real systems ("this is the same as merging sorted runs in an LSM compaction").
:::

## Practice method for 12 weeks

- Two patterns a week; for each, solve 6 to 10 problems from its list, at least 2 hard.
- Time-box: 25 minutes to an approach. If stuck, read only the hint or the pattern, then solve it yourself.
- Re-solve every problem you needed help with after 3 days and again after 2 weeks.
- From week 6, do one timed mixed set (two random mediums in 45 minutes) every week.
- Keep a mistakes log: the bug, why it happened, the check that would have caught it.
