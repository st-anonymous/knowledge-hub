# Changelog

## 2026-12-16
- Initial hub: 12-week plan, system design, components, DSA, Java, Spring and AI tracks, revision sheets, mocks and question drill. All pages marked reviewed.

## 2026-12-18
- Study plan: Java moves to weeks 1 to 3 (collections and concurrency, language core and modern Java in week 1; JVM and GC in week 3) so it comes before the LLD case studies, which are written in Java. Playbook and fundamentals move to week 2 with the LLD principles. LLD case studies run weeks 3 to 5. DSA order unchanged.
- Progress sync: a Sync page in the header keeps reviewed marks and drill history in a private GitHub Gist, so they follow you across devices. Merges per item by last change; no backend needed.

## 2026-12-25
- Renamed the site to "Knowledge Hub" (browser tab, header and home page) and added a logo, also used as the tab icon and phone home screen icon.

## 2026-12-28
- Java: 13 new pages. Core: objects and dispatch, strings/numbers/dates, generics in depth, lambdas and streams, exceptions and I/O, reflection and proxies. Internals: collections framework, profiling and incident diagnosis. Concurrency: locks and synchronizers, atomics and lock-free code, virtual threads with scoped values and structured concurrency. Practice: question bank and official references with a reading order.
- Java: all seven existing pages reviewed. They target Java 25, the current LTS, and link to the new pages.
- Java and Spring revision sheet covers the new pages. Study plan weeks 2 and 3 list some of them as optional reading.
- New tested code: `LanguageDemo`, `CollectionsStreamsDemo`, `ConcurrencyToolsDemo`, `StructuredDemo` (uses preview features) and `StringJoinBenchmark` (JMH).
- DSA: six new pages: array techniques, sorting algorithms, stacks/queues and data structure design, advanced graphs (SCC, bridges, Euler paths, matching, flow), string algorithms and range queries (Fenwick, segment tree, sparse table).
- DSA: existing pages extended. Trees: rebuild from traversals, BST insert and delete, Morris, binary lifting, rerooting. Heaps: heap from scratch. Graphs: bidirectional BFS. Shortest paths: A*. Union-find: Prim. DP: regex matching, game, probability and deque-optimised DP. Bits and math: extended Euclid, matrix power, meet in the middle, shuffling, convex hull. String tools moved from the tries page to string algorithms.
- DSA revision: the pattern sheet covers every page, and a new templates and traps sheet has one short C++ template per pattern. Study plan weeks 2, 3, 5, 6 and 9 list the new pages as optional reading.
- New tested code: `arrays`, `sorting`, `stackqueue`, `ranges`, `strings`, `graphs2` and `templates` in `code/dsa`.
