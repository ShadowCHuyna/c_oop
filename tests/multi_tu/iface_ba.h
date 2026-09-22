#ifndef OOP_TEST_IFACE_BA_H
#define OOP_TEST_IFACE_BA_H

#include "oop.h"

// The SAME interfaces as iface_ab.h but in REVERSE order: IDrawable first,
// IMovable second. main.c includes THIS header. Under a __COUNTER__-based id
// each TU would assign different ids to the same interfaces and METHOD would
// fail to find the implementations registered from player.c.

INTERFACE(IDrawable) {
    void (*Draw)(Object*);
} IDrawable;

INTERFACE(IMovable) {
    void (*Move)(Object*, int dx, int dy);
} IMovable;

#endif // OOP_TEST_IFACE_BA_H