# Greedy and intervals

Greedy algorithms make the locally best choice and never reconsider. They are short to code and easy to get wrong, so the senior skill is **justifying** the choice (an exchange argument or an invariant) and knowing when greedy fails and DP is needed (0/1 knapsack, coin change with arbitrary denominations, [bounded change in the vending machine](#lld-vending)).

:::tip Recognise it
Intervals (merge, schedule, rooms, arrows), "minimum number of X to cover Y", reach problems (jump game, gas station), and assignment where sorting reveals the order (assign cookies, boats, task scheduling). If a small counterexample breaks your rule, switch to DP.
:::

## Proving a greedy choice in 30 seconds

**Exchange argument:** take any optimal solution that differs from greedy at the first choice; swap in greedy's choice and show the solution stays valid and no worse. Repeat. For interval scheduling: the interval that ends earliest leaves the most room, so replacing the optimal solution's first interval with it never hurts.

## Intervals cheat sheet

| Problem | Sort by | Rule |
|---|---|---|
| Merge (56) | Start | Extend the last interval if overlapping |
| Insert (57) | Already sorted | Add left part, merge overlapping, add right part |
| Max non-overlapping / min removals (435) | **End** | Take if start ≥ last end |
| Min arrows (452) | End | New arrow when start > last arrow position |
| Rooms needed (253) | Starts and ends separately | Sweep line; or min-heap of end times |
| Interval intersections (986) | Two pointers | Advance the one ending first |
| Employee free time (759) | Start | Merge all, gaps are free |

Decide **closed vs half-open** intervals up front: does `[1,2]` overlap `[2,3]`? It changes `<` vs `<=`.

## Merge (LC 56)

```cpp
// LC 56: sort by start, merge overlapping.
vector<vector<int>> mergeIntervals(vector<vector<int>> v) {
    sort(v.begin(), v.end());
    vector<vector<int>> out;
    for (auto& iv : v) {
        if (out.empty() || out.back()[1] < iv[0]) out.push_back(iv);
        else out.back()[1] = max(out.back()[1], iv[1]);
    }
    return out;
}
```

## Interval scheduling (LC 435)

```cpp
// LC 435: max non-overlapping set = sort by END, take earliest finishing (exchange argument). Answer removes the rest.
int eraseOverlapIntervals(vector<vector<int>> v) {
    sort(v.begin(), v.end(), [](auto& a, auto& b) { return a[1] < b[1]; });
    int kept = 0, end = INT_MIN;
    for (auto& iv : v) if (iv[0] >= end) { ++kept; end = iv[1]; }
    return v.size() - kept;
}
```

## Meeting rooms with a sweep line (LC 253)

```cpp
// LC 253: rooms needed = max overlap. Sweep line over sorted starts and ends.
int minMeetingRooms(const vector<vector<int>>& v) {
    vector<int> s, e;
    for (auto& iv : v) { s.push_back(iv[0]); e.push_back(iv[1]); }
    sort(s.begin(), s.end()); sort(e.begin(), e.end());
    int rooms = 0, best = 0;
    for (size_t i = 0, j = 0; i < s.size(); ++i) {
        while (j < e.size() && e[j] <= s[i]) { --rooms; ++j; }   // end before start frees a room (half-open)
        best = max(best, ++rooms);
    }
    return best;
}
```

## Reach problems (LC 45, 134)

Jump game II is BFS by levels in disguise: each "level" is the range reachable with k jumps.

```cpp
// LC 45: minimum jumps with BFS-like levels over the farthest reach.
int jump(const vector<int>& a) {
    int jumps = 0, curEnd = 0, far = 0;
    for (int i = 0; i + 1 < (int)a.size(); ++i) {
        far = max(far, i + a[i]);
        if (i == curEnd) { ++jumps; curEnd = far; }
    }
    return jumps;
}
```

Gas station: if the total is non-negative a start exists, and any start before a negative prefix cannot work, so the answer is the index after the last reset.

```cpp
// LC 134: if total gas >= total cost a solution exists; start after the last point where the tank went negative.
int canCompleteCircuit(const vector<int>& gas, const vector<int>& cost) {
    int total = 0, tank = 0, start = 0;
    for (size_t i = 0; i < gas.size(); ++i) {
        total += gas[i] - cost[i]; tank += gas[i] - cost[i];
        if (tank < 0) { start = i + 1; tank = 0; }
    }
    return total >= 0 ? start : -1;
}
```

## Partition labels (LC 763)

```cpp
// LC 763: extend the current part to the last occurrence of every char seen.
vector<int> partitionLabels(const string& s) {
    array<int,26> last{}; for (int i = 0; i < (int)s.size(); ++i) last[s[i] - 'a'] = i;
    vector<int> out; int start = 0, end = 0;
    for (int i = 0; i < (int)s.size(); ++i) {
        end = max(end, last[s[i] - 'a']);
        if (i == end) { out.push_back(end - start + 1); start = i + 1; }
    }
    return out;
}
```

## Two-pass greedy (LC 135)

When constraints point both ways, satisfy each direction in its own pass and combine.

```cpp
// LC 135: two passes satisfy left and right neighbour constraints independently, then take the max.
int candy(const vector<int>& r) {
    int n = r.size(); vector<int> c(n, 1);
    for (int i = 1; i < n; ++i) if (r[i] > r[i - 1]) c[i] = c[i - 1] + 1;
    for (int i = n - 2; i >= 0; --i) if (r[i] > r[i + 1]) c[i] = max(c[i], c[i + 1] + 1);
    return accumulate(c.begin(), c.end(), 0);
}
```

## Where greedy fails

| Problem | Why greedy fails | Use |
|---|---|---|
| Coin change with {1, 3, 4}, amount 6 | Greedy 4+1+1 = 3 coins; optimal 3+3 = 2 | DP |
| 0/1 knapsack | Best ratio item may block a better combination | DP |
| Weighted interval scheduling | Earliest end ignores weights | DP + binary search |
| Shortest path with negative edges | Settled nodes can improve | Bellman-Ford |

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 56 / 57 | Merge / Insert Interval | Basics | Medium |
| 435 | Non-overlapping Intervals | Sort by end | Medium |
| 452 | Minimum Arrows to Burst Balloons | Sort by end | Medium |
| 253 | Meeting Rooms II | Sweep or heap | Medium |
| 986 | Interval List Intersections | Two pointers | Medium |
| 1235 | Maximum Profit in Job Scheduling | Weighted: DP + binary search | Hard |
| 55 / 45 | Jump Game I / II | Reach | Medium |
| 134 | Gas Station | Prefix reset | Medium |
| 763 | Partition Labels | Last occurrence | Medium |
| 135 | Candy | Two passes | Hard |
| 406 | Queue Reconstruction by Height | Sort then insert | Medium |
| 630 | Course Schedule III | Greedy + max-heap swap | Hard |
| 2402 | Meeting Rooms III | Two heaps | Hard |

:::note Tested
Source: `code/dsa/greedy.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. The interval scheduling greedy is checked against brute force on 300 random inputs.
:::
