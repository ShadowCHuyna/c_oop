# pooplib

A header-only C library for object-oriented programming — single inheritance, virtual method dispatch via hash-table vtables, and interface-based polymorphism.

Requires GCC or Clang (uses statement expressions, `__builtin_expect`, `__COUNTER__`).

## Quick Start

```c
#define OOP_IMPLEMENTATION
#include "oop.h"

INTERFACE(IMovable) {
    void (*Move)(Object*, double dx, double dy);
};

CLASS(Point) {
    Object super;
    double x, y;
};

void PointMove(Point* self, double dx, double dy) {
    self->x += dx;
    self->y += dy;
}

CONSTRUCTOR(Point)(Point* self, double x, double y) {
    SUPER(Point, Object, self);
    self->x = x;
    self->y = y;
}

VTABLE(Point) {
    *IMPLEMENT(IMovable) = (IMovable){ .Move=(void (*)(Object*,double,double))PointMove };
}

int main() {
    Point p;
    CONSTRUCT(Point, &p, 0.0, 0.0);
    METHOD(&p, IMovable)->Move((Object*)&p, 3.0, 4.0);
}
```

## Building

```bash
make            # build libpooplib.a, libpooplib.so, and pooplib.tar.gz
make basic      # build and run example/basic.c
make bench      # C vs C++ vtable dispatch benchmark
make clean      # remove build/
```

Compiler: `gcc` with `-std=c11 -Wall -Wextra -O2 -g -fPIC`.

### Using the library

**Option 1 — header-only.** In exactly one `.c` file:

```c
#define OOP_IMPLEMENTATION
#include "oop.h"
```

All other files that need the OOP macros just `#include "oop.h"` without the define.

**Option 2 — linked.** Use the prebuilt `libpooplib.a` or `libpooplib.so`:

```bash
gcc myapp.c -I /path/to/pooplib -L build/bin -lpooplib -Wl,-rpath=build/bin -o myapp
```

## API

| Macro | Description |
|---|---|
| `CLASS(Name)` | Declare a class struct |
| `INTERFACE(Name)` | Declare an interface (set of virtual methods) |
| `CONSTRUCTOR(Class)(...)` | Define a constructor body |
| `CONSTRUCT(Class, ptr, ...)` | initialize an object |
| `VTABLE(Class)` | Define the vtable for a class |
| `SUPER(Class, Parent, self, ...)` | Call parent constructor inside a constructor |
| `IMPLEMENT(Ifc)` | Register an interface implementation in a vtable |
| `METHOD(obj, Ifc)` | Get the vtable for a given interface on an object |
| `SUPER_METHOD(Class, Ifc)` | Get the parent class's implementation of an interface |

All objects inherit from `Object` (which holds `vTable` and `size`). The built-in `IObject` interface provides `Destructor`, `Equals`, and `ToString`.

### Error handling

Global `OOP_errno` and `OOP_strerror[256]` are set on vtable/method lookup failures. Check them after `CONSTRUCT` or `METHOD` calls in production code.

### Custom allocators

Override `OOP_MALLOC`, `OOP_CALLOC`, `OOP_REALLOC` before including `oop.h` to use a custom allocator.

## Benchmark

`make bench` compiles a 1 billion iteration vtable dispatch loop in both C (oop.h) and C++ (virtual methods) at `-O3` and prints nanoseconds-per-call.