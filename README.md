# pooplib

> Русская версия: [RU_README.md](RU_README.md)

A single header C library for object-oriented programming. Class vtables are
plain arrays: every interface gets a weak sentinel byte placed into the
linker-built `oop_ifaces` section, and the sentinel's offset within that
section is the interface's id — identical in every translation unit
regardless of include order. Dispatch is one array load + one indirect call
(~2.3 ns/call). Requires GCC/Clang with a GNU-compatible linker
(GNU ld/gold/lld); MSVC is not supported.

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

`make bench` compiles a 1 billion iteration vtable dispatch loop in both C (oop.h) and C++ (virtual methods) and prints nanoseconds-per-call.

## Interface count vs dispatch speed

`make iface_scale` generates programs with K interfaces (K = 1, 10, 100, 1000, adjustable via `K_LIST="1 100 2000"`), where a class implements all K of them, and measures `METHOD` dispatch time. The vtable size is fixed by the whole program: it equals the number of interfaces in the binary + 1 slot for `IObject`. Sources: `tests/iface_scale/gen.sh` (program generator), `tests/iface_scale/run.sh` (runner). Compiler override: `make CC=clang iface_scale`.

Result: dispatch speed does **not** depend on the number of interfaces. Every measurement is flat at ~2.2–3.0 ns/call from K = 1 to K = 1000 — the jitter between runs sits inside the noise band of the same interface (see K = 1, where `all->mid` and `all->last` time the *same* interface `I0` and still differ by ~0.3 ns). The interface id is a compile-time constant (offset of the weak sentinel inside the `oop_ifaces` section), so a call is one array load + one indirect call; interface count never enters the hot path.

| K interfaces | vtable slots (incl. IObject) | gcc ns/call | clang ns/call |
|---|---|---|---|
| 1 | 2 | 2.6–3.0 | 2.2–2.6 |
| 10 | 11 | 2.2–2.7 | — |
| 100 | 101 | 2.2–2.7 | 2.4–2.7 |
| 1000 | 1001 | 2.2–2.7 | 2.4–2.8 |