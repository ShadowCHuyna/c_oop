// The "consumer" TU. Includes oop.h WITHOUT OOP_IMPLEMENTATION and declares
// the interfaces via iface_ba.h, i.e. in the REVERSE order compared to
// player.c. METHOD() here must resolve to exactly the implementations that
// were registered in player.c — this only works if interface ids are the same
// in every TU regardless of declaration order.
#include "oop.h"
#include "iface_ba.h"
#include <stdio.h>

typedef struct Player Player; // opaque, defined in player.c
Player* player_new(int x, int y);
int player_x(Player* p);
int player_y(Player* p);

int main(void) {
    Player* p = player_new(0, 0);

    METHOD(p, IMovable)->Move((Object*)p, 2, 3);
    METHOD(p, IDrawable)->Draw((Object*)p);

    printf("final: (%d, %d)\n", player_x(p), player_y(p));
    if (player_x(p) != 2 || player_y(p) != 3) {
        puts("FAIL: Move dispatched to the wrong implementation");
        return 1;
    }
    puts("OK: cross-TU dispatch works");
    return 0;
}