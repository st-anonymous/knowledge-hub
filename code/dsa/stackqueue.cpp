#include <bits/stdc++.h>
using namespace std;

// ==== parens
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
// ==== minstack
// LC 155: each entry stores the minimum of everything at or below it, so pop restores the old minimum.
class MinStack {
    vector<pair<int,int>> st;                                   // (value, min so far)
public:
    void push(int x) { st.push_back({x, st.empty() ? x : min(x, st.back().second)}); }
    void pop() { st.pop_back(); }
    int top() const { return st.back().first; }
    int getMin() const { return st.back().second; }
};
// ==== twostacks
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
// ==== ring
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
// ==== calculator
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
// ==== decode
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
// ==== randomset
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
// ==== lfu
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
// ==== end

int main() {
    assert(isValid("()[]{}") && isValid("{[]}") && !isValid("(]") && !isValid("(") && !isValid(")"));
    assert(longestValidParentheses(")()())") == 4 && longestValidParentheses("(()") == 2 && longestValidParentheses("") == 0);
    MinStack ms; ms.push(-2); ms.push(0); ms.push(-3); assert(ms.getMin() == -3); ms.pop(); assert(ms.top() == 0 && ms.getMin() == -2);
    MyQueue q; q.push(1); q.push(2); assert(q.peek() == 1 && q.pop() == 1); q.push(3); assert(q.pop() == 2 && q.pop() == 3 && q.empty());
    RingBuffer r(3); assert(r.push(1) && r.push(2) && r.push(3) && !r.push(4) && r.back() == 3 && r.pop() && r.push(4) && r.back() == 4 && r.front() == 2);
    assert(calculate("(1+(4+5+2)-3)+(6+8)") == 23 && calculate("3+2*2") == 7 && calculate(" 3+5 / 2 ") == 5);
    assert(calculate("-2+1") == -1 && calculate("2*(5+5*2)/3+(6/2+8)") == 21 && calculate("1-(-2)") == 3 && calculate("8-3-2") == 3 && calculate("14/3*2") == 8);
    assert(decodeString("3[a]2[bc]") == "aaabcbc" && decodeString("3[a2[c]]") == "accaccacc" && decodeString("10[a]").size() == 10);
    RandomizedSet s; assert(s.insert(1) && !s.remove(2) && s.insert(2) && !s.insert(2) && s.remove(1) && s.getRandom() == 2 && s.remove(2) && s.insert(1));
    LFUCache c(2); c.put(1,1); c.put(2,2); assert(c.get(1) == 1); c.put(3,3); assert(c.get(2) == -1 && c.get(3) == 3);
    c.put(4,4); assert(c.get(1) == -1 && c.get(3) == 3 && c.get(4) == 4);
    // LFU against a direct simulation
    mt19937 rng(3);
    for (int it = 0; it < 100; ++it) {
        int cap = rng() % 4; LFUCache l(cap); map<int, array<int,3>> sim; int clock = 0;   // key -> (freq, time, val)
        for (int op = 0; op < 100; ++op) {
            int k = rng() % 6; ++clock;
            if (rng() % 2) { int want = -1; if (sim.count(k)) { sim[k][0]++; sim[k][1] = clock; want = sim[k][2]; } assert(l.get(k) == want); }
            else { int v = rng() % 100; l.put(k, v); if (!cap) continue;
                if (sim.count(k)) { sim[k] = {sim[k][0] + 1, clock, v}; continue; }
                if ((int)sim.size() == cap) sim.erase(min_element(sim.begin(), sim.end(), [](auto& a, auto& b) { return a.second < b.second; }));
                sim[k] = {1, clock, v}; }
        }
    }
    puts("stacks, queues and design: all tests passed");
}
