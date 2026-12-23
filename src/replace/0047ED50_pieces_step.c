/* 0x47ED50, pieces_step(): the pieces that explosions threw, once a frame (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_0047ED50(void) {
    BATTLE(0x0047ED50u, sub_0047ED50_lifted);
    ohb_pieces_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
