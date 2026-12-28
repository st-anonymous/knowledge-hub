import java.util.*;
import java.util.function.*;
import java.util.stream.*;

public class CollectionsStreamsDemo {

    // ==== comparator
    record Emp(String name, String dept, int salary, Integer rating) {}

    /** Department ascending, salary descending, unrated people last, then name so that the order is total. */
    static final Comparator<Emp> ORDER = Comparator.comparing(Emp::dept)
        .thenComparing(Comparator.comparingInt(Emp::salary).reversed())
        .thenComparing(Emp::rating, Comparator.nullsLast(Comparator.reverseOrder()))
        .thenComparing(Emp::name);

    static int brokenCompare(int a, int b) { return a - b; }               // overflows: use Integer.compare
    // ==== navigable
    /** Price tiers: floorEntry finds the rule that applies to a quantity in O(log n). */
    static int priceFor(NavigableMap<Integer, Integer> tiers, int quantity) {
        Map.Entry<Integer, Integer> tier = tiers.floorEntry(quantity);
        if (tier == null) throw new IllegalArgumentException("below the first tier");
        return tier.getValue();
    }
    // ==== views
    static List<Integer> views() {
        List<Integer> base = new ArrayList<>(List.of(1, 2, 3, 4, 5));
        base.subList(1, 3).clear();                           // a view: this removes 2 and 3 from base
        List<Integer> view = Collections.unmodifiableList(base);
        List<Integer> copy = List.copyOf(base);
        base.add(6);
        return List.of(base.size(), view.size(), copy.size());   // the view follows base, the copy does not
    }
    // ==== lazy
    static List<String> lazyTrace() {
        List<String> trace = new ArrayList<>();
        Stream.of(1, 2, 3, 4, 5)
            .filter(x -> { trace.add("filter " + x); return x % 2 == 0; })
            .map(x -> { trace.add("map " + x); return x * 10; })
            .findFirst();                                     // short-circuits after the first match
        return trace;
    }
    // ==== collectors
    static Map<String, Emp> topPaidByDept(List<Emp> emps) {
        return emps.stream().collect(Collectors.toMap(
            Emp::dept, e -> e,
            BinaryOperator.maxBy(Comparator.comparingInt(Emp::salary)),   // merge function: without it, duplicates throw
            TreeMap::new));
    }
    static Map<String, Double> averageSalary(List<Emp> emps) {
        return emps.stream().collect(Collectors.groupingBy(Emp::dept, Collectors.averagingInt(Emp::salary)));
    }
    record MinMax(int min, int max) {}
    /** teeing (Java 12): two collectors over one pass. */
    static MinMax salaryRange(List<Emp> emps) {
        return emps.stream().collect(Collectors.teeing(
            Collectors.minBy(Comparator.comparingInt(Emp::salary)),
            Collectors.maxBy(Comparator.comparingInt(Emp::salary)),
            (lo, hi) -> new MinMax(lo.orElseThrow().salary(), hi.orElseThrow().salary())));
    }
    // ==== custom-collector
    /** supplier, accumulator, combiner, finisher. The combiner is used only by parallel streams. */
    static <T> Collector<T, ?, List<List<T>>> batching(int size) {
        return Collector.of(
            ArrayList::new,
            (List<List<T>> acc, T item) -> {
                if (acc.isEmpty() || acc.getLast().size() == size) acc.add(new ArrayList<>());
                acc.getLast().add(item);
            },
            (left, right) -> { throw new UnsupportedOperationException("sequential only"); },
            Collections::unmodifiableList);
    }
    // ==== flat
    static List<String> words(List<String> lines) {
        return lines.stream().flatMap(l -> Arrays.stream(l.split("\\s+"))).filter(Predicate.not(String::isBlank)).toList();
    }
    /** mapMulti (Java 16) pushes zero or more results without creating a stream per element. */
    static List<Integer> onlyInts(List<Object> mixed) {
        return mixed.stream().<Integer>mapMulti((o, sink) -> { if (o instanceof Integer i) sink.accept(i); }).toList();
    }
    // ==== compose
    static Function<String, String> pipeline() {
        Function<String, String> trim = String::strip;
        return trim.andThen(String::toLowerCase).andThen(s -> s.replace(' ', '-'));
    }
    static <A, B> Function<A, B> memoize(Function<A, B> f) {
        Map<A, B> cache = new HashMap<>();                    // single-threaded and unbounded: a demo, not a cache
        return a -> { if (!cache.containsKey(a)) cache.put(a, f.apply(a)); return cache.get(a); };
    }
    // ==== optional
    record Address(String city) {}
    record User(String name, Address address) {}
    static String cityOf(User u) {
        return Optional.ofNullable(u).map(User::address).map(Address::city).orElse("unknown");
    }
    // ==== end

