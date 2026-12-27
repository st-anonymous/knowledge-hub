# Garbage collection

You do not need to recite GC algorithms. You need to pick a collector for a workload, read a GC log well enough to see the problem, and know which knob (or which code change) fixes it.

## The generational idea

Most objects die young. Young collections copy the few survivors out of Eden (cost proportional to live objects, not garbage), objects that survive several collections are promoted to the old generation, and the old generation is collected less often.

```mermaid
flowchart LR
  N[new Object] --> E[Eden]
  E -->|minor GC: copy survivors| S[Survivor spaces]
  S -->|age threshold reached| O[Old generation]
  O -->|mixed or full GC| X[Reclaimed]
```

Terms: **stop-the-world (STW) pause**, **throughput** (fraction of time not in GC), **footprint**, **concurrent** phases (run alongside the app), **safepoint** (where all threads stop for STW work).

## Collectors in current JDKs

| Collector | Flag | Pauses | Best for |
|---|---|---|---|
| Serial | `-XX:+UseSerialGC` | STW, single thread | Tiny heaps, CLI tools, small containers (1 CPU) |
| Parallel | `-XX:+UseParallelGC` | STW, many threads | Batch jobs: maximum throughput, pauses do not matter |
| **G1** (default; see note) | `-XX:+UseG1GC` | Mostly short, target `MaxGCPauseMillis` (200 ms default) | General services, heaps from 1 GB to tens of GB |
| **ZGC** (generational) | `-XX:+UseZGC` | Sub-millisecond, independent of heap size | Latency-sensitive services, large heaps (to many TB) |
| Shenandoah | `-XX:+UseShenandoahGC` | Sub-10 ms, concurrent compaction | Similar to ZGC; generational mode is a product feature in JDK 25 |

**Default collector:** before JDK 27, the JVM silently chose **Serial** on machines it did not consider server class (fewer than 2 CPUs or under about 2 GB of memory), which includes many small containers. From JDK 27, G1 is the default everywhere (JEP 523). On older versions, set the collector explicitly.

ZGC became generational in JDK 21 and generational is the only mode since JDK 24. Trade-off for low-pause collectors: some throughput and extra CPU and memory headroom (they need room to allocate while collecting).

## How G1 works in five lines

1. The heap is split into equal regions (1–32 MB); each is Eden, Survivor, Old or Humongous.
2. Young GCs evacuate Eden and Survivor regions (STW, parallel).
3. When old occupancy crosses the IHOP threshold, a **concurrent marking** cycle finds live data in old regions.
4. **Mixed GCs** then evacuate young regions plus the old regions with the most garbage (hence "garbage first"), within the pause target.
5. If evacuation cannot find space (**to-space exhausted**) or marking cannot keep up, G1 falls back to a **full GC**: long pause, the thing to avoid.

**Humongous objects** (at least half a region) go straight into contiguous old regions; many short-lived big arrays (large JSON buffers) cause fragmentation and premature full GCs. Fix with bigger regions (`-XX:G1HeapRegionSize`) or by streaming instead of buffering.

## Reading the symptoms

| Symptom | Likely cause | Fix |
|---|---|---|
| Frequent young GCs, short pauses | High allocation rate | Reduce allocation (profile with JFR), larger young gen |
| Long young GC pauses | Many survivors to copy (large caches being built, big live set in young) | Check promotion, reduce live young data, more GC threads |
| Old gen grows after every GC until full GC | Leak or a cache without a bound | Heap dump and dominator tree |
| Full GC with "to-space exhausted" | Heap too small or promotion spikes | More heap, earlier marking (lower IHOP), fix allocation bursts |
| Long pauses at safepoints, not in GC | Time-to-safepoint: a long counted loop, or a huge array copy | `-Xlog:safepoint`, JDK version upgrade |
| `GC overhead limit exceeded` | Spending >98% of time in GC for little gain | Heap too small for live set, or a leak |

## Tuning order

1. **Set the heap size** (`-Xms` = `-Xmx` in servers to avoid resizing; or `MaxRAMPercentage` in containers).
2. **Choose the collector** for the goal (latency → ZGC; general → G1; batch → Parallel).
3. **Set one goal** (G1: `MaxGCPauseMillis`) and let ergonomics work. Avoid copying dozens of flags from a blog.
4. **Reduce allocation and live set in code**: most real wins come from here (avoid boxing in hot paths, stream large payloads, bound caches, reuse buffers in I/O code only).

## References and GC

| Reference | Cleared when | Use |
|---|---|---|
| Strong | Never while reachable | Normal |
| Soft | Under memory pressure | Memory-sensitive caches (unpredictable: prefer a bounded cache like Caffeine) |
| Weak | Next GC if only weakly reachable | `WeakHashMap` metadata keyed by objects, canonicalising maps |
| Phantom | After finalisation, for cleanup | `Cleaner` instead of `finalize()` (finalisation is deprecated for removal) |

Hands-on commands for GC logs, JFR and heap dumps are in [Profiling and diagnosis](#java-profiling-page).

## Quick check

:::q[mid] G1 or ZGC for a payments API with a 16 GB heap and a 50 ms p99 SLO?
G1 with a pause target can meet 50 ms most of the time but mixed or full collections can spike. ZGC keeps pauses under a millisecond regardless of heap size, at a few percent of throughput and some extra memory. For a strict latency SLO, ZGC; verify with a load test and GC logs.
:::

:::q[mid] Why is calling System.gc() a bad idea?
It requests a full GC (STW on most collectors) at an arbitrary time, defeating the collector's heuristics. Some libraries call it (RMI, direct buffer cleanup); `-XX:+DisableExplicitGC` or `-XX:+ExplicitGCInvokesConcurrent` protects you.
:::

:::q[senior] After a release, GC CPU doubled and p99 latency rose, with no leak. How do you find the change?
Compare allocation profiles before and after with JFR (allocation by stack trace) or async-profiler in allocation mode. Typical culprits: a new logging statement building strings in a hot path, boxing in a stream pipeline, a library upgrade that copies buffers, a cache that now stores larger objects, or a JSON serializer creating intermediate trees. Fix the code; tuning GC hides it.
:::

:::q[senior] How does a low-pause collector move objects while the application runs?
It marks and relocates concurrently, and uses **load barriers** (ZGC) or similar read/write barriers (Shenandoah): when the application loads a reference to an object that has been moved, the barrier fixes the reference to the new location (and may relocate the object itself). Coloured pointers (metadata bits in references) tell the barrier whether the reference is good. The cost is a small overhead on every reference load.
:::
