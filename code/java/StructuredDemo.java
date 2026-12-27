import java.util.*;
import java.util.concurrent.*;
import java.util.stream.*;

/** Needs JDK 25: javac --release 25 --enable-preview StructuredDemo.java && java -ea --enable-preview StructuredDemo */
public class StructuredDemo {

    // ==== scoped
    static final ScopedValue<String> REQUEST_ID = ScopedValue.newInstance();

    static String handle(String id) {
        return ScopedValue.where(REQUEST_ID, id).call(() -> audit("saved"));   // bound only inside this call
    }
    static String audit(String event) { return REQUEST_ID.get() + ": " + event; }   // no parameter threading
    // ==== structured
    record Page(String user, String orders) {}

    static Page load(Callable<String> user, Callable<String> orders) throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {        // default policy: any failure cancels the others
            var u = scope.fork(user);
            var o = scope.fork(orders);
            scope.join();                                     // throws if a subtask failed
            return new Page(u.get(), o.get());
        }                                                     // no subtask can outlive this block
    }
    // ==== gatherers
    static List<List<Integer>> windows() {
        return Stream.of(1, 2, 3, 4).gather(Gatherers.windowSliding(2)).toList();   // final since Java 24
    }
    // ==== end

    public static void main(String[] args) throws Exception {
        check(handle("r1").equals("r1: saved") && !REQUEST_ID.isBound(), "scoped value");
        check(load(() -> "ada", () -> "3 orders").equals(new Page("ada", "3 orders")), "structured");
        long t0 = System.nanoTime();
        try { load(() -> { throw new IllegalStateException("down"); }, () -> { Thread.sleep(30_000); return ""; }); check(false, "must fail"); }
        catch (StructuredTaskScope.FailedException e) { check(e.getCause().getMessage().equals("down"), "cause"); }
        check((System.nanoTime() - t0) / 1_000_000 < 5_000, "sibling cancelled");
        ScopedValue.where(REQUEST_ID, "r2").call(() -> { check(load(REQUEST_ID::get, () -> "x").user().equals("r2"), "inherited"); return null; });
        check(windows().equals(List.of(List.of(1, 2), List.of(2, 3), List.of(3, 4))), "gatherers");
        System.out.println("Structured concurrency: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
