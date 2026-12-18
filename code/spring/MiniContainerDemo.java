import java.lang.annotation.*;
import java.lang.reflect.*;
import java.util.*;

/** A tiny model of what Spring's container does: constructor injection, singletons, and proxies for cross-cutting behaviour. */
public class MiniContainerDemo {

    // ==== annotations
    @Retention(RetentionPolicy.RUNTIME) @Target(ElementType.METHOD) @interface Transactional {}
    @Retention(RetentionPolicy.RUNTIME) @Target(ElementType.TYPE) @interface Prototype {}
    // ==== container
    static final class Container {
        private final Map<Class<?>, Class<?>> bindings = new HashMap<>();   // interface -> implementation
        private final Map<Class<?>, Object> singletons = new HashMap<>();
        private final Deque<Class<?>> creating = new ArrayDeque<>();        // detects constructor cycles
        final List<String> txLog = new ArrayList<>();

        <T> void bind(Class<T> iface, Class<? extends T> impl) { bindings.put(iface, impl); }

        @SuppressWarnings("unchecked")
        synchronized <T> T get(Class<T> type) {
            Class<?> impl = bindings.getOrDefault(type, type);
            boolean prototype = impl.isAnnotationPresent(Prototype.class);
            if (!prototype && singletons.containsKey(type)) return (T) singletons.get(type);
            if (creating.contains(impl)) throw new IllegalStateException("circular dependency: " + creating + " -> " + impl.getSimpleName());
            creating.push(impl);
            try {
                Constructor<?> ctor = impl.getDeclaredConstructors()[0];          // single constructor = injection point
                Object[] args = Arrays.stream(ctor.getParameterTypes()).map(this::get).toArray();
                ctor.setAccessible(true);
                Object target = ctor.newInstance(args);
                Object bean = type.isInterface() && needsProxy(impl) ? proxy(type, target) : target;   // BeanPostProcessor step
                if (!prototype) singletons.put(type, bean);
                return (T) bean;
            } catch (ReflectiveOperationException e) {
                throw new IllegalStateException(e);
            } finally { creating.pop(); }
        }

        private boolean needsProxy(Class<?> impl) {
            return Arrays.stream(impl.getMethods()).anyMatch(m -> m.isAnnotationPresent(Transactional.class));
        }
        /** JDK dynamic proxy, like Spring AOP for interface-based beans. Only calls that go THROUGH the proxy are advised. */
        private Object proxy(Class<?> iface, Object target) {
            return Proxy.newProxyInstance(iface.getClassLoader(), new Class<?>[]{iface}, (p, method, args) -> {
                Method implMethod = target.getClass().getMethod(method.getName(), method.getParameterTypes());
                if (!implMethod.isAnnotationPresent(Transactional.class)) return method.invoke(target, args);
                txLog.add("begin " + method.getName());
                try {
                    Object r = method.invoke(target, args);
                    txLog.add("commit " + method.getName());
                    return r;
                } catch (InvocationTargetException e) {
                    Throwable cause = e.getCause();
                    // Spring's default: roll back on unchecked exceptions and Errors, commit on checked exceptions
                    txLog.add((cause instanceof RuntimeException || cause instanceof Error ? "rollback " : "commit ") + method.getName());
                    throw cause;
                }
            });
        }
    }
    // ==== beans
    interface OrderRepo { void save(String id); List<String> all(); }
    static final class InMemoryOrderRepo implements OrderRepo {
        private final List<String> rows = new ArrayList<>();
        public void save(String id) { rows.add(id); }
        public List<String> all() { return rows; }
    }
    interface OrderService { void place(String id); void placeMany(List<String> ids); void failingPlace(String id) throws Exception; }
    static final class DefaultOrderService implements OrderService {
        private final OrderRepo repo;
        DefaultOrderService(OrderRepo repo) { this.repo = repo; }             // constructor injection: final, testable
        @Transactional public void place(String id) {
            if (id.isBlank()) throw new IllegalArgumentException("blank id");
            repo.save(id);
        }
        /** Self-invocation: this.place(...) bypasses the proxy, so no transaction per item. */
        @Override public void placeMany(List<String> ids) { for (String id : ids) this.place(id); }
        @Transactional public void failingPlace(String id) throws Exception { repo.save(id); throw new Exception("checked failure"); }
    }
    @Prototype static final class RequestContext { final long created = System.nanoTime(); RequestContext() {} }
    static final class A { A(B b) {} }
    static final class B { B(A a) {} }
    // ==== end

    public static void main(String[] args) throws Exception {
        Container c = new Container();
        c.bind(OrderRepo.class, InMemoryOrderRepo.class);
        c.bind(OrderService.class, DefaultOrderService.class);

        OrderService svc = c.get(OrderService.class);
        check(svc == c.get(OrderService.class), "singleton scope");
        check(Proxy.isProxyClass(svc.getClass()), "service is a proxy because it has @Transactional methods");
        check(!Proxy.isProxyClass(c.get(OrderRepo.class).getClass()), "repo is not proxied");

        svc.place("o1");
        check(c.txLog.equals(List.of("begin place", "commit place")), "advice runs through the proxy " + c.txLog);
        try { svc.place(" "); check(false, "should throw"); } catch (IllegalArgumentException expected) {}
        check(c.txLog.get(c.txLog.size() - 1).equals("rollback place"), "runtime exception rolls back");
        try { svc.failingPlace("o2"); check(false, "should throw"); } catch (Exception expected) {}
        check(c.txLog.get(c.txLog.size() - 1).equals("commit failingPlace"), "checked exception commits by default");

        int before = c.txLog.size();
        svc.placeMany(List.of("o3", "o4"));
        check(c.txLog.size() == before, "self-invocation bypasses the proxy: no transactions started");
        check(c.get(OrderRepo.class).all().equals(List.of("o1", "o2", "o3", "o4")), "all saved");

        check(c.get(RequestContext.class) != c.get(RequestContext.class), "prototype scope gives new instances");
        try { c.get(A.class); check(false, "cycle"); } catch (IllegalStateException e) { check(e.getMessage().startsWith("circular"), e.getMessage()); }
        System.out.println("Mini container: all tests passed");
    }
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }
}
