#ifndef OOP_TEST_IFACE_AB_H
#define OOP_TEST_IFACE_AB_H

#include "oop.h"

// Order of the interface declarations MATTERS for a __COUNTER__-based id:
// this header declares IMovable first, IDrawable second.
// player.c includes THIS header.

INTERFACE(IMovable) {
    void (*Move)(Object*, int dx, int dy);
} IMovable;

INTERFACE(IDrawable) {
    void (*Draw)(Object*);
} IDrawable;

#endif // OOP_TEST_IFACE_AB_H