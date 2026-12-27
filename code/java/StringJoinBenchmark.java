import java.util.concurrent.TimeUnit;
import org.openjdk.jmh.annotations.*;

/** Needs JMH (org.openjdk.jmh:jmh-core and jmh-generator-annprocess): copy into a project made from the JMH archetype. */
// ==== jmh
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
// ==== end
