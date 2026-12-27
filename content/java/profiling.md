# Profiling, benchmarking and incident diagnosis

[JVM](#java-jvm-page) lists which tool answers which question. This page is the practical part: the order to do things in, how to read what you get, and how to write a benchmark that does not lie.

## Start from the symptom

```mermaid
flowchart TD
  S[Service is slow or down] --> A{CPU high?}
  A -->|yes| B{GC threads or app threads?}
  B -->|GC| G["Heap after GC, allocation rate"]
  B -->|app| P["CPU profile: JFR or async-profiler"]
  A -->|no| C{Many threads waiting?}
  C -->|yes| T["Thread dumps: locks, pools, downstream calls"]
  C -->|no| D["Look outside: load balancer, network, CPU throttling"]
```

**Capture evidence before you restart.** A restart fixes the symptom and deletes the cause. Take three thread dumps, a JFR recording and, if memory is involved, a heap dump. If you have several instances, take one out of rotation and keep it.

## Command cheat sheet

| Goal | Command |
|---|---|
| List JVMs | `jcmd` |
| What can this JVM do? | `jcmd <pid> help` |
| Flags in effect | `jcmd <pid> VM.flags` |
| Thread dump with lock info | `jcmd <pid> Thread.print -l` |
| Dump including virtual threads | `jcmd <pid> Thread.dump_to_file -format=json threads.json` |
| Class histogram (live objects, forces a full GC) | `jcmd <pid> GC.class_histogram` |
| Heap dump | `jcmd <pid> GC.heap_dump /tmp/heap.hprof` |
| Start a recording | `jcmd <pid> JFR.start duration=60s filename=/tmp/rec.jfr settings=profile` |
| Read it in the terminal | `jfr summary rec.jfr`, `jfr view hot-methods rec.jfr` |
| GC log | `-Xlog:gc*:file=gc.log:time,uptime:filecount=5,filesize=20m` |

:::warn Heap dumps
A dump pauses the application while it is written, needs about as much disk as the live heap, and contains everything in memory: tokens, passwords, personal data. Take the instance out of rotation first, and treat the file as sensitive.
:::

## Reading a thread dump

Take three, about 5 seconds apart. A thread at the same line in all three is stuck, not busy.

| What you see | Likely cause |
|---|---|
| Many `BLOCKED` threads waiting for the same address | Lock contention. Find the thread that says `locked <that address>` |
| All HTTP workers in `getConnection` | Connection pool exhausted: slow queries, a leak, or remote calls inside a transaction |
| All workers in `SocketInputStream.read` or similar | A slow downstream and no timeout |
| Pool threads parked in `LinkedBlockingQueue.take` | Idle. This is healthy |
| `RUNNABLE` in `HashMap` or a regex in every dump | A real CPU hot spot, such as catastrophic backtracking |
| "Found one Java-level deadlock" at the end | The dump names both threads and locks |

`RUNNABLE` does not mean "using CPU": a thread blocked in a native socket read is also shown as `RUNNABLE`. To find the thread using the CPU, run `top -H -p <pid>`, convert the thread id to hex, and match it to `nid` in the dump.

## Java Flight Recorder

JFR is an event recorder inside the JVM, with an overhead typically around 1% on default settings, so many teams run it all the time:

`-XX:StartFlightRecording=maxage=1h,maxsize=200m,filename=/tmp/app.jfr,dumponexit=true`

Look at, in this order: CPU by method, allocation by site, lock contention (`jdk.JavaMonitorEnter`), socket reads over the threshold, GC pauses, and `jdk.VirtualThreadPinned`. From JDK 27, JFR redacts command-line arguments and the values of environment variables and system properties inside the process (JEP 536). Recordings from older versions can contain secrets, so check before you share them.

**Flame graphs:** width is time, height is only stack depth. Look for wide plateaus at the top. async-profiler can sample CPU, allocation, locks and wall-clock time. Use **wall-clock** mode when the service is slow but the CPU is idle.

## Finding a memory leak

1. Confirm it: heap **after full GC** keeps rising. A sawtooth with a flat floor is normal.
2. Take two histograms or heap dumps some time apart and compare which classes grew.
3. In Eclipse MAT, open the dominator tree. **Retained size** (what would be freed) matters, not shallow size.
4. Run "Path to GC roots, excluding weak references" on a suspect. The first class of yours on that path is usually the bug.

Usual suspects: a static map with no eviction, `ThreadLocal` in pooled threads, listeners that are never removed, a cache key without `equals`, and queues that grow faster than they drain.

## Benchmarking with JMH

A loop with `System.nanoTime()` measures the interpreter, or nothing: the JIT removes work whose result is unused and precomputes constants. JMH handles warm-up, forks and dead code.

```java
@State(Scope.Benchmark)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.NANOSECONDS)
@Warmup(iterations = 3, time = 1) @Measurement(iterations = 5, time = 1) @Fork(2)
public class StringJoinBenchmark {
    @Param({"10", "1000"}) int n;                    // read from state, so it is not a compile-time constant

    @Benchmark public String plus() {
        String s = "";
        for (int i = 0; i < n; i++) s += i;          // copies everything on each step: O(n^2)
        return s;                                    // returned, so the JIT cannot delete the work
    }
    @Benchmark public String builder() {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < n; i++) sb.append(i);
        return sb.toString();
    }
}
```

| Mistake | Effect | Fix |
|---|---|---|
| Result not used | Dead code is eliminated | Return it, or pass it to a `Blackhole` |
| Constant input | Computed at compile time | Read it from `@State` |
| No forks | The profile of one test affects the next | `@Fork(2)` or more |
| Hand-written loop in the method | Loop optimisations change the cost | Let JMH do the loop |
| Tiny differences | Noise | Compare the error ranges, not only the averages |

The JMH documentation recommends a **separate Maven project** created from its archetype and run from the command line; results from an IDE are less reliable. A microbenchmark answers a narrow question. Confirm that the method matters with a profile first, and with a load test after.

## Load tests

- Report **percentiles** (p50, p99, p99.9), never only the average. You cannot average percentiles from several servers; merge histograms.
- Beware **coordinated omission**: a client that waits for each response sends less while the server stalls, so it hides the stall. Use a tool that keeps a constant arrival rate (wrk2, k6 arrival-rate executors, Gatling open model).
- In containers, check **CPU throttling**. It looks exactly like random GC pauses.

## Quick check

:::q[mid] CPU is at 100% on one instance. What do you do?
Take it out of rotation if you can. Check whether GC or application threads use the CPU (`top -H`, GC log). For GC, look at heap after collection and allocation rate. For application threads, take a 60-second JFR or async-profiler recording and three thread dumps. Fix the top frame: often a regex, a hot loop over a growing collection, or a retry storm. Then compare with other instances to see whether traffic or data is different.
:::

:::q[mid] What is the difference between shallow and retained size?
Shallow size is the object itself. Retained size is everything that would be freed if the object went away. A `HashMap` has a shallow size of under 100 bytes, but can retain gigabytes. Sort by retained size to find leaks.
:::

:::q[senior] Latency is high, CPU is low, and there are no errors. How do you investigate?
Threads are waiting, so a CPU profile will not show it. Take several thread dumps or a wall-clock profile and group threads by stack. Common results: a connection pool that is exhausted, a slow downstream, one contended lock, or a saturated executor queue. Then confirm with metrics: pool wait time, queue depth, downstream p99. Check CPU throttling as well, since the container can be paused while average CPU looks low.
:::

:::q[senior] Your colleague's microbenchmark shows a method is 3 times faster after a rewrite. What do you ask?
Was it JMH, with warm-up and several forks? Is the result consumed, and does the input come from state rather than constants? Do the error ranges overlap? Is the input size and type mix like production, since a call site that sees one type is inlined and one that sees many is not? And does this method show up in a production profile at all?
:::

:::note Tested
The benchmark is `StringJoinBenchmark.java` in the hub's `code/java` folder. It needs the JMH dependency, so it was run from a JMH Maven project.
:::

**Official references:** [Troubleshooting Guide](https://docs.oracle.com/en/java/javase/25/troubleshoot/index.html), [Flight Recorder API guide](https://docs.oracle.com/en/java/javase/25/jfapi/index.html), [GC Tuning Guide](https://docs.oracle.com/en/java/javase/25/gctuning/index.html) and [JMH](https://github.com/openjdk/jmh).
