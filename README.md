# pooplib

> Русская версия: [RU_README.md](RU_README.md)

A single-header object-oriented programming library for C23.

Classes are ordinary C structs whose first member is the parent object
(`Object` for a root class). Interfaces are ordinary structs of function
pointers. A class table is built lazily, once, from a link-time
`OOP_ClassDef`, and is immutable afterwards. Interface implementations are
copied from the parent class and can be overridden by derived classes.

Dispatch uses dense slot blocks. The run-time name registry assigns every
interface a base index in the class slot array; one interface block is laid
out as `[presence marker][method 0]...[method N-1]`. A lookup is one bounds
check, one marker check and one array load — no hashing and no probing,
independent of the number of interfaces in the program.

The registry lives in the single translation unit compiled with
`OOP_IMPLEMENTATION`. It can be built as a shared library (`liboop.so`) and
shared by class libraries and executables, so interface bases agree across
`.so`/executable boundaries.

## Requirements

- A GCC-compatible compiler with GNU C23 extensions (`-std=c23`):
  `__VA_OPT__`, statement expressions, `__attribute__`. The header is written
  and tested with GCC; Clang defines `__GNUC__` and is accepted by the check,
  but is not the reference compiler.
- `may_alias` is used for `Object` and the slot array.
- MSVC is not supported.
- With `-pedantic-errors`, use `-std=gnu23` (gcc >= 14) or `-std=gnu2x`,
  because `METHOD` / `TRY` / `CAST` use GNU statement expressions.

## Quick start

```c
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>

INTERFACE(IMovable) {
    void (*Move)(Object* self, double dx, double dy);
} IMovable;

CLASS(Point) {
    Object super;                 /* must be the first member */
    double x, y;
} Point;

static void PointMove(Object* self, double dx, double dy) {
    Point* p = (Point*)self;
    p->x += dx;
    p->y += dy;
}

CONSTRUCTOR(Point)(Point* self, double x, double y) {
    SUPER(Object, self);
    self->x = x;
    self->y = y;
}

VTABLE(Point) {
    PARENT(Object);
    *IMPLEMENT(IMovable) = (IMovable){ .Move = PointMove };
}

int main(void) {
    Point p;
    CONSTRUCT(Point, &p, 0.0, 0.0);

    printf("before: Point(%f, %f)\n", p.x, p.y);
    METHOD(&p, IMovable)->Move((Object*)&p, 3.0, 4.0);
    printf("after:  Point(%f, %f)\n", p.x, p.y);
    return 0;
}
```

`PARENT(Object)` copies the base class slots, including the default
`IObject` implementation. Without `PARENT`, a class has no inherited
interfaces — it is a new root.

## How dispatch works

`INTERFACE(Iface)` declares the interface struct and a per-TU cache for its
base index. The first use of the interface in a translation unit calls
`oop_iface_register(name, nmethods)`, which returns the base of its slot
block. The block layout is:

```text
slots[base]      presence marker
slots[base + 1]  method 0
slots[base + 2]  method 1
...
```

A class table is a dynamic array of slots:

```text
[IObject marker][Destructor][Equals][ToString]
[IMovable marker][Move]
...
```

`oop_lookup(c, base, n)` returns `&c->slots[base + 1]` only when the range is
in bounds and the marker is present. `METHOD` turns a missing implementation
into a panic; `GET_VTABLE` / `OOP_TRY` returns `NULL` instead.

The registry is **one per program**. It lives in the single translation unit
with `OOP_IMPLEMENTATION`. Every other unit calls `oop_iface_register` as an
ordinary external function, so the same interface name yields the same base
everywhere — across translation units and across `.so`/executable boundaries.
The registry also checks that all declarations of an interface agree on the
method count.

The per-TU base caches and the lazy class-table builder are **not
synchronized**: register interfaces and construct objects before sharing them
between threads.

## Inheritance and the object model

A derived class embeds its parent as the first member:

```c
CLASS(Point3) {
    Point super;   /* Point already starts with Object */
    double z;
} Point3;
```

Rules:

- The parent object must be the first member; `Object` must be first in a
  root class. This is what makes `Object*` and parent-class casts valid.
- `PARENT(Parent)` must be the first statement inside `VTABLE` and copies the
  parent's interface blocks. It is optional only for a root class.
- `SUPER(Parent, self, ...)` calls the parent constructor.
- `SUPER_METHOD(Class, Iface)` gets the implementation from the named class,
  including interfaces inherited by that class.
