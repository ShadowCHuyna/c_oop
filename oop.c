#define HT_IMPLEMENTATION
#define OOP_IMPLEMENTATION
#include "ht.h"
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

void RectangleDestructor(Object* this) {
    puts("DESTRUCTOR(Rectangle)");
    SUPER_METHOD(Object, IObject)->Destructor(this);
}

CONSTRUCTOR(Rectangle)(Object* obj, ...) {
    SUPER(Object, obj);
    puts("CONSTRUCTOR(Rectangle)");
    Rectangle* this = (Rectangle*)obj;
va_list args;
va_start(args, obj);
    this->width =  va_arg(args, double);
    this->height = va_arg(args, double);
va_end(args);
}

VTABLE(Rectangle)(Object* obj) {
    *IMPLIMENT(obj, IFigure) = (IFigure){ .Area=(double (*)(Object*))RectangleArea };
    *IMPLIMENT(obj, IObject) = (IObject){ .Destructor=RectangleDestructor };
}

CLASS(Circle) {
    Object super;
    double r;
} Circle;

double CircleArea(Circle* c) { return c->r*c->r*3.14; }

void CircleDestructor(Object* this) {
    puts("DESTRUCTOR(Circle)");
    SUPER_METHOD(Object, IObject)->Destructor(this);
}

CONSTRUCTOR(Circle)(Object* obj, ...) {
    SUPER(Object, obj);
    puts("CONSTRUCTOR(Circle)");
    Circle* this = (Circle*)obj;
va_list args;
va_start(args, obj);
    this->r = va_arg(args, double);
va_end(args);
}

VTABLE(Circle)(Object* obj) {
    *IMPLIMENT(obj, IFigure) = (IFigure){ .Area=(double (*)(Object*))CircleArea };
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
