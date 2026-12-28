# Generics and type erasure in depth

[Language core](#java-core-page) covers the everyday rules: PECS, invariance and what erasure forbids. This page covers what the compiler generates, how frameworks recover types at runtime, and where generics stop protecting you.

## What erasure does

The compiler checks types, then replaces each type parameter with its bound (`Object` if it has none), inserts casts where values come out, and adds **bridge methods** where erasure would break overriding.

| Source | After erasure |
|---|---|
| `List<String> xs; String s = xs.get(0);` | `List xs; String s = (String) xs.get(0);` |
| `<T extends Comparable<T>> T max(List<T> l)` | `Comparable max(List l)` |
| `class Name implements Comparable<Name>` | `compareTo(Name)` plus a bridge `compareTo(Object)` that casts and delegates |

Bridge methods are why reflection sometimes shows a method twice; filter with `Method.isBridge()`.

**Why erasure at all?** Compatibility. Java 5 had to let generic code and older raw code share the same class files and libraries. The price is no generic type information on objects, and no `List<int>`.

## Reifiable types

A type is reifiable if the JVM knows it completely at runtime: `String`, `int[]`, raw `List`, `List<?>`. `List<String>` and `T` are not. Only reifiable types work with `instanceof` in general, array creation and `catch`.

## What survives erasure

Objects do not know their type arguments, but **declarations** do: the class file keeps generic signatures of fields, methods and superclasses. An anonymous subclass therefore captures its type argument. This is how Jackson's `TypeReference` and Spring's `ParameterizedTypeReference` work.

```java
/** An anonymous subclass records its type argument in the class file, so it survives erasure. */
abstract static class TypeRef<T> {
    final Type type = ((ParameterizedType) getClass().getGenericSuperclass()).getActualTypeArguments()[0];
}
static String capturedType() { return new TypeRef<List<String>>() {}.type.getTypeName(); }
```

`capturedType()` returns `java.util.List<java.lang.String>`. Note the `{}` at the call site: without it there is no subclass and nothing is recorded.

## Heap pollution

A variable of a parameterised type can end up referring to an object that does not match it. The failure appears later, at a hidden cast in innocent code.

```java
@SuppressWarnings({"unchecked", "rawtypes"})
static boolean heapPollution() {
    List<Integer> ints = new ArrayList<>();
    ((List) ints).add("oops");                           // raw type: compiles with a warning, no runtime check
    try { Integer i = ints.get(0); return false; }       // the hidden cast fails here, far from the cause
    catch (ClassCastException e) { return true; }
}
```

- Treat every **unchecked** warning as a possible `ClassCastException`. Suppress it on the smallest scope, with a comment that says why it is safe.
- Generic varargs (`T... items`) create an array of a non-reifiable type. `@SafeVarargs` is a promise that the method only reads the array and never exposes it.
- `Collections.checkedList(list, Integer.class)` finds the culprit while debugging, because it checks on insertion.

## Typesafe containers and wildcard capture

```java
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
```

`Context` holds values of many types without a single cast in calling code. The limit is erasure again: `List<String>.class` does not exist, so it cannot tell a list of strings from a list of integers.

`swapFirstTwo(List<?>)` cannot call `set` directly, because the compiler does not know what `?` is. The private helper gives that unknown type a name.

## Choosing a signature

| You want to | Write |
|---|---|
| Only read elements as `T` | `Collection<? extends T>` |
| Only add `T` elements | `Collection<? super T>` |
| Read and write | `Collection<T>` |
| Not care about the element type | `Collection<?>` |
| Relate two parameters, or a parameter and the result | A type parameter `<T>` |

Do not use a wildcard as a **return type**: it forces every caller to deal with it.

A recursive bound (`<T extends Comparable<? super T>>`) says "T can be compared with itself or with a supertype". The same trick gives a fluent builder hierarchy: `abstract class Builder<B extends Builder<B>> { abstract B self(); }`, so that a subclass builder returns its own type from inherited methods.

## Quick check

:::q[mid] What is the difference between `List<Object>`, `List<?>` and raw `List`?
`List<Object>` accepts any element, but a `List<String>` cannot be assigned to it. `List<?>` accepts any list, but you can only read `Object` from it and add nothing except `null`. Raw `List` accepts everything and turns off checking, so it exists only for old code.
:::

:::q[mid] Why can't you overload `print(List<String>)` and `print(List<Integer>)`?
Both erase to `print(List)`, so the class would have two methods with the same signature. Give them different names, or take a type token.
:::

:::q[senior] Jackson returns `List<LinkedHashMap>` instead of `List<Order>`. Why?
`mapper.readValue(json, List.class)` only tells Jackson "a List". The element type was erased, so it uses its default for JSON objects, a map. The error appears later as a `ClassCastException` in your code: heap pollution. Pass `new TypeReference<List<Order>>() {}`, whose anonymous subclass keeps the element type in its generic superclass signature.
:::

:::q[senior] Why are arrays covariant and generics invariant?
Arrays predate generics. Covariance let methods like `sort(Object[])` accept any array, and arrays check each store at runtime (`ArrayStoreException`). Generics have no runtime type to check, so allowing `List<Integer>` where `List<Number>` is expected would be unsound: someone could add a `Double`. Wildcards give variance back safely, by limiting what you can do with the list.
:::

:::note Tested
The code on this page comes from `LanguageDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official references:** [Generics on dev.java](https://dev.java/learn/generics/) and the [Java Language Specification, SE 25](https://docs.oracle.com/javase/specs/jls/se25/html/) (4.6 erasure, 4.7 reifiable types).
