# pooplib

> Русская версия: [RU_README.md](RU_README.md)

A single header C library for object-oriented programming. Every interface
gets a numeric id, and a class vtable maps interface id -> interface
implementation.

An interface id is assigned at run time by the one-per-program name registry
(`oop_iface_register`), which lives in the single translation unit compiled
with `OOP_IMPLEMENTATION` — optionally built as its own shared library (the
"usual dll" pattern, see `tests/shared_lib`). Ids are dense (0, 1, 2, ...) in
registration order, so a class vtable is a plain dynamic array indexed by id:
dispatch is one array load + one indirect call, no hashing, no probing
(~2.6–3.1 ns/call on gcc/clang -O2). Every unit asks the same registry, so the
same name yields the same id across translation units and across
executable / shared-object boundaries — classes can live in `.so` libraries
while the program dispatches `METHOD` / `GET_VTABLE` through them.

Requires GCC/Clang; MSVC is not supported.

## Quick Start

```c
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>

// just struct
INTERFACE(IMovable) {
    void (*Move)(Object*, double dx, double dy);
} IMovable;

// just struct
CLASS(Point) {
    Object super;
    double x, y;
} Point;

void PointMove(Point* self, double dx, double dy) {
    self->x += dx;
    self->y += dy;
}

CONSTRUCTOR(Point)(Point* self, double x, double y); // definition
CONSTRUCTOR(Point)(Point* self, double x, double y) { // implimentation
    SUPER(Point, Object, self);
    self->x = x;
    self->y = y;
}

// VTABLE is function implement it once in a ".c" file
VTABLE(Point) {
    *IMPLEMENT(IMovable) = (IMovable){ .Move=(void (*)(Object*,double,double))PointMove };
}

int main() {
    Point p;
    CONSTRUCT(Point, &p, 0.0, 0.0);
    printf("before move: Point(%f, %f)\n", p.x, p.y);
    METHOD(&p, IMovable)->Move((Object*)&p, 3.0, 4.0);
    printf("after move: Point(%f, %f)\n", p.x, p.y);
    return 0;
}
```

## Interface ids

Every interface has a numeric id used to address its slot in a class vtable.
The id is assigned at run time by `oop_iface_register(name)`: the first unit
that uses an interface (via `IMPLEMENT`, `METHOD` or `GET_VTABLE`) asks the
registry for the name -> id mapping. Ids are dense in registration order, so
they never collide and need no probing. Each translation unit caches the id of
every interface it uses in a per-TU static declared by `INTERFACE`, so the
registry is consulted once per interface per unit — dispatch itself is one
bounds check + one array load.

The registry must be **one per program**. It lives in the single translation
unit with `OOP_IMPLEMENTATION`. Nothing else needs it: every other unit calls
`oop_iface_register` through the normal symbol, so the same interface name
yields the same id everywhere — across translation units and across `.so`/exe
boundaries, no linker cooperation beyond an ordinary function call.

```c
// quick example: the "usual dll" layout
// liboop.c   -> #define OOP_IMPLEMENTATION / #include "oop.h"  -> liboop.so
// shape.c    -> classes/constructors/vtables, links against liboop.so
// main.c     -> dispatches METHOD/GET_VTABLE through the boundary
```

The registry and the per-TU caches are **not synchronized**: register
interfaces / construct objects before sharing them between threads.

## Class libraries (shared objects)

Classes, constructors and vtables can live in a shared library while the
executable dispatches `METHOD` / `GET_VTABLE` across the boundary. See
`tests/shared_lib` (`make shared_lib`) for the "usual dll" layout:

- `liboop.so` — the runtime: the single `OOP_IMPLEMENTATION` unit (interface
  registry + base `Object`). Any class library links against it;
- `libshape.so` — classes `Shape`/`Rect`/`Circle`, constructors and vtables,
  **no** `OOP_IMPLEMENTATION`;
- `main` — the executable, constructs `Rect`/`Circle` and dispatches
  cross-boundary.

Interfaces queried from the executable but implemented only inside the class
library resolve correctly (`GET_VTABLE(...) -> non-NULL`), and interfaces that
exist only on the executable side resolve to `NULL` (`ISecret` in the test).
Ids come from the shared registry, so all sides agree by construction — a
class library can even be built against `liboop.so` without knowing who the
exe is.

