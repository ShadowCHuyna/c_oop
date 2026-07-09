#include "oop.h"

#include <stdio.h>

INTERFACE(IFigure) {
    double (*Area)(Object*);
} IFigure;

CLASS(Rectangle) {
    Object super;
    double width;
    double height;
} Rectangle;

double RectangleArea(Rectangle* self) { return self->width*self->height; }

void RectangleDestructor(Object* self) {
    puts("DESTRUCTOR(Rectangle)");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(Rectangle)(Rectangle* self, double width, double height) {
    SUPER(Object, self);
    self->width = width;
    self->height = height;
    puts("CONSTRUCTOR(Rectangle)");
}

VTABLE(Rectangle) {
    *IMPLEMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))RectangleArea };
    IMPLEMENT(IObject)->Destructor = RectangleDestructor;
}

CLASS(Circle) {
    Object super;
    double r;
} Circle;

double CircleArea(Circle* self) { return self->r*self->r*3.14; }

CONSTRUCTOR(Circle)(Circle* self, double r) {
    SUPER(Object, self);
    self->r = r;
    puts("CONSTRUCTOR(Circle)");
}

VTABLE(Circle) {
    *IMPLEMENT(IFigure) = (IFigure){ .Area=(double (*)(Object*))CircleArea };
}

CLASS(Test) {
    Object super;
    double r;
} Test;

VTABLE(Test) {}


int main() {
    Rectangle rec = NEW(Rectangle, 2.0, 3.0);
    Circle circle = NEW(Circle, 1.0);

    Object* objs[2] = { (Object*)&rec, (Object*)&circle };

    printf("area: %f\n", METHOD(objs[0], IFigure)->Area(objs[0]));
    printf("area: %f\n", METHOD(objs[1], IFigure)->Area(objs[1]));

    // Test t = NEW(Test);
    // printf("%p\n", CHECK_SUPER_METHOD(Test, IFigure));
    // printf("%p\n", CHECK_METHOD(&t, IFigure));

    METHOD(objs[0], IObject)->Destructor(objs[0]);
    METHOD(objs[1], IObject)->Destructor(objs[1]);
    return 0;
}
