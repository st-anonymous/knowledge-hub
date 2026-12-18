# Spring Core: the container, DI and proxies

Spring questions at SDE2/SDE3 are almost always about **what the container does at startup** and **what a proxy does at runtime**: bean lifecycle, scopes, why `@Transactional` sometimes does nothing, and circular dependencies. The best way to understand it is to see a tiny container that does the same things.

## The container in one picture

```mermaid
flowchart TD
  A[Scan and read configuration] --> B[BeanDefinitions registered]
  B --> C[BeanFactoryPostProcessors: modify definitions, resolve placeholders]
  C --> D[Instantiate bean: constructor injection]
  D --> E[Populate properties: field and setter injection]
  E --> F[Aware callbacks]
  F --> G[BeanPostProcessor before init]
  G --> H["@PostConstruct, afterPropertiesSet, init-method"]
  H --> I[BeanPostProcessor after init: AOP proxies created here]
  I --> J[Bean ready, singletons cached]
  J --> K["Shutdown: @PreDestroy, destroy"]
```

Key point: **proxies are created by a BeanPostProcessor after initialisation.** Whatever other beans receive is the proxy, not your object, and that explains most surprising behaviour.

## A mini container that behaves like Spring

The code below is not Spring; it is a 60-line model with the same rules: constructor injection, singleton and prototype scopes, a proxy that wraps `@Transactional` methods, rollback only on unchecked exceptions, cycle detection, and the self-invocation trap.

```java
@Retention(RetentionPolicy.RUNTIME) @Target(ElementType.METHOD) @interface Transactional {}
@Retention(RetentionPolicy.RUNTIME) @Target(ElementType.TYPE) @interface Prototype {}
```

```java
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
```

```java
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
```

What the tests prove (and what Spring does the same way):
- Beans are singletons unless declared otherwise.
- A bean with `@Transactional` methods is replaced by a proxy; others are not.
- A `RuntimeException` rolls back; a **checked exception commits** unless you set `rollbackFor`.
- `placeMany` calling `this.place` **bypasses the proxy**, so no transaction starts for each item.
- Constructor cycles fail fast.

## Dependency injection styles

| Style | Verdict |
|---|---|
| **Constructor** | Default. Dependencies are explicit and `final`, the object is never half-built, tests need no container. Single constructor needs no `@Autowired` |
| Setter | Optional dependencies, or reconfiguration |
| Field (`@Autowired` on a field) | Avoid: hides dependencies, requires reflection to test, allows cycles to slip in |

Multiple candidates: `@Primary`, `@Qualifier`, or inject `List<PaymentProvider>` / `Map<String, PaymentProvider>` to get all of them (a clean Strategy registry).

## Scopes

| Scope | Lifetime | Gotcha |
|---|---|---|
| singleton (default) | One per container | Must be thread-safe: no mutable per-request state in fields |
| prototype | New per lookup | Injected into a singleton only once; use `ObjectProvider<T>` to get fresh ones |
| request / session | Per HTTP request or session | Injected into singletons via a scoped proxy |

## Proxies: JDK vs CGLIB, and the traps

- **JDK dynamic proxies** implement the bean's interfaces; **CGLIB** subclasses the class. Spring Boot defaults to CGLIB (`proxyTargetClass=true`), so beans without interfaces are proxied too.
- CGLIB cannot proxy `final` classes or `final`/`private` methods; annotations on them are silently ignored. Kotlin classes are final by default (the `kotlin-spring` plugin opens them).
- **Self-invocation** bypasses the proxy (`@Transactional`, `@Async`, `@Cacheable`, `@Retryable` all affected). Fixes: move the method to another bean (best), inject the bean into itself lazily, or use `TransactionTemplate` explicitly.
- Only **public** methods are advised by default for `@Transactional` (Spring 6 allows protected and package-private with class-based proxies, but do not rely on it).

## Circular dependencies

Spring Boot 2.6+ forbids them by default. Constructor cycles cannot be resolved at all; field/setter cycles could be resolved through early references, which is why they were allowed before. A cycle means a design problem: extract the shared logic into a third bean, or publish an event instead of calling back.

## Other container features worth a sentence

- **Application events** (`ApplicationEventPublisher`, `@EventListener`, `@TransactionalEventListener(phase = AFTER_COMMIT)` to act only after commit).
- **Profiles** and `@Conditional` for environment-specific beans.
- **`@Configuration` classes are CGLIB-enhanced** so calling one `@Bean` method from another returns the singleton; `@Configuration(proxyBeanMethods = false)` (used by Boot's auto-configuration) skips that for speed.
- **Lazy initialisation** (`spring.main.lazy-initialization=true`) speeds startup but moves failures to first use.

## Quick check

:::q[mid] Why doesn't my @Transactional method roll back?
Common causes: the exception is checked (set `rollbackFor = Exception.class`), the exception was caught inside the method, the call is a self-invocation, the method is private or final, the class is not a Spring bean, or a different transaction manager is in play. Check each in that order.
:::

:::q[mid] Is a singleton bean thread-safe?
Spring does nothing to make it thread-safe; it is shared by all request threads. Keep singletons stateless (dependencies only, `final` fields), and put per-request data in method locals or request-scoped beans. Shared mutable state needs proper concurrency control.
:::

:::q[senior] How does Spring create a proxy for a class without an interface, and what are the costs?
CGLIB generates a subclass at runtime that overrides non-final methods and delegates to an interceptor chain, then calls the target. Costs: a subclass per bean (Metaspace), the constructor of the target class may run twice in older versions (Objenesis avoids it now), `final` methods are not intercepted, and every advised call goes through the chain (small overhead). For GraalVM native images, proxies are generated ahead of time by Spring AOT.
:::

:::q[senior] How would you call a @Transactional(REQUIRES_NEW) method for each item in a loop inside the same class?
Self-invocation would not start new transactions. Move the per-item method into a separate bean (`ItemProcessor`) and call it through the injected reference, or use `TransactionTemplate` with `PROPAGATION_REQUIRES_NEW` explicitly inside the loop. Mention that each item then commits independently, so the outer method must handle partial success.
:::

:::note Tested
Source: `code/spring/MiniContainerDemo.java` (plain Java 21, no Spring needed).
:::