- `GET_SUPER_VTABLE` / `OOP_SUPER_TRY` is the non-fatal variant.
- `OOP_IS_A(obj, Class)` walks the class parent chain.
- `OOP_IS(obj, Iface)` checks whether the interface block is present.
- `OOP_CAST(Class, obj)` asserts `OOP_IS_A` and returns a typed pointer.

`Object` contains only a pointer to its class table:

```c
struct Object {
    const OOP_Class* cls;
};
```

The built-in `IObject` interface provides:

- `Destructor(Object*)` — default is a no-op;
- `Equals(Object*, Object*)` — default is identity; returns `bool`;
- `ToString(Object*, char*, size_t)` — `snprintf` semantics; default is
  `"Class@address"`.

`OOP_DESTROY(obj)` calls `Destructor`. `OOP_DELETE(obj)` calls `Destructor`
and then `oop_free`. Use `OOP_DELETE` for objects created with `OOP_NEW`;
use `OOP_DESTROY` for stack objects.

`OOP_NEW(Class, ...)` allocates zeroed memory with `oop_alloc`, sets the class
pointer, runs the constructor and returns a typed pointer.

## API

Short names are enabled unless `OOP_NO_SHORT_NAMES` is defined.

| Macro | Description |
|---|---|
| `OOP_CLASS(Name)` / `CLASS` | Declare `OOP_class_Name` and `typedef struct Name` |
| `OOP_INTERFACE(Name)` / `INTERFACE` | Declare the interface struct and its per-TU base cache |
| `OOP_CONSTRUCTOR(Class)` / `CONSTRUCTOR` | Constructor signature: `void OOP_Constructor_Class` |
| `OOP_VTABLE(Class)` / `VTABLE` | Define the class table builder |
| `OOP_PARENT(Parent)` / `PARENT` | Inherit the parent's slots; first inside `VTABLE` |
| `OOP_IMPLEMENT(Iface)` / `IMPLEMENT` | Writable interface block inside `VTABLE` |
| `OOP_CONSTRUCT(Class, self, ...)` / `CONSTRUCT` | Set the class pointer and call the constructor |
| `OOP_SUPER(Parent, self, ...)` / `SUPER` | Call the parent constructor |
| `OOP_NEW(Class, ...)` | Allocate a zeroed object, construct it, return `Class*` |
| `OOP_DESTROY(obj)` | Call `IObject::Destructor` |
| `OOP_DELETE(obj)` | Call `IObject::Destructor`, then `oop_free` |
| `OOP_METHOD(obj, Iface)` / `METHOD` | Checked dispatch; panics if not implemented |
| `OOP_TRY(obj, Iface)` / `GET_VTABLE` | Non-fatal dispatch; `NULL` if not implemented |
| `OOP_SUPER_METHOD(Class, Iface)` / `SUPER_METHOD` | Checked dispatch on a class, including inherited interfaces |
| `OOP_SUPER_TRY(Class, Iface)` / `GET_SUPER_VTABLE` | Non-fatal variant of `OOP_SUPER_METHOD` |
| `OOP_IS(obj, Iface)` | Is the interface implemented? |
| `OOP_IS_A(obj, Class)` | Is the object an instance of `Class` or a descendant? |
| `OOP_CAST(Class, obj)` | Checked cast; panics on mismatch |
| `OOP_CLASS_NAME(obj)` | Class name string |
| `OOP_SIZE(obj)` | Size of the concrete class |

`OOP_IMPLEMENT` returns a writable pointer to the interface block. Do not keep
that pointer across another `IMPLEMENT` call: the class table may be
reallocated while the class is being built.

Runtime helpers:

| Function | Description |
|---|---|
| `oop_alloc(size)` | Zeroed allocation; panics on OOM |
| `oop_free(ptr)` | Frees memory allocated by `oop_alloc` |
| `oop_ready(&OOP_class_Class)` | Build the class table if needed and return it |
| `oop_lookup(class, base, n)` | Low-level block lookup; returns `NULL` if absent |

## Error handling

A missing interface implementation or an allocation failure is a programming
error, not a recoverable run-time condition.

- `OOP_PANIC(...)` is printf-like and must not return. The default prints
  `file:line:function: message` to stderr and calls `abort()`.
- `OOP_ASSERT(cond, ...)` is used by checked dispatch and casts. It can be
  overridden, or compiled out by defining `OOP_NDEBUG`.
