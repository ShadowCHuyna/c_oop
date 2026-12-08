// The class implementation TU. Registers the interface implementations under
// the ids computed from iface_ab.h (IMovable first).
#define OOP_IMPLEMENTATION
#include "iface_ab.h"
#include <stdio.h>

CLASS(Player) {
    Object super;
    int x, y;
} Player;

static void PlayerMove(Player* self, int dx, int dy) {
    self->x += dx;
    self->y += dy;
}

static void PlayerDraw(Player* self) {
    printf("drawing at (%d, %d)\n", self->x, self->y);
}

CONSTRUCTOR(Player)(Player* self, int x, int y) {
    SUPER(Object, self);
    self->x = x;
    self->y = y;
}

VTABLE(Player) {
    PARENT(Object);
    *IMPLEMENT(IMovable)   = (IMovable){ .Move = (void (*)(Object*, int, int))PlayerMove };
    *IMPLEMENT(IDrawable)  = (IDrawable){ .Draw = (void (*)(Object*))PlayerDraw };
}

static Player player;
Player* player_new(int x, int y) {
    CONSTRUCT(Player, &player, x, y);
    return &player;
}

int player_x(Player* p) { return p->x; }
int player_y(Player* p) { return p->y; }