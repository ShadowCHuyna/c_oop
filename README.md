# pooplib

> Русская версия: [RU_README.md](RU_README.md)

A single header C library for object-oriented programming. Every interface
gets a stable numeric id, and a class vtable maps interface id -> interface
implementation.

The id of an interface is the FNV-1a 64 hash of its name, folded at compile
time, so dispatch embeds the id as an immediate and never hashes at run time.
The same name yields the same id in every translation unit and across
executable / shared-object boundaries — with no linker machinery involved, a
class can live in a `.so` while the program dispatches `METHOD` / `GET_VTABLE`
through it. Dispatch is one open-addressed table probe (bucket = id & mask,
load <= 25%) + one indirect call (~3.0–3.5 ns/call on gcc/clang -O2).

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

Every interface has a numeric id used to address its slot in a class vtable:
the FNV-1a 64 hash of the interface name, evaluated at compile time by an
unrolled constant chain (`OOP_HASH_0..OOP_HASH_64`, one step expands the
previous accumulator exactly once, so the whole chain is a constant expression
of linear size that gcc/clang fold into an immediate). Dispatch therefore
embeds the id as an immediate and never hashes at run time; the same name
yields the same id in every translation unit and link unit — no linker
cooperation needed. Keep interface names at most 64 chars (longer names
collide by prefix).

An interface name is hashed as if zero-padded to 65 bytes, so a plain function
call would not help: gcc refuses to fold a string walk into a constant inside a
loop with an indirect call, and would rehash on every dispatch. The macro
chain sidesteps this.

## Class libraries (shared objects)

Classes, constructors and vtables can live in a shared library while the
executable dispatches `METHOD` / `GET_VTABLE` across the boundary. See
`tests/shared_lib` (`make shared_lib`): `shape.h` declares interfaces and
classes, `shape.c` compiles `libshape.so` (with `OOP_IMPLEMENTATION`), and
`main.c` links against it, constructs `Rect`/`Circle` and dispatches
cross-boundary. A `.so`-only interface queried from the executable correctly
resolves to `NULL`.

Ids are name-derived, so both sides agree with no linker cooperation — this is
what makes a `.so`/exe split work out of the box.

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
make shared_lib # classes/constructors/vtables in libshape.so, METHOD/GET_VTABLE dispatched from the exe across the boundary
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
C ~3.4 ns (gcc) / ~3.0 ns (clang)     C++ ~1.9 ns
```

## Interface count vs dispatch speed

`make iface_scale` generates programs with K interfaces (K = 1, 10, 100, 1000,
adjustable via `K_LIST="1 100 2000"`), where a class implements all K of them,
and measures `METHOD` dispatch time. The vtable is an open-addressed table kept
at load <= 25% (bucket = id & mask), so a lookup is one probe plus one id
verification regardless of K. Sources: `tests/iface_scale/gen.sh` (program
generator), `tests/iface_scale/run.sh` (runner). Compiler:
`make CC=clang iface_scale`.

Result: dispatch is flat across K — the vtable shape keeps the whole-program
interface count out of the hot path.

| K interfaces | vtable slots (incl. IObject) | gcc ns/call | clang ns/call |
|---|---|---|---|
| 1 | 2 | 3.3–4.5 | 3.0–3.3 |
| 10 | 11 | 3.3–4.7 | 3.0–4.3 |
| 100 | 101 | 3.3–4.5 | 3.0–3.4 |
| 1000 | 1001 | 3.3–4.5 | 3.4–4.1 |