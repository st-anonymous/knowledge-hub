#include <bits/stdc++.h>
using namespace std;

struct ListNode { int val; ListNode* next = nullptr; ListNode(int v) : val(v) {} };
ListNode* make(const vector<int>& v) { ListNode d(0), *t = &d; for (int x : v) { t->next = new ListNode(x); t = t->next; } return d.next; }
vector<int> toVec(ListNode* h) { vector<int> v; for (; h; h = h->next) v.push_back(h->val); return v; }
void freeList(ListNode* h) { while (h) { ListNode* n = h->next; delete h; h = n; } }

// ==== reverse
// LC 206 iterative and LC 25 reverse in groups of k. A dummy head removes edge cases at the front.
ListNode* reverse(ListNode* h) {
    ListNode* prev = nullptr;
    while (h) { ListNode* nx = h->next; h->next = prev; prev = h; h = nx; }
    return prev;
}
ListNode* reverseKGroup(ListNode* head, int k) {
    ListNode dummy(0); dummy.next = head; ListNode* groupPrev = &dummy;
    while (true) {
        ListNode* kth = groupPrev;
        for (int i = 0; i < k && kth; ++i) kth = kth->next;
        if (!kth) break;                                        // fewer than k left: keep as is
        ListNode *groupNext = kth->next, *prev = groupNext, *cur = groupPrev->next;
        while (cur != groupNext) { ListNode* nx = cur->next; cur->next = prev; prev = cur; cur = nx; }
        ListNode* oldFirst = groupPrev->next;
        groupPrev->next = kth; groupPrev = oldFirst;
    }
    return dummy.next;
}
// ==== fast-slow
// Floyd: detect a cycle and find its start (LC 142); middle node (LC 876).
ListNode* cycleStart(ListNode* h) {
    ListNode *slow = h, *fast = h;
    while (fast && fast->next) {
        slow = slow->next; fast = fast->next->next;
        if (slow == fast) {                                     // distance head→start == meeting→start (mod cycle)
            for (slow = h; slow != fast; slow = slow->next, fast = fast->next) {}
            return slow;
        }
    }
    return nullptr;
}
ListNode* middle(ListNode* h) { ListNode *s = h, *f = h; while (f && f->next) { s = s->next; f = f->next->next; } return s; }
// ==== merge-sort
// LC 148: sort a list in O(n log n) with merge sort (split with fast/slow, merge with a dummy).
ListNode* mergeTwo(ListNode* a, ListNode* b) {
    ListNode d(0), *t = &d;
    while (a && b) { if (a->val <= b->val) { t->next = a; a = a->next; } else { t->next = b; b = b->next; } t = t->next; }
    t->next = a ? a : b;
    return d.next;
}
ListNode* sortList(ListNode* h) {
    if (!h || !h->next) return h;
    ListNode *slow = h, *fast = h->next;
    while (fast && fast->next) { slow = slow->next; fast = fast->next->next; }
    ListNode* right = slow->next; slow->next = nullptr;
    return mergeTwo(sortList(h), sortList(right));
}
// ==== reorder
// LC 143: L0→Ln→L1→Ln-1… = find middle, reverse second half, interleave.
void reorderList(ListNode* h) {
    if (!h || !h->next) return;
    ListNode *s = h, *f = h;
    while (f->next && f->next->next) { s = s->next; f = f->next->next; }
    ListNode* second = reverse(s->next); s->next = nullptr;
    for (ListNode* first = h; second; ) {
        ListNode *n1 = first->next, *n2 = second->next;
        first->next = second; second->next = n1; first = n1; second = n2;
    }
}
// ==== end

int main() {
    ListNode* l = make({1,2,3,4,5}); l = reverse(l); assert((toVec(l) == vector<int>{5,4,3,2,1})); freeList(l);
    l = reverseKGroup(make({1,2,3,4,5}), 2); assert((toVec(l) == vector<int>{2,1,4,3,5})); freeList(l);
    l = reverseKGroup(make({1,2,3,4,5}), 3); assert((toVec(l) == vector<int>{3,2,1,4,5})); freeList(l);
    l = make({3,2,0,-4}); ListNode* tail = l; while (tail->next) tail = tail->next; tail->next = l->next;
    assert(cycleStart(l) == l->next); tail->next = nullptr; freeList(l);
    l = make({1,2}); assert(cycleStart(l) == nullptr); assert(middle(l)->val == 2); freeList(l);
    l = make({1,2,3,4,5}); assert(middle(l)->val == 3); freeList(l);
    l = sortList(make({4,2,1,3,-1,5,0})); assert((toVec(l) == vector<int>{-1,0,1,2,3,4,5})); freeList(l);
    l = make({1,2,3,4,5}); reorderList(l); assert((toVec(l) == vector<int>{1,5,2,4,3})); freeList(l);
    l = make({1,2,3,4}); reorderList(l); assert((toVec(l) == vector<int>{1,4,2,3})); freeList(l);
    puts("linked lists: all tests passed");
}
