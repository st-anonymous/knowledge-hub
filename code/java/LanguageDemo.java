import java.io.*;
import java.lang.annotation.*;
import java.lang.reflect.*;
import java.math.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.time.*;
import java.util.*;
import java.util.function.*;
import java.util.stream.*;

public class LanguageDemo {

    // ==== pass-by-value
    static void reassign(StringBuilder sb) { sb = new StringBuilder("new"); }   // changes only the local copy
    static void mutate(StringBuilder sb)   { sb.append("!"); }                  // changes the shared object
    // ==== dispatch
    static class Animal {
        String name = "animal";
        static String kind() { return "Animal.kind"; }
        String speak() { return "..."; }
    }
    static class Dog extends Animal {
        String name = "dog";                                 // hides the field, does not override it
        static String kind() { return "Dog.kind"; }          // hides the static method
        @Override String speak() { return "woof"; }          // overrides
    }
    static String feed(Animal a) { return "animal food"; }
    static String feed(Dog d)    { return "dog food"; }

    static List<String> dispatch() {
        Animal a = new Dog();                                // declared type Animal, runtime type Dog
        return List.of(
            a.speak(),                                       // "woof": overriding uses the runtime type
            feed(a),                                         // "animal food": overloading uses the declared type
            a.name);                                         // "animal": fields use the declared type
    }
    // ==== init-order
    static final List<String> LOG = new ArrayList<>();
    static class Base {
        static { LOG.add("base static"); }
        { LOG.add("base init"); }
        Base() { LOG.add("base ctor"); hook(); }             // calling an overridable method here is the bug
        void hook() {}
    }
    static class Derived extends Base {
        static { LOG.add("derived static"); }
        String value = "set";
        { LOG.add("derived init"); }
        Derived() { LOG.add("derived ctor"); }
        @Override void hook() { LOG.add("hook sees " + value); }
    }
    // ==== enum-strategy
    enum Op implements IntBinaryOperator {
        ADD("+") { public int applyAsInt(int a, int b) { return a + b; } },
        MUL("*") { public int applyAsInt(int a, int b) { return a * b; } };
        private static final Map<String, Op> BY_SYMBOL =
            Arrays.stream(values()).collect(Collectors.toMap(o -> o.symbol, o -> o));
        final String symbol;
        Op(String symbol) { this.symbol = symbol; }
        static Optional<Op> of(String symbol) { return Optional.ofNullable(BY_SYMBOL.get(symbol)); }
    }
    // ==== type-token
    /** An anonymous subclass records its type argument in the class file, so it survives erasure. */
    abstract static class TypeRef<T> {
        final Type type = ((ParameterizedType) getClass().getGenericSuperclass()).getActualTypeArguments()[0];
    }
    static String capturedType() { return new TypeRef<List<String>>() {}.type.getTypeName(); }
    // ==== heap-pollution
    @SuppressWarnings({"unchecked", "rawtypes"})
    static boolean heapPollution() {
        List<Integer> ints = new ArrayList<>();
        ((List) ints).add("oops");                           // raw type: compiles with a warning, no runtime check
        try { Integer i = ints.get(0); return false; }       // the hidden cast fails here, far from the cause
        catch (ClassCastException e) { return true; }
    }
    // ==== safe-container
    /** Typesafe heterogeneous container: the key carries the type of its value. */
    static final class Context {
        private final Map<Class<?>, Object> values = new HashMap<>();
        <T> void put(Class<T> type, T value) { values.put(Objects.requireNonNull(type), type.cast(value)); }
        <T> Optional<T> get(Class<T> type) { return Optional.ofNullable(type.cast(values.get(type))); }
    }
    static void swapFirstTwo(List<?> list) { swapHelper(list); }          // wildcard in the public API
    private static <T> void swapHelper(List<T> list) {                    // the helper captures the wildcard as T
        T t = list.get(0); list.set(0, list.get(1)); list.set(1, t);
    }
    // ==== numbers
    static List<Boolean> numberTraps() {
        Integer a = 127, b = 127, c = 1000, d = 1000;
        return List.of(
            a == b,                                                       // true: Integer cache covers -128..127
            c == d,                                                       // false here: two objects, use equals
            0.1 + 0.2 == 0.3,                                             // false: binary floating point
            new BigDecimal("1.0").equals(new BigDecimal("1.00")),         // false: equals compares scale too
            new BigDecimal("1.0").compareTo(new BigDecimal("1.00")) == 0, // true: compareTo compares value
            Integer.MAX_VALUE + 1 == Integer.MIN_VALUE,                   // true: silent overflow
            Math.abs(Integer.MIN_VALUE) < 0);                             // true: no positive counterpart
    }
    // ==== split
    /** Split an amount without losing a paisa: give the remainder to the first shares. */
    static List<Long> split(long minorUnits, int people) {
        long base = minorUnits / people, extra = minorUnits % people;
        return LongStream.range(0, people).map(i -> i < extra ? base + 1 : base).boxed().toList();
    }
    // ==== dates
    static List<String> dates() {
        ZoneId ny = ZoneId.of("America/New_York");
        ZonedDateTime before = ZonedDateTime.of(2026, 3, 7, 12, 0, 0, 0, ny);   // clocks go forward that night
        return List.of(
            before.plus(Period.ofDays(1)).toLocalTime().toString(),             // same wall-clock time
            before.plus(Duration.ofDays(1)).toLocalTime().toString(),           // exactly 24 hours later
            LocalDate.of(2026, 1, 31).plusMonths(1).toString());                // clamped to the end of February
    }
    /** Inject a Clock so that time-dependent code can be tested. */
    static boolean expired(Instant expiresAt, Clock clock) { return !clock.instant().isBefore(expiresAt); }
    // ==== resources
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
    // ==== files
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
    // ==== serial-filter
    /** Only if you are stuck with Java serialization: allow the classes you expect and reject the rest. */
    static Object readTrusted(byte[] bytes) throws IOException, ClassNotFoundException {
        try (ObjectInputStream in = new ObjectInputStream(new ByteArrayInputStream(bytes))) {
            in.setObjectInputFilter(ObjectInputFilter.Config.createFilter(
                "maxdepth=5;maxbytes=10000;java.lang.*;java.util.ArrayList;!*"));
            return in.readObject();
        }
    }
    // ==== validator
    @Retention(RetentionPolicy.RUNTIME)                                     // default is CLASS: invisible to reflection
    @Target(ElementType.FIELD)
    @interface MaxLen { int value(); }

