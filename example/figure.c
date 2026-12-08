/*
 * $ gcc -std=gnu2x -O2 figure.c -o figure && ./figure
 * CONSTRUCTOR(Rectangle)
 * CONSTRUCTOR(Circle)
 * area: 6.000000
 * area: 3.140000
 * DESTRUCTOR(Rectangle)
 * Circle@0x... is a Object: yes
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>

INTERFACE(IFigure) {
    double (*Area)(Object*);
} IFigure;

/* ---------------- Rectangle ---------------- */
CLASS(Rectangle) {
    Object super;                 /* extends Object, must be the first member */
    double width, height;
} Rectangle;

static double RectangleArea(Object* o) {
    Rectangle* self = (Rectangle*)o;
    return self->width * self->height;
}
static void RectangleDestructor(Object* self) {
    puts("DESTRUCTOR(Rectangle)");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}
CONSTRUCTOR(Rectangle)(Rectangle* self, double width, double height) {
    SUPER(Object, self);
    self->width  = width;
    self->height = height;
    puts("CONSTRUCTOR(Rectangle)");
}
VTABLE(Rectangle) {
    PARENT(Object);
    *IMPLEMENT(IFigure) = (IFigure){ .Area = RectangleArea };
    IMPLEMENT(IObject)->Destructor = RectangleDestructor;   /* override */
}

/* ---------------- Circle ---------------- */
CLASS(Circle) {
    Object super;
    double r;
} Circle;

static double CircleArea(Object* o) {
    Circle* self = (Circle*)o;
    return self->r * self->r * 3.14;
}
CONSTRUCTOR(Circle)(Circle* self, double r) {
    SUPER(Object, self);
    self->r = r;
    puts("CONSTRUCTOR(Circle)");
}
VTABLE(Circle) {
    PARENT(Object);
    *IMPLEMENT(IFigure) = (IFigure){ .Area = CircleArea };
}

/* ---------------- main ---------------- */
int main(void) {
    Rectangle rec;
    CONSTRUCT(Rectangle, &rec, 2.0, 3.0);
    Circle circle;
    CONSTRUCT(Circle, &circle, 1.0);

    Object* objs[2] = { (Object*)&rec, (Object*)&circle };
    for (int i = 0; i < 2; i++)
        printf("area: %f\n", METHOD(objs[i], IFigure)->Area(objs[i]));

    OOP_DESTROY(&rec);
    OOP_DESTROY(&circle);         /* inherited no-op, used to abort() */

    /* new stuff */
    Circle* heap = OOP_NEW(Circle, 2.0);
    char buf[64];
    METHOD(heap, IObject)->ToString((Object*)heap, buf, sizeof buf);
    printf("%s is a Object: %s, size=%zu\n",
           buf, OOP_IS_A(heap, Object) ? "yes" : "no", OOP_SIZE(heap));
    OOP_DELETE(heap);
    return 0;
}