# Java question bank

Short, mixed questions to run through before an interview, in the order an interviewer tends to go deeper. Say each answer out loud before you open it. Each group links to the page with the full explanation.

## Language

More in [language core](#java-core-page), [objects and dispatch](#java-oop-page), [generics](#java-generics-page) and [values](#java-values-page).

:::q[mid] What is the difference between final, finally and finalize?
`final` stops a variable from being reassigned, a method from being overridden or a class from being extended. `finally` is the block that runs after `try` whether it succeeded or not. `finalize()` was a hook called before collection; it is deprecated for removal because it is unpredictable and slow. Use try-with-resources, or `Cleaner` as a safety net.
:::

:::q[mid] Does `final` make an object immutable?
No. It makes the **reference** constant. A `final List` can still be added to. Immutability needs private final fields, no mutators, and defensive copies of mutable components.
:::

:::q[mid] Can two unequal objects have the same hash code? Can equal objects have different ones?
The first is allowed and normal: there are only 2³² hash codes. The second breaks the contract, and hash collections will fail to find the object.
:::

:::q[mid] What does `static` mean on a nested class?
The nested class has no reference to an instance of the outer class. It can be created without one and does not keep one alive. Make nested classes static unless they need the outer instance's state.
:::

:::q[senior] What makes a good public API in Java?
Small interfaces, immutable inputs and outputs, and the narrowest access possible. Accept general types (`Collection`), return specific and unmodifiable ones, and never return null for a collection. Prefer static factories with names to overloaded constructors, use `Optional` only for return values, and document thread safety and nullness. Anything public is hard to remove later, so start with less.
:::

## Collections and streams

More in [collections](#java-collections-page), [HashMap](#java-hashmap) and [streams](#java-streams-page).

:::q[mid] How would you find the second-highest distinct salary?
`salaries.stream().distinct().sorted(Comparator.reverseOrder()).skip(1).findFirst()` returns an `Optional`, which handles the case with fewer than two values. It is O(n log n). In one pass, track the largest and second-largest values. Ask about duplicates and about ties between people first.
:::

:::q[mid] How do you count word frequency and take the top 3?
Group with `groupingBy(w -> w, counting())`, stream the entry set, sort by value descending and then by key so ties are stable, and `limit(3)`. For a huge number of distinct words, keep a min-heap of size 3 instead of sorting everything.
:::

:::q[mid] What is the difference between fail-fast and weakly consistent iterators?
Fail-fast iterators (`ArrayList`, `HashMap`) throw `ConcurrentModificationException` when they notice a structural change, on a best-effort basis. Weakly consistent ones (`ConcurrentHashMap`) never throw and may or may not show changes made during iteration. `CopyOnWriteArrayList` iterates over a fixed snapshot.
:::

:::q[senior] Design a thread-safe LRU cache in Java. What do you say first?
Clarify size limit, expiry, and read-to-write ratio. The simple version is a `LinkedHashMap` in access order with `removeEldestEntry`, behind a lock. Reads need the exclusive lock, because `get` changes the order. When the lock becomes hot, stripe it into segments, or use Caffeine, which records accesses in buffers and applies them in batches. The full design is in [LRU cache](#lld-lru).
:::

## Concurrency

More in [memory model](#java-jmm), [locks](#java-locks-page), [atomics](#java-atomics-page), [executors](#java-executors-page) and [virtual threads](#java-virtual-page).

:::q[mid] sleep() or wait()?
`Thread.sleep` pauses the current thread and **keeps** any locks it holds. `Object.wait` must be called while holding the monitor, **releases** it, and waits to be notified. Both respond to interruption.
:::

:::q[mid] Runnable or Callable? execute or submit?
`Callable` returns a value and may throw checked exceptions; `Runnable` does neither. `execute` lets an uncaught exception reach the thread's handler, so it gets logged. `submit` stores the exception in the `Future`, so if nobody calls `get()`, the failure is silent.
:::

:::q[mid] How do you stop a thread?
Ask it to stop: interrupt it, or set a volatile flag that it checks. The task must respond by checking `isInterrupted()` and letting `InterruptedException` end its loop. `Thread.stop()` was unsafe, because it released locks with data half updated, and it no longer works.
:::

:::q[senior] Print odd and even numbers alternately with two threads. What is being tested?
Coordination through a shared condition: one lock, a `while` loop on "is it my turn", and a signal after each print. Two semaphores that hand a permit back and forth are shorter. Mention that the threads run strictly one after the other, so this is a synchronisation exercise and gains no speed.
:::

:::q[senior] How do you debug a race condition that appears once a week in production?
Reason first: list the shared mutable state and look for compound actions without a common lock, or reads without a happens-before edge. Reproduce it under stress with a start gate, many iterations and more threads than cores, or jcstress for small pieces. Add an invariant check or metric at the suspicious point in production. Then remove the shared state if you can, instead of adding a lock.
:::

## JVM and performance

More in [JVM](#java-jvm-page), [garbage collection](#java-gc-page) and [profiling](#java-profiling-page).

:::q[mid] What goes on the stack and what goes on the heap?
Each thread's stack holds frames with local primitives and references. Objects live on the heap, and so do static fields and instance fields. After escape analysis, the JIT may keep an object's fields in registers and never allocate it.
:::

:::q[mid] NoClassDefFoundError or ClassNotFoundException?
`ClassNotFoundException` is a checked exception thrown when code asks for a class by name (`Class.forName`) and it is missing. `NoClassDefFoundError` means that a class present at compile time cannot be loaded at runtime. It is usually a missing or conflicting dependency, or a static initialiser that failed earlier, so look further up the log for `ExceptionInInitializerError`.
:::

:::q[mid] What is a NoSuchMethodError and how do you fix it?
The class was found, but in a different version from the one your code was compiled against. It means a dependency conflict. Run `mvn dependency:tree` or `gradle dependencyInsight`, find the two versions, and pin one, preferably through a BOM.
:::

:::q[senior] How do you choose heap size for a service in a container?
Measure the live set: heap used after a full GC under real load. Give G1 around two to three times that. Leave room outside the heap for metaspace, threads, code cache and direct buffers, so the heap is about 70 to 75% of the limit. Set the memory request equal to the limit, then confirm with a load test and GC logs.
:::

:::q[senior] Your service needs to start in under a second. What are the options?
First measure where the time goes, since it is often the application: scanning, connection setup, eager beans. Then use class data sharing or the AOT cache (JDK 24 onwards), which keep the normal JVM. A GraalVM native image starts in tens of milliseconds, but needs longer builds, reflection configuration, and usually gives lower peak throughput. Restoring from a checkpoint (CRaC) is a further option if secrets and connections are handled.
:::

## Versions

More in [Modern Java](#java-modern-page).

:::q[mid] Which Java version should a new service use?
The latest LTS that your framework supports: Java 25 (September 2025). Releases come every six months, and an LTS every two years, with Java 29 planned for September 2027. The current feature release is 27, which gets updates only until 28 arrives, so it suits teams that upgrade twice a year.
:::

:::q[senior] Which three features since Java 8 changed how you write code?
Pick ones you have used. A strong set: records with sealed types and pattern matching (data modelling without boilerplate, with exhaustive checks), virtual threads (simple blocking code that scales), and `var`, text blocks and switch expressions for readability. For operations: G1 as the default, generational ZGC and container awareness. For each one, name a problem it solved for you.
:::
