# Linked lists

Linked list problems test pointer discipline rather than algorithms. Three moves cover almost all of them: a **dummy head**, **fast and slow pointers**, and **in-place reversal**. A senior answer also names the trade-off with arrays (cache misses, no random access) and where lists actually appear in production code: LRU caches, Java's `LinkedHashMap`, free lists, the Linux kernel's intrusive lists.

:::tip Recognise it
"In place, O(1) extra space" on a list, anything about the middle, a cycle or the k-th from the end, reversing a part, or merging sorted lists. For "merge k sorted lists" add a [heap](#dsa-heaps-topk).
:::

## The three moves

| Move | Use it for |
|---|---|
| Dummy head (`ListNode d(0)`) | Any operation that can change the head: delete, merge, partition, reverse in groups |
| Fast/slow pointers | Middle, cycle detection and start, k-th from end (give fast a k-step head start), palindrome check |
| Iterative reversal (`prev`, `cur`, `next`) | Reverse all, reverse a range (LC 92), reverse in groups (LC 25), palindrome, reorder |

:::warn Pitfalls
Lose a pointer before you save `next` and the rest of the list is gone. Draw three boxes and walk the loop once before you code. In C++ say who frees removed nodes; in Java the GC does, but mention it.
:::

## Reverse, and reverse in groups of k (LC 206, 25)

```cpp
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
```

## Fast and slow pointers (LC 142, 876)

```cpp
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
```

Why the cycle start works: if the tail before the cycle has length a and they meet b steps into the cycle of length c, then slow walked a + b and fast 2(a + b), so a + b is a multiple of c. Walking a more steps from the meeting point lands on the start, which is exactly where a pointer from the head arrives after a steps.

## Sort a list with merge sort (LC 148)

```cpp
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
```

Merge sort is the natural sort for lists: no random access needed, stable, and the merge is O(1) extra space. The recursion uses O(log n) stack; the bottom-up version (merge runs of 1, 2, 4…) is truly O(1) space if the interviewer pushes.

## Reorder list (LC 143)

```cpp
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
```

This one combines all three moves, which is why it is popular: find the middle, reverse the second half, interleave. Palindrome list (LC 234) is the same skeleton with a compare instead of an interleave.

## Questions

:::q[mid] How do you find the k-th node from the end in one pass?
Move a fast pointer k steps ahead, then move both until fast reaches the end. Slow is at the k-th from the end. Use a dummy head when the task is to delete that node, so removing the real head needs no special case.
:::

:::q[mid] How do you check if a list is a palindrome in O(1) extra space?
Find the middle with fast/slow, reverse the second half, compare the two halves, then reverse the second half back to restore the input. Mention the restore: mutating a caller's data silently is a code-review issue.
:::

:::q[senior] Two lists intersect at some node. Find it without extra space.
Walk two pointers; when one reaches the end, send it to the other list's head. Both travel lenA + lenB and meet at the intersection, or both reach null together if there is none. Works with different lengths without computing them.
:::

:::q[senior] Why does an LRU cache use a doubly linked list plus a hash map, not just a list?
The map gives O(1) lookup of the node, and the doubly linked list gives O(1) unlink and move-to-front because each node knows its predecessor. A singly linked list would need O(n) to find the predecessor. See the [LRU design](#lld-lru).
:::

:::q[mid] Copy a list with random pointers (LC 138). Options?
A hash map from old node to new node in two passes, O(n) space. Or interleave copies after each original node, set random pointers via `orig->random->next`, then split, which is O(1) extra space.
:::

## Practice set

LC 206, 92, 25, 21, 23 (k-way merge with heap), 141, 142, 876, 19, 160, 234, 143, 148, 138, 2 (add two numbers), 86 (partition), 61 (rotate), 146 (LRU).
