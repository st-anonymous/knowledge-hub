# Changelog

## 2026-12-16
- Initial hub: 12-week plan, system design, components, DSA, Java, Spring and AI tracks, revision sheets, mocks and question drill. All pages marked reviewed.

## 2026-12-18
- Study plan: Java moves to weeks 1 to 3 (collections and concurrency, language core and modern Java in week 1; JVM and GC in week 3) so it comes before the LLD case studies, which are written in Java. Playbook and fundamentals move to week 2 with the LLD principles. LLD case studies run weeks 3 to 5. DSA order unchanged.
- Progress sync: a Sync page in the header keeps reviewed marks and drill history in a private GitHub Gist, so they follow you across devices. Merges per item by last change; no backend needed.

## 2026-12-25
- Renamed the site to "Knowledge Hub" (browser tab, header and home page) and added a logo, also used as the tab icon and phone home screen icon.

## 2026-12-27
- Redis core page: new Lua scripting section (EVAL and EVALSHA, error handling, no rollback, blocking, cluster keys, Functions, Spring usage) and one interview question.

## 2026-12-28
- Java: 13 new pages. Core: objects and dispatch, strings/numbers/dates, generics in depth, lambdas and streams, exceptions and I/O, reflection and proxies. Internals: collections framework, profiling and incident diagnosis. Concurrency: locks and synchronizers, atomics and lock-free code, virtual threads with scoped values and structured concurrency. Practice: question bank and official references with a reading order.
- Java: all seven existing pages reviewed. They target Java 25, the current LTS, and link to the new pages.
- Java and Spring revision sheet covers the new pages. Study plan weeks 2 and 3 list some of them as optional reading.
- New tested code: `LanguageDemo`, `CollectionsStreamsDemo`, `ConcurrencyToolsDemo`, `StructuredDemo` (uses preview features) and `StringJoinBenchmark` (JMH).
- Java memory model: what changes when a write sits inside, before or after a `synchronized` block (atomicity, visibility, reordering), with a quick check question.

## 2027-01-02
- AI: two new pages, LangChain and LangGraph, and Model Context Protocol (2026-07-28 spec), with 12 interview questions and tested code (`langgraph_demo.py`, `mcp_demo.py`).
- Redis patterns: Redis in AI applications (semantic cache, vector search, agent state, token budgets) and one question.
- AI revision sheet, week 11 and the agents page link to the new pages.
