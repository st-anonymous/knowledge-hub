# Official Java references

Where to look things up, and in what order to read. Primary sources come first, because blog posts age badly: defaults and previews change between releases. Links point to Java 25, the current LTS.

## Learn a topic

| Source | Use it for |
|---|---|
| [dev.java](https://dev.java/learn/api/) | Tutorials kept up to date by Oracle's Java team |
| [Collections and streams](https://dev.java/learn/api/collections-and-streams/) | Collections, streams, gatherers |
| [Generics](https://dev.java/learn/generics/) | Generics from first use to erasure |
| [Virtual threads](https://dev.java/learn/api/virtual-threads/) | Short practical introduction |
| [Core Libraries guide](https://docs.oracle.com/en/java/javase/25/core/index.html) | Concurrency, NIO, serialization filtering, process API |

## Check a fact

| Source | Use it for |
|---|---|
| [All JDK 25 guides](https://docs.oracle.com/en/java/javase/25/books.html) | Starting point for every official guide |
| [Java Language Specification, SE 25](https://docs.oracle.com/javase/specs/jls/se25/html/) | What the language guarantees. Chapter 17 is the memory model |
| [Language updates](https://docs.oracle.com/en/java/javase/25/language/index.html) | Records, sealed types and pattern matching, with the release that added each |
| [Migration guide](https://docs.oracle.com/en/java/javase/25/migrate/index.html) | What breaks when you upgrade |
| [Support roadmap](https://oracle.com/java/technologies/java-se-support-roadmap.html) | LTS releases and dates |

## Run and debug

| Source | Use it for |
|---|---|
| [GC tuning guide](https://docs.oracle.com/en/java/javase/25/gctuning/index.html) | Collectors, ergonomics, which flags matter |
| [JVM guide](https://docs.oracle.com/en/java/javase/25/vm/index.html) | Class data sharing, compiler, native memory |
| [Troubleshooting guide](https://docs.oracle.com/en/java/javase/25/troubleshoot/index.html) | Leaks, crashes, hangs, step by step |
| [Flight Recorder API](https://docs.oracle.com/en/java/javase/25/jfapi/index.html) | Writing your own events |
| [Security guide](https://docs.oracle.com/en/java/javase/25/security/index.html) | TLS, crypto, serialization risks |
| [JMH](https://github.com/openjdk/jmh) | Microbenchmarks. Read its samples in order |
| [jcstress](https://github.com/openjdk/jcstress/) | Testing memory-model assumptions |

## Follow what changes

| Source | Use it for |
|---|---|
| [Java 25 release post](https://blogs.oracle.com/java/post/the-arrival-of-java-25) | One paragraph per feature |
| [JDK 25 migration guide](https://docs.oracle.com/en/java/javase/25/migrate/index.html) | Changes since the last LTS |
| [JEP 505: structured concurrency](https://openjdk.org/jeps/505) | An example of a JEP. The "Motivation" section explains the design trade-off, which is what interviews ask about |

## Books that are still worth it

- **Effective Java**, 3rd edition (Joshua Bloch): the source of many interview questions. Covers up to Java 9, so add records and sealed types yourself.
- **Java Concurrency in Practice** (Brian Goetz and others): from the Java 6 era, but the reasoning about shared state is unchanged. Combine it with the [virtual threads](#java-virtual-page) page.

## A reading order

1. [Language core](#java-core-page), [objects and dispatch](#java-oop-page), [values](#java-values-page).
2. [Collections](#java-collections-page), [HashMap](#java-hashmap), [streams](#java-streams-page).
3. [Memory model](#java-jmm), [locks](#java-locks-page), [atomics](#java-atomics-page), [executors](#java-executors-page), [virtual threads](#java-virtual-page).
4. [JVM](#java-jvm-page), [garbage collection](#java-gc-page), [profiling](#java-profiling-page).
5. [Generics](#java-generics-page), [exceptions and I/O](#java-io-page), [reflection](#java-reflection-page), [Modern Java](#java-modern-page).
6. [Question bank](#java-questions-page), out loud.

:::tip How to use a JEP in an interview
Knowing a feature's number impresses nobody. Knowing what problem it removes does: "JEP 491 means `synchronized` no longer pins virtual threads, so from JDK 24 we stopped rewriting our locks."
:::
