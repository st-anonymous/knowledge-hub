# Stacks, queues and data structure design

Two related families. The first uses a stack or queue to remember unfinished work: brackets, expressions, nested structures. The second asks you to **design a class** with O(1) operations, which nearly always means combining two simple structures so that each covers the other's weakness.

:::tip Recognise it
"Matching", "nested", "undo", "evaluate the expression" → stack. "Process in arrival order", "last N seconds" → queue. "Design a structure that supports X, Y and Z in O(1)" → a hash map plus something with order. For "next greater or smaller element", go to the [monotonic stack](#dsa-mono-stack).
:::

## Matching brackets (LC 20, 32)

```cpp
// LC 20: push the closer you expect; every closer must match the top.
bool isValid(const string& s) {
    vector<char> st;
    for (char c : s) {
        if (c == '(') st.push_back(')');
        else if (c == '[') st.push_back(']');
        else if (c == '{') st.push_back('}');
        else { if (st.empty() || st.back() != c) return false; st.pop_back(); }
    }
    return st.empty();
}
// LC 32: longest valid parentheses. The stack bottom holds the index just before the current valid run.
int longestValidParentheses(const string& s) {
    vector<int> st{-1}; int best = 0;
    for (int i = 0; i < (int)s.size(); ++i) {
        if (s[i] == '(') { st.push_back(i); continue; }
        st.pop_back();
        if (st.empty()) st.push_back(i);                        // unmatched ')': new barrier
        else best = max(best, i - st.back());
    }
    return best;
}
```

Storing **indices** instead of characters turns a yes/no check into a length calculation. If there is only one type of bracket, a counter is enough for validity.

## Min stack (LC 155)

```cpp
// LC 155: each entry stores the minimum of everything at or below it, so pop restores the old minimum.
class MinStack {
    vector<pair<int,int>> st;                                   // (value, min so far)
public:
    void push(int x) { st.push_back({x, st.empty() ? x : min(x, st.back().second)}); }
    void pop() { st.pop_back(); }
    int top() const { return st.back().first; }
    int getMin() const { return st.back().second; }
};
```

The general idea is to store an aggregate next to each element. It works for max, gcd or sum, and it gives a **queue** with O(1) amortised minimum when combined with the next trick.

## Queue from two stacks (LC 232)

```cpp
// LC 232: queue from two stacks. Each element moves once from in to out: O(1) amortised.
class MyQueue {
    vector<int> in, out;
    void shift() { if (out.empty()) while (!in.empty()) { out.push_back(in.back()); in.pop_back(); } }
public:
    void push(int x) { in.push_back(x); }
    int pop() { shift(); int x = out.back(); out.pop_back(); return x; }
    int peek() { shift(); return out.back(); }
    bool empty() const { return in.empty() && out.empty(); }
};
```

A single `pop` can cost O(n), but each element is moved only once in its lifetime, so n operations cost O(n) in total.

## Ring buffer (LC 622)

```cpp
// LC 622: fixed-size circular queue. Head plus count avoids the "full or empty?" ambiguity.
class RingBuffer {
    vector<int> buf; int head = 0, cnt = 0;
public:
    explicit RingBuffer(int k) : buf(k) {}
    bool push(int x) {
        if (cnt == (int)buf.size()) return false;
        buf[(head + cnt++) % buf.size()] = x; return true;
    }
    bool pop() {
        if (!cnt) return false;
        head = (head + 1) % buf.size(); --cnt; return true;
    }
    int front() const { return cnt ? buf[head] : -1; }
    int back() const { return cnt ? buf[(head + cnt - 1) % buf.size()] : -1; }
};
```

This is the structure behind `ArrayBlockingQueue`, network card queues and log buffers: fixed memory and no allocation per element. With a power-of-two size, `% n` becomes `& (n - 1)`.

## Expression evaluation (LC 224, 227, 772)

Two stacks, one for values and one for operators. Before pushing an operator, apply everything on the stack that binds at least as tightly.

```cpp
// LC 224 + 227 (772): + - * / and parentheses, with two stacks. Apply waiting operators of equal or higher precedence first.
int calculate(const string& s) {
    vector<long long> nums; vector<char> ops;
    auto prec = [](char c) { return c == '(' ? 0 : (c == '+' || c == '-') ? 1 : 2; };
    auto apply = [&] {
        long long b = nums.back(); nums.pop_back(); long long a = nums.back(); nums.pop_back();
        char op = ops.back(); ops.pop_back();
        nums.push_back(op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b);
    };
    char prev = '(';                                            // last non-space char: detects a unary sign
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == ' ') continue;
        if (isdigit((unsigned char)c)) {
            long long v = 0;
            while (i < s.size() && isdigit((unsigned char)s[i])) v = v * 10 + (s[i++] - '0');
            --i; nums.push_back(v);
        } else if (c == '(') ops.push_back(c);
        else if (c == ')') { while (ops.back() != '(') apply(); ops.pop_back(); }
        else {
            if (prev == '(') nums.push_back(0);                 // "-x" at the start or after '(' becomes 0 - x
            while (!ops.empty() && prec(ops.back()) >= prec(c)) apply();
            ops.push_back(c);
        }
        prev = c;
    }
    while (!ops.empty()) apply();
    return (int)nums.back();
}
```

Using `>=` makes operators left-associative, so `8-3-2` is 3 and not 7. A right-associative operator such as power would use `>`. Reverse Polish notation (LC 150) is the same machine without the operator stack.

## Nested structures (LC 394)

```cpp
// LC 394: "3[a2[c]]" -> "accaccacc". Save the outer string and the repeat count at each '['.
string decodeString(const string& s) {
    vector<pair<string,int>> st; string cur; int k = 0;
    for (char c : s) {
        if (isdigit((unsigned char)c)) k = k * 10 + (c - '0');
        else if (c == '[') { st.push_back({cur, k}); cur.clear(); k = 0; }
        else if (c == ']') {
            auto [outer, times] = st.back(); st.pop_back();
            while (times--) outer += cur;
            cur = outer;
        } else cur += c;
    }
    return cur;
}
```

Any recursive format (JSON, nested lists, file paths) can be parsed this way: push the outer context on open, pop and combine on close.

## Design by combining structures

| Requirement | Combination | Problem |
|---|---|---|
| O(1) lookup and O(1) "least recently used" | Hash map + doubly linked list | LRU cache (146), [full design](#lld-lru) |
| O(1) lookup and O(1) "least frequently used" | Hash map + one list per frequency | LFU cache (460) |
| O(1) insert, delete and random pick | Vector + hash map of positions | RandomizedSet (380) |
| O(1) increment, decrement, min and max key | Hash map + linked list of count buckets | All O`one (432) |
| Most frequent, then most recent | Map of counts + a stack per count | Maximum frequency stack (895) |
| Value at a point in time | Hash map + sorted array per key, binary search | Time based key-value store (981) |
| Ordered set with O(log n) expected operations | Skip list | Design skiplist (1206) |

### Insert, delete, getRandom in O(1) (LC 380)

```cpp
// LC 380: insert, remove and getRandom in O(1). Vector for random access, map for positions; swap with the last to remove.
class RandomizedSet {
    vector<int> v; unordered_map<int,int> pos; mt19937 rng{random_device{}()};
public:
    bool insert(int x) {
        if (!pos.emplace(x, v.size()).second) return false;
        v.push_back(x); return true;
    }
    bool remove(int x) {
        auto it = pos.find(x); if (it == pos.end()) return false;
        int i = it->second, last = v.back();
        v[i] = last; pos[last] = i;                             // order matters when x is itself the last element
        v.pop_back(); pos.erase(x);
        return true;
    }
    int getRandom() { return v[uniform_int_distribution<int>(0, (int)v.size() - 1)(rng)]; }
};
```

### LFU cache (LC 460)

```cpp
// LC 460: LFU cache with O(1) operations. One recency list per frequency; evict the oldest in the lowest frequency.
class LFUCache {
    struct Entry { int val, freq; list<int>::iterator it; };
    int cap, minFreq = 0;
    unordered_map<int, Entry> data;
    unordered_map<int, list<int>> byFreq;                       // frequency -> keys, most recent first
    void touch(int key, Entry& e) {
        auto& l = byFreq[e.freq]; l.erase(e.it);
        if (l.empty()) { byFreq.erase(e.freq); if (minFreq == e.freq) ++minFreq; }
        auto& up = byFreq[++e.freq]; up.push_front(key); e.it = up.begin();
    }
public:
    explicit LFUCache(int capacity) : cap(capacity) {}
    int get(int key) {
        auto it = data.find(key); if (it == data.end()) return -1;
        touch(key, it->second); return it->second.val;
    }
    void put(int key, int value) {
        if (cap == 0) return;
        if (auto it = data.find(key); it != data.end()) { it->second.val = value; touch(key, it->second); return; }
        if ((int)data.size() == cap) {
            auto& l = byFreq[minFreq]; data.erase(l.back()); l.pop_back();
            if (l.empty()) byFreq.erase(minFreq);
        }
        auto& l = byFreq[1]; l.push_front(key);
        data[key] = {value, 1, l.begin()}; minFreq = 1;         // a new key always has the lowest frequency
    }
};
```

`minFreq` never needs a search: it goes up only when its own list becomes empty, and a new key resets it to 1.

## Skip list in one paragraph

A skip list is a sorted linked list with express lanes. Each node is promoted to the next level with probability 1/2 (Redis uses 1/4), so search drops down through O(log n) expected levels. It gives the same complexity as a balanced tree with simpler code, easy range scans and practical lock-free versions, which is why [Redis sorted sets](#redis-core) and Java's `ConcurrentSkipListMap` use it.

## Pitfalls

- **Reading `top()` of an empty stack:** check for it first, as in the unmatched-closer case.
- **Unary minus** and spaces in calculators.
- **Order of updates in RandomizedSet:** write the moved element's position before erasing the removed key.
- **LFU ties:** among equal frequencies, evict the least recently used.
- **Thread safety:** a design question often ends with "now make it concurrent". Name the lock granularity.

## Practice list

| # | Problem | Twist | Level |
|---|---|---|---|
| 20 / 1249 | Valid Parentheses / Minimum Remove to Make Valid | Matching | Easy / Medium |
| 32 | Longest Valid Parentheses | Index stack | Hard |
| 155 | Min Stack | Aggregate per entry | Medium |
| 232 / 225 | Queue using Stacks / Stack using Queues | Amortised cost | Easy |
| 622 | Design Circular Queue | Ring buffer | Medium |
| 150 | Evaluate Reverse Polish Notation | One stack | Medium |
| 224 / 227 / 772 | Basic Calculator I / II / III | Precedence, parentheses | Hard / Medium / Hard |
| 394 / 71 | Decode String / Simplify Path | Nested context | Medium |
| 735 / 636 | Asteroid Collision / Exclusive Time of Functions | Simulation | Medium |
| 380 / 381 | Insert Delete GetRandom I / II | II: set of positions per value | Medium / Hard |
| 146 / 460 | LRU Cache / LFU Cache | Map plus lists | Medium / Hard |
| 895 | Maximum Frequency Stack | Stack per frequency | Hard |
| 981 / 362 | Time Based Key-Value Store / Design Hit Counter | Time in the data | Medium |
| 432 | All O`one Data Structure | Bucket list | Hard |

## Quick check

:::q[mid] Why is a queue made of two stacks O(1) amortised?
Each element is pushed to `in` once, moved to `out` once and popped once: three constant-time steps. The expensive transfer happens only when `out` is empty, and it pays for as many cheap pops as elements it moves.
:::

:::q[senior] How would you design a hit counter for the last 5 minutes at very high traffic?
Do not store timestamps. Keep a ring of 300 one-second buckets, each with a second number and a count. On a hit, take bucket `t % 300`; if its second is old, reset it, then add one. A query sums the buckets whose second is within the window. Memory is constant and accuracy is one second. Across many servers, each keeps its own ring and an aggregator sums them, or Redis holds one counter per second with a TTL.
:::

:::q[senior] LRU or LFU for a production cache?
LRU is simple and adapts quickly, but one large scan can flush it. LFU keeps truly popular items, but old favourites linger unless counts decay. Real systems use hybrids: Redis offers approximated LRU and LFU with decaying counters, and Caffeine uses W-TinyLFU, a small LRU window in front of a frequency filter. Choose by measuring the hit rate on a real trace.
:::

:::note Tested
Source: `code/dsa/stackqueue.cpp`, compiled with `-std=c++20 -fsanitize=address,undefined`. The LFU cache is checked against a direct simulation on 100 random operation sequences.
:::
