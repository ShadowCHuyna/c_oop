#define OOP_IMPLEMENTATION
#include "oop.h"

#include <stdio.h>

INTERFACE(IFigure) {
    double (*Area)(Object*);
} IFigure;

CLASS(Rectangle) {
    Object super; // extends Object
    double width;
    double height;
} Rectangle;

double RectangleArea(Rectangle* self) { return self->width*self->height; }

void RectangleDestructor(Object* self) {
    puts("DESTRUCTOR(Rectangle)");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(Rectangle)(Rectangle* self, double width, double height) {
    SUPER(Rectangle, Object, self);
    self->width = width;
    self->height = height;
    puts("CONSTRUCTOR(Rectangle)");
}

VTABLE(Rectangle) {
    *IMPLEMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))RectangleArea }; // implement
    IMPLEMENT(IObject)->Destructor = RectangleDestructor; // override IObject->Destructor
}

CLASS(Circle) {
    Object super; // extends Object
    double r;
} Circle;

double CircleArea(Circle* self) { return self->r*self->r*3.14; }

CONSTRUCTOR(Circle)(Circle* self, double r) {
    SUPER(Circle, Object, self);
    self->r = r;
    puts("CONSTRUCTOR(Circle)");
}

VTABLE(Circle) {
    *IMPLEMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))CircleArea }; // implement
}

int main() {
    Rectangle rec; 
    CONSTRUCT(Rectangle, &rec, 2.0, 3.0);
    Circle circle; 
    CONSTRUCT(Circle, &circle, 1.0);

    Object* objs[2] = { (Object*)&rec, (Object*)&circle };

    printf("area: %f\n", METHOD(objs[0], IFigure)->Area(objs[0]));
    printf("area: %f\n", METHOD(objs[1], IFigure)->Area(objs[1]));

    METHOD(objs[0], IObject)->Destructor(objs[0]);
    METHOD(objs[1], IObject)->Destructor(objs[1]);
    return 0;
}
/*
$ make basic
CONSTRUCTOR(Rectangle)
CONSTRUCTOR(Circle)
area: 6.000000
area: 3.140000
DESTRUCTOR(Rectangle)
*/