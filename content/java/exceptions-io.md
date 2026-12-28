# Exceptions, resources and I/O

[Language core](#java-core-page) covers checked against unchecked. This page covers what happens when things fail during cleanup, how to work with files safely, the I/O models behind servers, and why Java serialization is a security problem.

## try-with-resources, precisely

```java
static final class Res implements AutoCloseable {
    final String name; final List<String> log;
    Res(String name, List<String> log) { this.name = name; this.log = log; log.add("open " + name); }
    @Override public void close() { log.add("close " + name); throw new IllegalStateException("close " + name); }
}
@SuppressWarnings("try")
static List<String> resources() {
    List<String> log = new ArrayList<>();
    try (Res a = new Res("a", log); Res b = new Res("b", log)) {
        throw new IllegalArgumentException("body");
    } catch (IllegalArgumentException e) {                              // the body's exception wins
        for (Throwable s : e.getSuppressed()) log.add("suppressed " + s.getMessage());
    }
    return log;
}
@SuppressWarnings("finally")
static int finallyWins() { try { return 1; } finally { return 2; } }    // never return from finally
```

The log reads: `open a`, `open b`, `close b`, `close a`, `suppressed close b`, `suppressed close a`.

- Resources close in **reverse order**, before any `catch` or `finally` of the same statement runs.
- If the body and `close()` both throw, the body's exception wins and the others are attached through `getSuppressed()`. With an old `finally { in.close(); }`, the close failure **replaces** the real one.
- `return` in `finally` throws away the exception or the earlier return value. `finallyWins()` returns 2.
- `finally` does not run if the JVM exits or is killed, so do not rely on it for durability.

## Designing exceptions

| Do | Avoid |
|---|---|
| Add context and keep the cause: `new OrderException("order " + id, e)` | Losing the cause: `new OrderException(e.getMessage())` |
| Handle or rethrow; log once, at the boundary | Log and rethrow at every layer |
| Catch the narrowest type you can act on | `catch (Exception e) {}` |
| Restore the flag: `Thread.currentThread().interrupt()` | Swallowing `InterruptedException` |
| Say whether a retry could help (type or field) | Making callers parse messages |

**Cost:** throwing is cheap; filling in the stack trace is not, and it grows with stack depth. For very hot expected failures, return a result type ([Modern Java](#java-modern-page)).

:::tip Missing stack traces in production
HotSpot may throw a preallocated exception **without a stack trace** when the same implicit exception (such as a `NullPointerException`) is thrown repeatedly from compiled code. Search older logs for the first occurrence, or run with `-XX:-OmitStackTraceInFastThrow`.
:::

## Files

```java
/** Streams the file line by line, so memory use does not depend on file size. */
static Map<String, Long> countLevels(Path log) throws IOException {
    try (Stream<String> lines = Files.lines(log)) {                     // holds a file handle: must be closed
        return lines.map(l -> l.split(" ", 2)[0])
                    .collect(Collectors.groupingBy(l -> l, TreeMap::new, Collectors.counting()));
    }
}
/** Write to a temp file in the same directory, then rename: readers see the old file or the new one. */
static void writeAtomically(Path target, String text) throws IOException {
    Path tmp = Files.createTempFile(target.toAbsolutePath().getParent(), "tmp", null);
    try {
        Files.writeString(tmp, text);
        Files.move(tmp, target, StandardCopyOption.ATOMIC_MOVE);
    } finally { Files.deleteIfExists(tmp); }
}
```

- `Files.readString` and `readAllLines` load the whole file. `Files.lines` and `BufferedReader` stream it.
- Streams from `Files.lines`, `Files.list` and `Files.walk` hold file handles. Without try-with-resources, the process ends up with "Too many open files".
- `ATOMIC_MOVE` works only within one file system. To survive a power failure you also need `FileChannel.force(true)` before the move.
- Resolve user-supplied names safely: `base.resolve(name).normalize()` must still satisfy `startsWith(base)`, otherwise `../../etc/passwd` gets through.

## I/O models

| Model | API | One thread serves | Used by |
|---|---|---|---|
| Blocking | `InputStream`, `Socket`, JDBC | One connection | Classic servlet containers |
| Non-blocking with a selector | `SocketChannel`, `Selector` | Thousands of connections | Netty, WebFlux, Kafka's network layer |
| Blocking code on virtual threads | `Socket`, `HttpClient`, JDBC | One virtual thread per connection, few OS threads | Modern servers on Java 21+ |

```mermaid
flowchart LR
  C1[conn 1] --> S[Selector]
  C2[conn 2] --> S
  C3[conn 3] --> S
  S -->|ready events| E[Event loop thread]
  E --> H[Handlers: must never block]
```

- **Buffers:** a `ByteBuffer` has a position, a limit and a capacity. Write, `flip()`, read, then `clear()` or `compact()`. Forgetting `flip()` is the usual bug.
- **Direct buffers** live outside the heap, so the OS can use them without an extra copy. They are slower to allocate and are freed only when their owner is collected, so pool them.
- **Zero copy:** `FileChannel.transferTo` can hand data from the page cache to the socket inside the kernel (`sendfile`). Kafka uses it; TLS generally rules it out, because the data must be encrypted in user space.
- **Memory-mapped files** (`FileChannel.map`) let the OS page data in and out. Good for large random reads.

## Serialization

Avoid Java's built-in serialization for new code. Deserialising untrusted bytes can execute code, because `readObject` methods in classes on your classpath run while the graph is built ("gadget chains"). It also bypasses constructors and ties your private fields to a wire format.

- Use JSON, Protocol Buffers or Avro with a schema ([Kafka patterns](#kafka-patterns) covers schema evolution).
- If you must keep it: declare `serialVersionUID`, mark secrets `transient`, and set an **allow-list filter**.

```java
/** Only if you are stuck with Java serialization: allow the classes you expect and reject the rest. */
static Object readTrusted(byte[] bytes) throws IOException, ClassNotFoundException {
    try (ObjectInputStream in = new ObjectInputStream(new ByteArrayInputStream(bytes))) {
        in.setObjectInputFilter(ObjectInputFilter.Config.createFilter(
            "maxdepth=5;maxbytes=10000;java.lang.*;java.util.ArrayList;!*"));
        return in.readObject();
    }
}
```

Records are safer here: they are always rebuilt through the canonical constructor, so its validation runs.

## Quick check

:::q[mid] What happens if both the try body and close() throw?
With try-with-resources, the exception from the body is thrown and the one from `close()` is added to it as a suppressed exception. With a manual `finally`, the exception from `close()` replaces the original, so you lose the real cause.
:::

:::q[mid] How do you process a 20 GB log file with a 512 MB heap?
Stream it: `Files.lines` or a `BufferedReader` inside try-with-resources, keeping only the aggregate in memory. If the aggregate is also too large (unique keys), partition by hash into smaller files or use an external sort, then process each part.
:::

:::q[senior] Why is Java deserialization of untrusted data dangerous, even if you cast the result to a safe type?
The cast happens after the object graph has been built. During construction, `readObject` methods (and calls such as `hashCode` triggered by filling a map) already run on any serialisable class on the classpath. Attackers chain library classes into remote code execution. Remove it from trust boundaries; if you can't, set an `ObjectInputFilter` allow-list with depth and size limits.
:::

:::q[senior] Do virtual threads make NIO frameworks obsolete?
For most request-response services, blocking code on virtual threads gives similar scalability with simpler code and useful stack traces. Under the hood the JDK still uses non-blocking I/O to park and resume them. Event loops still win where you need explicit control of buffers and memory, streaming with backpressure, or protocol work such as proxies and gateways.
:::

:::note Tested
The code on this page comes from `LanguageDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official references:** [Java Core Libraries guide](https://docs.oracle.com/en/java/javase/25/core/index.html) (NIO, serialization filtering) and the [Security Developer Guide](https://docs.oracle.com/en/java/javase/25/security/index.html).
