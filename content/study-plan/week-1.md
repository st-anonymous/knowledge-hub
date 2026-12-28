# Week 1: 21 to 27 Dec

**Goal for the week:** get Java to the level where you can explain what happens inside a `HashMap.put`, why a write in one thread is visible in another, and how a thread pool behaves under load. Java comes first because every LLD answer from week 3 onwards is written in it. Alongside, get two DSA patterns to the point where medium problems take under 25 minutes.

Budget: about 15 hours (roughly 1.5 hours on weekdays, 4 hours on each weekend day). Use "Mark as reviewed" on each page when done; the sidebar tracks it.

## Java: collections and concurrency internals (about 5 hours)

1. [HashMap and ConcurrentHashMap](#java-hashmap): be able to draw the table, walk through `put` and resize, and explain how CHM avoids a global lock.
2. [Memory model and threads](#java-jmm): happens-before is the vocabulary for every concurrency answer after this, including every LLD case study. Practise explaining double-checked locking in two minutes.
3. [Executors, CompletableFuture, virtual threads](#java-executors-page): pool sizing, queue choice, rejection policies, and when virtual threads do and do not help.

:::tip How to study internals
After each page, close it and answer its "Quick check" questions out loud. Internals questions are judged on clear mechanism, so rehearse the explanation, not just the facts.
:::

## Java: language core and modern Java (about 3 hours)

1. [Language core](#java-core-page): equals and hashCode, immutability, generics and erasure, exceptions, streams.
2. [Modern Java (17 to 25)](#java-modern-page): records, sealed types, pattern matching. You will use records and sealed hierarchies in the LLD case studies, so write a small example of each now.

## DSA in C++ (about 7 hours)

1. [Pattern recognition and the senior approach](#dsa-recognition): read once, then keep the signals table open while practising.
2. [C++ interview toolkit](#dsa-cpp): skim; fix your template file with the hash and comparator snippets.
3. [Hashing and prefix sums](#dsa-hashing): solve 8 from the practice list, including 1074 and 862.
4. [Two pointers and sliding window](#dsa-window): solve 8 from the practice list, including 76, 239 and 992.

Rules: 25 minutes to an approach before looking at a hint. Log every bug in a mistakes list. Re-solve anything you needed help with on Saturday.

## Self-check

Without notes, five minutes each, out loud:

- Walk through `HashMap.put` when the bin already holds 8 entries and the table has 64 buckets.
- Why can a non-volatile `boolean running` flag make a thread loop forever?
- A fixed pool of 10 threads with an unbounded queue gets 10,000 slow tasks. What goes wrong, and what do you configure instead?
- Why is a mutable HashMap key a bug? Why can't you write `new T[]`?
- When do you reach for a prefix-sum hash map instead of a sliding window?

## Coming next week

The design track starts: the interview playbook, distributed-systems fundamentals and the LLD principles (patterns and concurrency, which build directly on this week's memory model). DSA moves to binary search on the answer and monotonic stacks.