## Run

```bash
make figure     # build and run example/figure.c (inheritance, override, SUPER_METHOD)
make point      # build and run example/point.c
make multi_tu   # cross-TU dispatch test (interfaces declared in different orders)
make ast        # expression tree calculator (Composite, recursive METHOD, Equals/ToString overrides, destructor chain)
make rpg        # battle simulation (multi-level inheritance, SUPER_METHOD, heterogeneous Object* array, GET_VTABLE)
make logger     # logger with decorators (composition & delegation, FileWriter destructor releases FILE*)
make state_machine  # finite state machine (runtime polymorphic state swap, ToString override)
make events     # event bus / observer pattern (unrelated classes behind one interface, attach/detach)
make shared_lib # runtime liboop.so + classes libshape.so, METHOD/GET_VTABLE dispatched from the exe across the boundary
make bench      # C vs C++ vtable dispatch benchmark
```

### Using the library

```c
#define OOP_IMPLEMENTATION
#include "oop.h"
```

All other files that need the OOP macros just `#include "oop.h"` without the define.

## API

| Macro | Description |
|---|---|
| `CLASS(Name)` | Declare a class struct |
| `INTERFACE(Name)` | Declare an interface (set of virtual methods) |
| `CONSTRUCTOR(Class)(...)` | Define a constructor |
| `CONSTRUCT(Class, ptr, ...)` | initialize an object |
| `VTABLE(Class)` | Define the vtable for a class |
| `SUPER(Class, Parent, self, ...)` | Call parent constructor inside a constructor |
| `IMPLEMENT(Interface)` | Register an interface implementation in a vtable |
| `METHOD(obj, Interface)` | Get the interface implementation to call a method (fail-fast: aborts if not implemented) |
| `SUPER_METHOD(Class, Interface)` | Get the parent class's implementation of an interface (fail-fast) |
| `GET_VTABLE(obj, Interface)` | Non-fatal lookup: the interface struct pointer or `NULL` |
| `GET_SUPER_VTABLE(Class, Interface)` | Non-fatal lookup on a class vtable: pointer or `NULL` |

## Error handling (fail-fast)

A missing interface implementation or an allocation failure is a programming
error, not a recoverable runtime condition. `METHOD`, `SUPER_METHOD` and
`IMPLEMENT` print a diagnostic to stderr and call `abort()`. There is no
`OOP_errno` / `OOP_strerror` channel to check. When you need to test whether
an interface is implemented, use `GET_VTABLE` / `GET_SUPER_VTABLE` — they
return `NULL` instead of aborting.

All objects inherit from `Object` (which holds `vTable` and `size`). The built-in `IObject` interface provides `Destructor`, `Equals`, and `ToString`. `Equals` defaults to object identity — classes that need value equality must override it (a raw `memcmp` would compare uninitialized struct padding).

## Benchmark

`make bench` compiles a 1 billion iteration vtable dispatch loop in both C
(oop.h) and C++ (virtual methods) and prints nanoseconds-per-call:

```
C ~2.7 ns (gcc) / ~3.0 ns (clang)     C++ ~1.9 ns
```

## Interface count vs dispatch speed

`make iface_scale` generates programs with K interfaces (K = 1, 10, 100, 1000,
adjustable via `K_LIST="1 100 2000"`), where a class implements all K of them,
and measures `METHOD` dispatch time. Ids are dense, so the vtable is a plain
dynamic array indexed by id: a lookup is one bounds check + one array load
regardless of K — no hashing, no probing. The printed slot count is the array
capacity (powers of two: 8, 16, 128, 1024). Sources:
`tests/iface_scale/gen.sh` (program generator), `tests/iface_scale/run.sh`
(runner). Compiler: `make CC=clang iface_scale`.

Result: dispatch is flat across K — the array shape keeps the whole-program
interface count out of the hot path.

| K interfaces | vtable slots (incl. IObject) | gcc ns/call | clang ns/call |
|---|---|---|---|
| 1 | 8 | 2.6–3.2 | 2.6–3.4 |
| 10 | 16 | 2.6–3.0 | 2.6–3.4 |
| 100 | 128 | 2.6–3.0 | 2.6–3.4 |
| 1000 | 1024 | 2.6–3.0 | 2.6–3.5 |