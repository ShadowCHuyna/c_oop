# pooplib

A single header C library for object-oriented programming. Class vtables are
hash tables built on top of [ht.h](https://github.com/tsoding/ht.h), which is
embedded automatically (no separate setup needed).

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
make figure     # build and run example/figure.c
make point      # build and run example/point.c
make multi_tu   # cross-TU dispatch test (interfaces declared in different orders)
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
| `METHOD(obj, Interface)` | Get the vtable for a given interface on an object |
| `SUPER_METHOD(Class, Interface)` | Get the parent class's implementation of an interface |

All objects inherit from `Object` (which holds `vTable` and `size`). The built-in `IObject` interface provides `Destructor`, `Equals`, and `ToString`.

## Benchmark

`make bench` compiles a 1 billion iteration vtable dispatch loop in both C (oop.h) and C++ (virtual methods) and prints nanoseconds-per-call.