    public static void main(String[] args) {
        Emp a = new Emp("Ana", "eng", 200, 4), b = new Emp("Bo", "eng", 200, null), c = new Emp("Cy", "eng", 300, 3),
            d = new Emp("Di", "art", 100, 5);
        List<Emp> emps = List.of(a, b, c, d);
        check(emps.stream().sorted(ORDER).toList().equals(List.of(d, c, a, b)), "comparator chain");
        check(brokenCompare(Integer.MIN_VALUE, 1) > 0 && Integer.compare(Integer.MIN_VALUE, 1) < 0, "subtraction overflow");
        NavigableMap<Integer, Integer> tiers = new TreeMap<>(Map.of(1, 100, 10, 90, 100, 75));
        check(priceFor(tiers, 9) == 100 && priceFor(tiers, 10) == 90 && priceFor(tiers, 5000) == 75, "tiers");
        check(views().equals(List.of(4, 4, 3)), "views " + views());
        Set<Object> hs = new HashSet<>(List.of(new java.math.BigDecimal("1.0"), new java.math.BigDecimal("1.00")));
        check(hs.size() == 2 && new TreeSet<>(List.of(new java.math.BigDecimal("1.0"), new java.math.BigDecimal("1.00"))).size() == 1, "TreeSet uses compareTo");
        PriorityQueue<Integer> pq = new PriorityQueue<>(List.of(5, 1, 4)); check(pq.poll() == 1, "min-heap");

        check(lazyTrace().equals(List.of("filter 1", "filter 2", "map 2")), "lazy " + lazyTrace());
        check(topPaidByDept(emps).equals(Map.of("eng", c, "art", d)), "toMap merge");
        try { emps.stream().collect(Collectors.toMap(Emp::dept, e -> e)); check(false, "dup"); } catch (IllegalStateException expected) {}
        check(averageSalary(emps).get("art") == 100.0, "avg");
        check(salaryRange(emps).equals(new MinMax(100, 300)), "teeing");
        check(IntStream.rangeClosed(1, 5).boxed().collect(batching(2)).equals(List.of(List.of(1, 2), List.of(3, 4), List.of(5))), "batching");
        check(words(List.of("a b", " c")).equals(List.of("a", "b", "c")), "flatMap");
        check(onlyInts(List.of(1, "x", 2)).equals(List.of(1, 2)), "mapMulti");
        check(pipeline().apply("  Hello World ").equals("hello-world"), "compose");
        int[] calls = {0}; Function<Integer, Integer> sq = memoize(x -> { calls[0]++; return x * x; });
        check(sq.apply(3) == 9 && sq.apply(3) == 9 && calls[0] == 1, "memoize");
        check(cityOf(new User("a", new Address("Pune"))).equals("Pune") && cityOf(new User("a", null)).equals("unknown") && cityOf(null).equals("unknown"), "optional");
        Stream<Integer> once = Stream.of(1); once.count();
        try { once.count(); check(false, "reuse"); } catch (IllegalStateException expected) {}
        System.out.println("Collections and streams: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
