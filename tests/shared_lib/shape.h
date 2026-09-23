#ifndef SHAPE_H
#define SHAPE_H

#include "oop.h"

/* ================= interfaces ================= */

INTERFACE(IShape) {
    double (*Area)(Object* self);
} IShape;

/* ================= classes (definitions live in libshape.so) ================= */

CLASS(Shape) {
    Object super;
} Shape;

CLASS(Rect) {
    Shape super;
    double w, h;
} Rect;

CLASS(Circle) {
    Shape super;
    double r;
} Circle;

/* constructor prototypes (definitions are compiled into libshape.so) */
CONSTRUCTOR(Shape)(Shape* self);
CONSTRUCTOR(Rect)(Rect* self, double w, double h);
CONSTRUCTOR(Circle)(Circle* self, double r);

/* ================= opaque C API (library-side helpers) =================
 * classes are ordinary C structs; callers can also use them directly with
 * CONSTRUCT/METHOD. These helpers manage heap instances end-to-end inside
 * the library. */

void*   shape_new_rect(double w, double h);
void*   shape_new_circle(double r);
double  shape_area(void* shape);
void    shape_free(void* shape);

#endif