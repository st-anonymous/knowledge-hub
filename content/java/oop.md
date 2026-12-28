# Objects, classes and dispatch

These questions look like warm-ups, and that is why they catch people out: which overload runs, what order a class initialises in, whether Java passes references, and when an interface beats an abstract class. Know the rule and be able to predict the output.

## Java is always pass-by-value

The value passed for an object is a **copy of the reference**. A method can change the object it points to, but it cannot make the caller's variable point somewhere else.

```java
static void reassign(StringBuilder sb) { sb = new StringBuilder("new"); }   // changes only the local copy
static void mutate(StringBuilder sb)   { sb.append("!"); }                  // changes the shared object
```

Calling both on `new StringBuilder("old")` leaves the caller with `"old!"`: the reassignment is lost, the mutation is not.

## Overriding, overloading and hiding

| Feature | Chosen by | When |
|---|---|---|
| Overridden instance method | Runtime type of the object | Runtime (virtual dispatch) |
| Overloaded method | Declared types of the arguments | Compile time |
| Field access | Declared type of the reference | Compile time |
| Static method | Declared type (hidden, not overridden) | Compile time |

```java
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
```

Overriding rules: the signature must match, the return type may be narrower (covariant), access may be wider but not narrower, and checked exceptions may only be the same or narrower. `private`, `static` and `final` methods are not overridden. Always write `@Override`: without it, a typo in the signature silently creates an overload.

:::tip The classic trap
`equals(Point other)` is an **overload** of `equals(Object)`, so `HashMap` and `List.contains` never call it. `@Override` turns that bug into a compile error.
:::

## Initialisation order

```java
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
```

`new Derived()` for the first time logs: `base static`, `derived static`, `base init`, `base ctor`, `hook sees null`, `derived init`, `derived ctor`.

1. Static fields and static blocks, superclass first, once per class loader.
2. Superclass instance fields and initialiser blocks, then its constructor body.
3. Subclass instance fields and blocks, then its constructor body.

`hook` sees `null` because the subclass field has not been assigned yet. The rule that follows: **never call an overridable method from a constructor**. Java 25 lets you put statements before `super(...)` (flexible constructor bodies), which allows a subclass to validate arguments and set its own fields first.

## Interface or abstract class?

| | Interface | Abstract class |
|---|---|---|
| Inheritance | A class can implement many | A class can extend one |
| State | Constants only | Instance fields |
| Constructors | No | Yes |
| Methods | Abstract, `default`, `static`, `private` | Any, with any access |
| Use for | A capability or a contract | Shared state and a template method |

Start with an interface. Add an abstract class only when several implementations share state or a fixed algorithm skeleton. If two interfaces supply the same `default` method, the class must override it and may pick one with `A.super.method()`. A method inherited from a class always beats an interface default.

## Nested classes

| Kind | Holds a reference to the outer object | Use |
|---|---|---|
| Static nested | No | Helpers, builders, nodes: the default choice |
| Inner (non-static) | Yes (since JDK 18, `javac` drops it if unused) | Rarely; needs the outer instance's state |
| Local / anonymous | Yes, in an instance context when it uses the outer object | One-off implementations with several methods |
| Lambda | Only if it uses `this` or an instance member | One-off implementations of a functional interface |

A long-lived inner class instance keeps its outer object alive, which is a common leak. Make nested classes `static` unless they need the outer instance.

## Enums are classes

Each constant is a singleton object that can have fields, a constructor and its own method bodies. That makes an enum the shortest strategy pattern in Java.

```java
enum Op implements IntBinaryOperator {
    ADD("+") { public int applyAsInt(int a, int b) { return a + b; } },
    MUL("*") { public int applyAsInt(int a, int b) { return a * b; } };
    private static final Map<String, Op> BY_SYMBOL =
        Arrays.stream(values()).collect(Collectors.toMap(o -> o.symbol, o -> o));
    final String symbol;
    Op(String symbol) { this.symbol = symbol; }
    static Optional<Op> of(String symbol) { return Optional.ofNullable(BY_SYMBOL.get(symbol)); }
}
```

- Compare with `==`; use `EnumMap` and `EnumSet` as they are backed by an array and a bit vector.
- Never persist `ordinal()`: inserting a constant in the middle changes the meaning of old rows. Store the name or an explicit code.
- An enum with one constant is the safest singleton: serialization and reflection cannot create a second instance.

## Copying objects

Avoid `clone()`: it skips constructors, copies shallowly and forces a cast and a checked exception. Use a copy constructor, a static factory (`List.copyOf`) or a record. State whether a copy is shallow (shares nested objects) or deep.

## Quick check

:::q[mid] Is Java pass-by-reference for objects?
No, it is always pass-by-value. For objects, the value is the reference, and it is copied. The method can mutate the shared object, but assigning a new object to the parameter has no effect on the caller. That is why a `swap(a, b)` method cannot work in Java.
:::

:::q[mid] `Animal a = new Dog()`: which `feed` overload does `feed(a)` call, `feed(Animal)` or `feed(Dog)`?
`feed(Animal)`. Overloads are resolved at compile time from the declared types of the arguments. Only the receiver of a method call (`a.speak()`) is dispatched on its runtime type. If you need behaviour by argument type, use an overridden method, a visitor, or a pattern-matching `switch`.
:::

:::q[mid] Can a static method be overridden?
No. A subclass can declare a static method with the same signature, which hides the parent's. The version called depends on the declared type, not the object. Call static methods through the class name so that this is obvious.
:::

:::q[senior] Why is calling an overridable method from a constructor dangerous?
The superclass constructor runs before the subclass fields are initialised, so the overriding method sees `null` or zero values, even for `final` fields. It can also leak `this` to other threads before construction finishes, which removes the final-field visibility guarantee in the [memory model](#java-jmm). Use a static factory that constructs the object and then calls the method.
:::

:::q[senior] Default methods let interfaces carry behaviour. When do you still need an abstract class?
When implementations share mutable state, need constructor enforcement, or need `protected` members. Default methods were added so that interfaces could evolve without breaking implementers (`Collection.stream()`), not to replace base classes. In new designs, an interface plus a composed helper object is usually more flexible than an abstract class.
:::

:::note Tested
The code on this page comes from `LanguageDemo.java` (Java 25) in the hub's `code/java` folder, whose `main` checks every snippet.
:::

**Official reference:** [Java Language Specification, SE 25](https://docs.oracle.com/javase/specs/jls/se25/html/) (chapter 8 for classes, 12.5 for instance creation, 15.12 for method resolution).
