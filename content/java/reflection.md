# Annotations, reflection and proxies

Spring, Hibernate, JUnit and Jackson are built on three features: annotations that mark code, reflection that reads and calls it, and proxies that wrap it. Know these and most "framework magic" questions become simple.

## Annotations do nothing by themselves

An annotation is metadata. Something has to read it.

| Retention | Kept until | Read by |
|---|---|---|
| `SOURCE` | Compilation | The compiler and annotation processors (`@Override`, Lombok) |
| `CLASS` (**default**) | Class file, not visible at runtime | Bytecode tools |
| `RUNTIME` | Runtime | Reflection (Spring, JPA, JUnit) |

If your custom annotation "is not found", you probably forgot `@Retention(RUNTIME)`.

A small Bean Validation in 20 lines:

```java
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
```

`@Inherited` applies only to annotations on classes, not to methods or interfaces. Spring goes further with **meta-annotations**: `@Service` is itself annotated with `@Component`, and Spring's own lookup code follows that chain. Plain reflection does not.

## Reflection

`Class<?>` is the entry point: `obj.getClass()`, `Order.class` or `Class.forName(name)`.

| Call | Returns |
|---|---|
| `getMethods()` | Public methods, including inherited ones |
| `getDeclaredMethods()` | All methods of this class only, including private |
| `setAccessible(true)` | Skips access checks, if the module allows it |

**Costs:** no compile-time checking, slower calls (the JIT cannot always inline them), and wrapped exceptions (`InvocationTargetException`). Frameworks scan once at startup, cache `Method` objects or method handles, and then call those.

**Modules:** since Java 17 you cannot open JDK internals with a command-line switch for everything; `setAccessible` on them throws `InaccessibleObjectException`. The narrow escape hatch is `--add-opens java.base/java.lang=ALL-UNNAMED`. Your own named modules must `opens` a package for frameworks to reflect on it.

**Final fields:** deep reflection can still change a non-static `final` field of an ordinary class in Java 25, but not of a record. Do not rely on it: it breaks the visibility guarantee and JIT assumptions. Serialisers and injectors should use constructors instead.

**Method handles** (`MethodHandles.lookup()`) check access once, when they are looked up. The JIT can optimise one held in a `static final` field almost like a direct call. `VarHandle` does the same for fields; see [atomics](#java-atomics-page).

## Dynamic proxies

A proxy implements the same interface as your object, and runs extra code around each call.

```java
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
```

```mermaid
sequenceDiagram
  participant C as Caller
  participant P as Proxy
  participant T as Target
  C->>P: greet("Ada")
  P->>P: before advice
  P->>T: greet("Ada")
  T-->>P: result
  P->>P: after advice
  P-->>C: result
```

| | JDK proxy | Subclass proxy (CGLIB, Byte Buddy) |
|---|---|---|
| Needs | An interface | A non-final class |
| Mechanism | Implements the interface | Generates a subclass and overrides methods |
| Cannot intercept | Methods not on the interface | `final` and `private` methods |
| Used by | Spring Data repositories, Feign clients | Spring Boot's default for `@Transactional` and `@Async`, Hibernate lazy entities, Mockito |

Both share one limit: a call through `this` never passes through the proxy. That is the self-invocation problem in [Spring Core](#spring-di-page).

## Where code can be generated

| Stage | Technique | Example |
|---|---|---|
| Compile time | Annotation processor | MapStruct, Dagger, Lombok |
| Load time | Java agent (`Instrumentation`) | OpenTelemetry agent, JaCoCo, AspectJ weaving |
| Runtime | Proxies, bytecode generation | Spring AOP, Hibernate, Mockito |

The industry is moving work **from runtime to build time** (Spring AOT, Quarkus, Micronaut), because it starts faster and suits GraalVM native images, where reflection must be declared in advance.

:::note Annotation processing is opt-in now
Since JDK 23, `javac` no longer runs annotation processors just because they are on the class path. Configure the processor path in Maven or Gradle, or pass `-proc:full`. This is a common cause of "Lombok stopped generating getters" after an upgrade.
:::

## Quick check

:::q[mid] How does Spring know which classes to turn into beans?
Component scanning reads the class files in the base packages and looks for `@Component`, directly or as a meta-annotation (`@Service`, `@Repository`, `@Controller`). It registers a bean definition for each, then creates them by calling constructors through reflection. After that, bean post-processors may replace a bean with a proxy.
:::

:::q[mid] Why does an exception thrown through `Method.invoke` look different?
The target's exception is wrapped in `InvocationTargetException`. Call `getCause()` to get the original. A proxy that forgets to unwrap it makes callers see `UndeclaredThrowableException` instead of the exception they are trying to catch.
:::

:::q[senior] JDK proxy or CGLIB: what difference does it make in practice?
With a JDK proxy, the bean can only be injected by its interface; asking for the concrete class fails. With a subclass proxy both work, but `final` classes and methods are not intercepted, and a final method called on the proxy runs on an object whose fields were never injected, which often shows up as a `NullPointerException`. Neither handles self-invocation.
:::

:::q[senior] Is reflection slow? Would you avoid it in a request path?
Looking up members is the slow part: scanning and copying `Method` objects on each request adds up. A cached `Method` or method handle costs little next to any I/O. So reflect at startup, cache, and measure. The stronger reasons to avoid it are lost type safety, broken refactoring, module access and native image support.
:::

:::note Tested
The code on this page comes from `LanguageDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official references:** [JDK Migration Guide](https://docs.oracle.com/en/java/javase/25/migrate/index.html) (strong encapsulation, annotation processing) and [Java Core Libraries guide](https://docs.oracle.com/en/java/javase/25/core/index.html).