- `OOP_CHECK(cond, ...)` is internal and always on.
- `oop_panic_hook` can intercept the formatted message (for logging or
  `longjmp`-based tests) before the default handler aborts.

With `OOP_NDEBUG`, `METHOD` and `OOP_CAST` no longer verify anything. A missing
implementation then becomes undefined behaviour; use `GET_VTABLE` when an
interface is optional.

There is no `OOP_errno` / `OOP_strerror` channel.

## Shared libraries

Classes, constructors and class tables can live in a shared library while the
executable dispatches through the boundary. See `tests/shared_lib`
(`make shared_lib`) for the "usual dll" layout:

- `liboop.so` — the runtime: the single `OOP_IMPLEMENTATION` unit (interface
  registry, base `Object`, allocator). Every class library links against it;
- `libshape.so` — classes `Shape` / `Rect` / `Circle`, constructors and class
  tables, **without** `OOP_IMPLEMENTATION`;
- `main` — constructs `Rect` / `Circle` and dispatches across the boundary.

Interfaces queried from the executable but implemented only inside the class
library resolve correctly (`GET_VTABLE(...) -> non-NULL`); interfaces that
exist only on the executable side resolve to `NULL` (`ISecret` in the test).
Bases come from the shared registry, so all sides agree by construction.

`OOP_IMPLEMENTATION` must appear in exactly one translation unit per program.

## Build and run

Configuration lives in `config.mk`; the default `make` target builds and runs
the `figure` example.

```bash
make                 # same as: make figure
make figure          # inheritance, override, SUPER_METHOD, OOP_NEW/OOP_DELETE
make point           # minimal interface implementation
make ast             # expression tree: composite, recursive METHOD, Equals/ToString
make rpg             # battle simulation: multi-level inheritance, SUPER_METHOD, GET_VTABLE
make logger          # decorators: composition, delegation, resource-owning destructor
make state_machine   # finite state machine with polymorphic state changes
make events          # event bus / observer pattern
make multi_tu        # cross-TU dispatch; interfaces declared in different orders
make shared_lib      # runtime liboop.so + classes libshape.so, dispatch from the exe
make bench           # C vs C++ dispatch benchmark
make iface_scale     # dispatch cost vs number of interfaces (K_LIST="1 10 100 1000")
make clean
```

Useful overrides:

```bash
make CC=clang
make STD=gnu23 CXXSTD=c++17
make DEBUG=0          # adds -DNDEBUG -DOOP_NDEBUG
make K_LIST="1 100" iface_scale
```

To use the library in your own project, define `OOP_IMPLEMENTATION` in exactly
one `.c` file and include `oop.h` normally everywhere else.

## Benchmark

`make bench` compiles a 1-billion-iteration dispatch loop in C (via `oop.h`)
and in C++ (virtual methods) and prints nanoseconds per call. On gcc 15.3,
`-O2`:

```text
C (oop.h):       ~2.6 ns/call
C++ (virtual):   ~1.9 ns/call
```

Numbers vary with compiler, CPU and frequency scaling; compare the two runs
from the same invocation.

## Interface count vs dispatch speed

`make iface_scale` generates a program with K interfaces (K = 1, 10, 100,
1000 by default, adjustable with `K_LIST`). One class implements all K; the
test measures `METHOD` dispatch for a middle interface, the last interface,
and a class that implements only the last one.

Because the class table is a dense slot array, lookup cost does not depend on
K: one bounds check, one marker check and one array load. The printed slot
count is the table **capacity**, rounded up to a power of two. `IObject` uses
3 methods + 1 marker; each generated interface uses 1 method + 1 marker, so
the needed size is `2K + 4`.

| K interfaces | slots in class table (incl. IObject) | gcc ns/call |
|---|---|---|
| 1 | 8 | 2.6–3.0 |
| 10 | 32 | 2.6–3.1 |
| 100 | 256 | 2.6–3.1 |
| 1000 | 2048 | 2.6–3.0 |

Sources: `tests/iface_scale/gen.sh` (program generator) and
`tests/iface_scale/run.sh` (runner).

## Repository layout

```text
oop.h                 single-header library
config.mk             toolchain, flags and directory configuration
makefile              build/run targets
example/              small runnable examples
tests/multi_tu/       cross-translation-unit dispatch test
tests/shared_lib/     runtime + class library across .so boundaries
tests/iface_scale/    interface-count scaling test
tests/c_test.c        C side of the benchmark
tests/cpp_test.cpp    C++ virtual-call baseline
```