    static final class Signup {
        @MaxLen(5) private final String user;
        @MaxLen(10) private final String city;
        Signup(String user, String city) { this.user = user; this.city = city; }
    }
    static List<String> validate(Object bean) throws IllegalAccessException {
        List<String> errors = new ArrayList<>();
        for (Field f : bean.getClass().getDeclaredFields()) {
            MaxLen rule = f.getAnnotation(MaxLen.class);
            if (rule == null) continue;
            f.setAccessible(true);                                          // needs "opens" across named modules
            if (f.get(bean) instanceof String s && s.length() > rule.value()) errors.add(f.getName());
        }
        return errors;
    }
    // ==== dynamic-proxy
    interface Greeter { String greet(String name); }

    /** One handler can wrap any interface: this is how Spring AOP adds behaviour around your methods. */
    static <T> T traced(Class<T> iface, T target, List<String> log) {
        InvocationHandler handler = (proxy, method, args) -> {
            log.add("before " + method.getName());
            try { return method.invoke(target, args); }
            catch (InvocationTargetException e) { throw e.getCause(); }      // unwrap, or callers see the wrapper
            finally { log.add("after " + method.getName()); }
        };
        return iface.cast(Proxy.newProxyInstance(iface.getClassLoader(), new Class<?>[]{iface}, handler));
    }
    // ==== end

