import java.util.*;
import java.util.function.*;
import java.util.stream.*;

public class ModernJavaDemo {

    // ==== records
    /** Records: immutable data carriers. Validate and normalise in the compact constructor; copy mutable inputs. */
    record Money(long minor, String currency) {
        Money {
            if (minor < 0) throw new IllegalArgumentException("negative");
            currency = currency.toUpperCase(Locale.ROOT);
        }
        Money plus(Money o) {
            if (!currency.equals(o.currency)) throw new IllegalArgumentException("currency mismatch");
            return new Money(minor + o.minor, currency);
        }
    }
    record Order(String id, List<String> items) {
        Order { items = List.copyOf(items); }                  // defensive copy: the record stays immutable
    }
    // ==== sealed
    /** Sealed hierarchy + record patterns: the compiler checks the switch is exhaustive, no default needed. */
    sealed interface Shape permits Circle, Rect, Tri {}
    record Circle(double r) implements Shape {}
    record Rect(double w, double h) implements Shape {}
    record Tri(double b, double h) implements Shape {}

    static double area(Shape s) {
        return switch (s) {
            case Circle(double r) -> Math.PI * r * r;
            case Rect(double w, double h) when w == h -> w * w;          // guard
            case Rect(double w, double h) -> w * h;
            case Tri(double b, double h) -> 0.5 * b * h;
        };
    }
    // ==== result
    /** A sealed Result type: errors as values for expected failures, exceptions for bugs. */
    sealed interface Result<T> permits Ok, Err {}
    record Ok<T>(T value) implements Result<T> {}
    record Err<T>(String reason) implements Result<T> {}

    static Result<Integer> parsePort(String s) {
        try {
            int p = Integer.parseInt(s.strip());
            return (p > 0 && p < 65536) ? new Ok<>(p) : new Err<>("out of range: " + p);
        } catch (NumberFormatException e) { return new Err<>("not a number: " + s); }
    }
    static String describe(Result<Integer> r) {
        return switch (r) {
            case Ok<Integer>(Integer v) -> "port " + v;
            case Err<Integer>(String why) -> "invalid (" + why + ")";
        };
    }
    // ==== generics
    /** PECS: Producer Extends, Consumer Super. */
    static double sum(Collection<? extends Number> xs) {               // we read (produce) numbers
        double t = 0; for (Number n : xs) t += n.doubleValue(); return t;
    }
    static void fillInts(List<? super Integer> out, int n) {           // we write (consume) integers
        for (int i = 0; i < n; i++) out.add(i);
    }
    static <T extends Comparable<? super T>> T max(List<? extends T> xs) {
        T best = xs.get(0);
        for (T x : xs) if (x.compareTo(best) > 0) best = x;
        return best;
    }
    // ==== streams
    record Sale(String region, String product, long amount) {}

    static Map<String, Long> totalByRegion(List<Sale> sales) {
        return sales.stream().collect(Collectors.groupingBy(Sale::region, TreeMap::new, Collectors.summingLong(Sale::amount)));
    }
    static Map<String, Optional<Sale>> biggestSalePerRegion(List<Sale> sales) {
        return sales.stream().collect(Collectors.groupingBy(Sale::region,
            Collectors.maxBy(Comparator.comparingLong(Sale::amount))));
    }
    static Map<Boolean, List<String>> partitionBig(List<Sale> sales, long threshold) {
        return sales.stream().collect(Collectors.partitioningBy(s -> s.amount() >= threshold,
            Collectors.mapping(Sale::product, Collectors.toList())));
    }
    /** Java 16+ toList() returns an unmodifiable list; Collectors.toList() makes no such promise. */
    static List<String> topProducts(List<Sale> sales, int k) {
        return sales.stream().sorted(Comparator.comparingLong(Sale::amount).reversed())
            .limit(k).map(Sale::product).toList();
    }
    // ==== newer-apis
    /** Java 21 sequenced collections, text blocks, Optional done right, String helpers. */
    static String newerApis() {
        List<Integer> xs = new ArrayList<>(List.of(1, 2, 3));
        xs.addFirst(0);                                                // SequencedCollection (Java 21)
        int last = xs.getLast();
        LinkedHashMap<String, Integer> lhm = new LinkedHashMap<>();
        lhm.put("a", 1); lhm.put("b", 2);
        var firstEntry = lhm.firstEntry();                             // SequencedMap
        String json = """
            {"first": %d, "last": %d, "key": "%s"}
            """.formatted(xs.getFirst(), last, firstEntry.getKey()).strip();
        String name = Optional.ofNullable(System.getenv("NO_SUCH_VAR_XYZ")).map(String::strip).orElse("default");
        return json + " " + name + " " + "  padded ".isBlank() + " " + "ab".repeat(2);
    }
    // ==== end

    public static void main(String[] args) {
        check(new Money(5, "inr").currency().equals("INR"), "compact constructor normalises");
        check(new Money(5, "INR").equals(new Money(5, "inr")), "records: value equality");
        try { new Money(-1, "INR"); check(false, "negative rejected"); } catch (IllegalArgumentException expected) {}
        List<String> src = new ArrayList<>(List.of("a")); Order o = new Order("o1", src); src.add("b");
        check(o.items().size() == 1, "defensive copy");
        try { o.items().add("x"); check(false, "unmodifiable"); } catch (UnsupportedOperationException expected) {}

        check(Math.abs(area(new Circle(1)) - Math.PI) < 1e-9 && area(new Rect(2, 2)) == 4 && area(new Rect(2, 3)) == 6 && area(new Tri(4, 3)) == 6, "areas");
        check(describe(parsePort(" 8080 ")).equals("port 8080") && describe(parsePort("x")).startsWith("invalid (not a number"), "result");
        check(describe(parsePort("70000")).equals("invalid (out of range: 70000)"), "range");

        check(sum(List.of(1, 2.5, 3L)) == 6.5, "extends");
        List<Number> sink = new ArrayList<>(); fillInts(sink, 3); check(sink.equals(List.of(0, 1, 2)), "super");
        check(max(List.of(3, 9, 4)) == 9, "bounded generic");

        List<Sale> sales = List.of(new Sale("APAC", "phone", 500), new Sale("EU", "laptop", 1200),
            new Sale("APAC", "laptop", 900), new Sale("EU", "phone", 300));
        check(totalByRegion(sales).equals(Map.of("APAC", 1400L, "EU", 1500L)), "groupingBy sum");
        check(biggestSalePerRegion(sales).get("APAC").orElseThrow().product().equals("laptop"), "maxBy");
        check(partitionBig(sales, 900).get(true).equals(List.of("laptop", "laptop")), "partitioningBy");
        check(topProducts(sales, 2).equals(List.of("laptop", "laptop")), "sorted limit");

        check(newerApis().equals("{\"first\": 0, \"last\": 3, \"key\": \"a\"} default false abab"), "newer apis: " + newerApis());
        System.out.println("Modern Java: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
