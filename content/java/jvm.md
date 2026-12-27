# JVM: memory, class loading and JIT

Senior Java interviews ask about the JVM mostly through incidents: "the pod was OOMKilled but heap was only 60% used", "latency is bad for the first minute after deploy", "we have a memory leak". Know the memory areas, how code gets fast, and which tool answers which question.

## Runtime memory areas

```mermaid
flowchart TB
  subgraph Process[JVM process memory]
    subgraph Heap[Heap: -Xmx]
      Y[Young: Eden + Survivors]
      O[Old generation]
    end
    MS[Metaspace: class metadata]
    CC[Code cache: JIT-compiled code]
    TS[Thread stacks: -Xss per thread]
    DM[Direct buffers and other native memory]
  end
```

| Area | Holds | Error when full |
|---|---|---|
| Heap | Objects and arrays | `OutOfMemoryError: Java heap space` / `GC overhead limit exceeded` |
| Metaspace | Class metadata (native memory, grows by default) | `OutOfMemoryError: Metaspace` (class loader leaks, dynamic proxies) |
| Thread stacks | Frames, locals, per platform thread (about 512 KB to 1 MB) | `StackOverflowError` (deep recursion); `unable to create native thread` |
| Direct memory | `ByteBuffer.allocateDirect`, Netty buffers | `OutOfMemoryError: Direct buffer memory` |
| Code cache | JIT output | JIT stops compiling (warning), performance collapses |

:::warn Container memory is more than the heap
Pod limit 2 GiB with `-Xmx2g` will be OOMKilled: metaspace, thread stacks, code cache, GC structures and direct buffers sit outside the heap. Use `-XX:MaxRAMPercentage=70` (container-aware sizing is on by default) and check `-XX:NativeMemoryTracking=summary` with `jcmd <pid> VM.native_memory`.
:::

## Object layout (why small objects cost more than you think)

- Header: mark word (8 bytes: hash, lock bits, GC age) + class pointer (4 bytes compressed). Total 12 bytes, padded to 8-byte alignment.
- `new Integer(1)` ≈ 16 bytes vs 4 for an `int`. A `HashMap` entry is ~32 bytes plus key and value objects.
- **Compressed oops**: 32-bit references for heaps under ~32 GB. Crossing 32 GB makes every reference 8 bytes, so a 33 GB heap can hold less than a 31 GB heap.
- **Compact object headers** (JEP 519; opt-in in JDK 25 with `-XX:+UseCompactObjectHeaders`, on by default from JDK 27) shrink the header to 8 bytes: 10–20% less heap for object-heavy apps.

## Class loading

Loading → linking (verify, prepare, resolve) → initialization (static initialisers run once, thread-safely: the basis of the holder idiom in [memory model](#java-jmm)).

- **Parent delegation:** application loader → platform loader → bootstrap. Prevents user code from replacing `java.lang.String`.
- **Leaks:** an app server or hot-reload framework keeps creating class loaders; a single static reference from a long-lived class (thread local, JDBC driver registration, a cache) pins the old loader and all its classes → Metaspace OOM.

## From bytecode to fast code

```mermaid
flowchart LR
  BC[Bytecode] --> I[Interpreter: profile]
  I -->|hot| C1[C1: quick compile with profiling]
  C1 -->|very hot| C2[C2: optimising compile]
  C2 -->|assumption broken| D[Deoptimise back to interpreter]
```

Tiered compilation makes code fast after warm-up. C2 optimisations worth naming:
- **Inlining** (the mother of all optimisations; small, hot, monomorphic call sites).
- **Escape analysis**: an object that never escapes the method can be scalar-replaced (no allocation) and its locks elided.
- **Speculative optimisations** based on profiles (a call site that has only seen one implementation becomes a direct call), undone by deoptimisation if a new class appears.

**Warm-up problems** (slow first requests after deploy): use readiness probes that wait for warm-up traffic, **CDS / AppCDS** to start faster, and JDK 24–25's **AOT cache** (Project Leyden, JEP 483/514/515) that stores loaded classes and method profiles from a training run (from JDK 26 it works with any collector, including ZGC). GraalVM native image removes warm-up entirely at the cost of peak throughput and reflection configuration.

## Diagnosing problems: which tool answers what

| Question | Tool |
|---|---|
| What are threads doing (deadlock, stuck pool)? | `jcmd <pid> Thread.print` (or `jstack`), several dumps 5 s apart |
| What fills the heap? | `jcmd <pid> GC.heap_dump file.hprof` → Eclipse MAT: dominator tree, leak suspects |
| Allocation and CPU hot spots in production? | **Java Flight Recorder**: `jcmd <pid> JFR.start duration=60s filename=rec.jfr`; view in JDK Mission Control; or async-profiler flame graphs |
| GC behaviour? | `-Xlog:gc*:file=gc.log` and a GC log analyser |
| Class histogram quickly? | `jcmd <pid> GC.class_histogram` |
| Native memory? | Native Memory Tracking |

How to read what these tools give you: [Profiling, benchmarking and incidents](#java-profiling-page).

Always set `-XX:+HeapDumpOnOutOfMemoryError -XX:HeapDumpPath=...` in production (on a volume with space).

## Quick check

:::q[mid] What is a memory leak in a garbage-collected language?
Objects that are still reachable but will never be used again: unbounded caches or maps, listeners never removed, `ThreadLocal` values in pooled threads, static collections, class loader leaks. The GC cannot free reachable objects; heap usage after each full collection keeps rising. Find it with two heap dumps and a dominator tree comparison.
:::

:::q[mid] What is escape analysis and why does it matter for code style?
C2 proves an object does not escape a method (or thread) and then allocates its fields in registers or removes locks on it. It means short-lived small objects (iterators, records, lambdas in hot loops) are often free, so prefer clear code over manual object pooling; pooling usually makes GC worse.
:::

:::q[senior] A service is OOMKilled by Kubernetes every few days, but heap graphs look healthy. How do you investigate?
Heap is not the whole process. Enable Native Memory Tracking and compare over time: thread count growth (each platform thread has a stack), direct buffers (Netty, NIO), Metaspace growth (class loader leaks, dynamic proxies), glibc malloc arena fragmentation (set `MALLOC_ARENA_MAX=2` or use jemalloc). Leave 25–30% of the container limit for non-heap memory.
:::

:::q[senior] p99 latency is high for 2 minutes after every deploy. Options?
JIT warm-up and cold caches. Warm up before taking traffic (synthetic requests until compiled), slow-start in the load balancer, CDS/AOT cache to reduce class loading time, pre-populate caches and connection pools, and avoid deploying all instances at once. Measure with JFR compilation events.
:::
