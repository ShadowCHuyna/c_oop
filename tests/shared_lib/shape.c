/* libshape.so: классы Shape/Rect/Circle, конструкторы и vtable живут здесь.
 *
 * Этот файл содержит OOP_IMPLEMENTATION — единственное место, где
 * реализованы OOP_vtable_put и базовые конструкторы/интерфейсы библиотеки.
 * Все экспортируемые символы (OOP_VTable_Rect, OOP_Constructor_Rect и т.д.)
 * имеют default visibility, поэтому exe-клиент связывается с ними напрямую.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include "shape.h"

#include <stdlib.h>

/* ================= Shape (base) ================= */

static double Shape_Area(Object* self) {
    (void)self;
    return 0.0; // default/base area; derived classes override
}

CONSTRUCTOR(Shape)(Shape* self) {
    SUPER(Shape, Object, self);
}

VTABLE(Shape) {
    *IMPLEMENT(IShape) = (IShape){ .Area = Shape_Area };
}

/* ================= Rect ================= */

static double Rect_Area(Object* self) {
    Rect* r = (Rect*)self;
    return r->w * r->h;
}

static int Rect_ToString(Object* self, char* buf, size_t len) {
    Rect* r = (Rect*)self;
    return snprintf(buf, len, "Rect(%.1f x %.1f)", r->w, r->h);
}

CONSTRUCTOR(Rect)(Rect* self, double w, double h) {
    SUPER(Rect, Shape, self);
    self->w = w;
    self->h = h;
}

VTABLE(Rect) {
    *IMPLEMENT(IShape) = (IShape){ .Area = Rect_Area }; // override
    IMPLEMENT(IObject)->ToString = Rect_ToString;        // override
}

/* ================= Circle ================= */

static double Circle_Area(Object* self) {
    Circle* c = (Circle*)self;
    return 3.14159265358979323846 * c->r * c->r;
}

CONSTRUCTOR(Circle)(Circle* self, double r) {
    SUPER(Circle, Shape, self);
    self->r = r;
}

VTABLE(Circle) {
    *IMPLEMENT(IShape) = (IShape){ .Area = Circle_Area }; // override
}

/* ================= opaque C API ================= */

void* shape_new_rect(double w, double h) {
    Rect* r = (Rect*)OOP_MALLOC(sizeof(Rect));
    if (r == NULL) return NULL;
    CONSTRUCT(Rect, r, w, h);
    return r;
}

void* shape_new_circle(double r) {
    Circle* c = (Circle*)OOP_MALLOC(sizeof(Circle));
    if (c == NULL) return NULL;
    CONSTRUCT(Circle, c, r);
    return c;
}

double shape_area(void* shape) {
    return METHOD((Object*)shape, IShape)->Area((Object*)shape);
}

void shape_free(void* shape) {
    free(shape);
}