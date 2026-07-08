#include "oop.h"

#include <stdio.h>
#include <stdarg.h>

INTERFACE(IFigure) {
    double (*Area)(Object*);
} IFigure;

CLASS(Rectangle) {
    Object super;
    double width;
    double height;
} Rectangle;

double RectangleArea(Rectangle* sq) { return sq->width*sq->height; }

void RectangleDestructor(Object* self) {
    puts("DESTRUCTOR(Rectangle)");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(Rectangle)(Object* obj, double width, double height) {
    SUPER(Object, obj);
    puts("CONSTRUCTOR(Rectangle)");
    Rectangle* self = (Rectangle*)obj;
    self->width = width;
    self->height = height;
}

VTABLE(Rectangle) {
    *IMPLIMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))RectangleArea };
    *IMPLIMENT(IObject) = (IObject){ .Destructor=RectangleDestructor };
}

CLASS(Circle) {
    Object super;
    double r;
} Circle;

double CircleArea(Circle* c) { return c->r*c->r*3.14; }

void CircleDestructor(Object* self) {
    puts("DESTRUCTOR(Circle)");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(Circle)(Object* obj, double r) {
    SUPER(Object, obj);
    puts("CONSTRUCTOR(Circle)");
    Circle* self = (Circle*)obj;
    self->r = r;
}

VTABLE(Circle) {
    *IMPLIMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))CircleArea };
}

int main() {
    Rectangle rec = NEW(Rectangle, 2.0, 3.0);
    Circle circle = NEW(Circle, 1.0);

    Object* objs[2] = { (Object*)&rec, (Object*)&circle };

    printf("area: %f\n", METHOD(objs[0], IFigure)->Area(objs[0]));
    printf("area: %f\n", METHOD(objs[1], IFigure)->Area(objs[1]));

    METHOD(objs[0], IObject)->Destructor(objs[0]);
    METHOD(objs[1], IObject)->Destructor(objs[1]);
    return 0;
}