    public static void main(String[] args) throws Exception {
        StringBuilder sb = new StringBuilder("old");
        reassign(sb); check(sb.toString().equals("old"), "reassign is local");
        mutate(sb); check(sb.toString().equals("old!"), "mutation is shared");
        check(dispatch().equals(List.of("woof", "animal food", "animal")), "dispatch " + dispatch());
        check(Animal.kind().equals("Animal.kind") && Dog.kind().equals("Dog.kind"), "static hiding");
        new Derived();
        check(LOG.equals(List.of("base static", "derived static", "base init", "base ctor", "hook sees null",
            "derived init", "derived ctor")), "init order " + LOG);
        check(Op.of("*").orElseThrow().applyAsInt(3, 4) == 12 && Op.of("?").isEmpty(), "enum strategy");

        check(capturedType().equals("java.util.List<java.lang.String>"), "type token");
        check(heapPollution(), "heap pollution");
        Context ctx = new Context(); ctx.put(String.class, "x"); ctx.put(Integer.class, 7);
        check(ctx.get(Integer.class).orElseThrow() == 7 && ctx.get(Long.class).isEmpty(), "container");
        List<String> two = new ArrayList<>(List.of("a", "b")); swapFirstTwo(two);
        check(two.equals(List.of("b", "a")), "wildcard capture");

        check(numberTraps().equals(List.of(true, false, false, false, true, true, true)), "numbers " + numberTraps());
        check(split(1000, 3).equals(List.of(334L, 333L, 333L)), "split");
        check(new BigDecimal(0.1).compareTo(new BigDecimal("0.1")) != 0, "BigDecimal(double)");
        check(dates().equals(List.of("12:00", "13:00", "2026-02-28")), "dates " + dates());
        Instant t = Instant.parse("2026-01-01T00:00:00Z");
        check(expired(t, Clock.fixed(t, ZoneOffset.UTC)) && !expired(t, Clock.fixed(t.minusSeconds(1), ZoneOffset.UTC)), "clock");
        check("é".length() == 1 && "é".getBytes(StandardCharsets.UTF_8).length == 2
            && "😀".length() == 2 && "😀".codePointCount(0, 2) == 1, "chars, code points, bytes");
        String s1 = "hub", s2 = new String("hub");
        check(s1 != s2 && s1 == s2.intern(), "string pool");

        check(resources().equals(List.of("open a", "open b", "close b", "close a", "suppressed close b", "suppressed close a")), "resources " + resources());
        check(finallyWins() == 2, "finally");
        Path dir = Files.createTempDirectory("hub"), f = dir.resolve("app.log");
        writeAtomically(f, "INFO a\nERROR b\nINFO c\n");
        check(countLevels(f).equals(Map.of("INFO", 2L, "ERROR", 1L)), "files");
        try (Stream<Path> left = Files.list(dir)) { check(left.count() == 1, "no temp file left"); }
        Files.delete(f); Files.delete(dir);

        check(readTrusted(ser(new ArrayList<>(List.of("a")))).equals(List.of("a")), "filter allows");
        try { readTrusted(ser(new HashMap<>(Map.of("a", 1)))); check(false, "filter must reject"); }
        catch (InvalidClassException expected) {}

        check(validate(new Signup("toolong", "Pune")).equals(List.of("user")), "validator");
        List<String> log = new ArrayList<>();
        Greeter g = traced(Greeter.class, n -> { if (n.isEmpty()) throw new IllegalArgumentException("empty"); return "hi " + n; }, log);
        check(g.greet("Ada").equals("hi Ada") && log.equals(List.of("before greet", "after greet")), "proxy");
        try { g.greet(""); check(false, "proxy must throw"); } catch (IllegalArgumentException expected) {}
        System.out.println("Language: all tests passed");
    }
    static byte[] ser(Object o) throws IOException {
        ByteArrayOutputStream b = new ByteArrayOutputStream();
        try (ObjectOutputStream out = new ObjectOutputStream(b)) { out.writeObject(o); }
        return b.toByteArray();
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
