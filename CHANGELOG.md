# Changelog

## 2026-12-16
- Initial hub: 12-week plan, system design, components, DSA, Java, Spring and AI tracks, revision sheets, mocks and question drill. All pages marked reviewed.

## 2026-12-18
- Study plan: Java moves to weeks 1 to 3 (collections and concurrency, language core and modern Java in week 1; JVM and GC in week 3) so it comes before the LLD case studies, which are written in Java. Playbook and fundamentals move to week 2 with the LLD principles. LLD case studies run weeks 3 to 5. DSA order unchanged.
- Progress sync: a Sync page in the header keeps reviewed marks and drill history in a private GitHub Gist, so they follow you across devices. Merges per item by last change; no backend needed.

## 2026-12-25
- Renamed the site to "Knowledge Hub" (browser tab, header and home page) and added a logo, also used as the tab icon and phone home screen icon.

## 2026-12-27
- Java: 13 new pages. Core: objects and dispatch, strings/numbers/dates, generics in depth, lambdas and streams, exceptions and I/O, reflection and proxies. Internals: collections framework, profiling and incident diagnosis. Concurrency: locks and synchronizers, atomics and lock-free code, virtual threads with scoped values and structured concurrency. Practice: question bank and official references with a reading order.
- Java: all seven existing pages reviewed. Added Java 26 and 27 (G1 the default collector everywhere, compact object headers on by default, structured concurrency still a preview) and links to the new pages.
- Java and Spring revision sheet covers the new pages. Study plan weeks 2 and 3 list some of them as optional reading.
- New tested code: `LanguageDemo`, `CollectionsStreamsDemo`, `ConcurrencyToolsDemo` (Java 21), `StructuredDemo` (JDK 25 preview) and `StringJoinBenchmark` (JMH).
