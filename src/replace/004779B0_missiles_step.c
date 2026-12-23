/* 0x4779B0, missiles_step(): missiles, once a frame, and what they hit (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_004779B0(void) {
    BATTLE(0x004779B0u, sub_004779B0_lifted);
    ohb_missiles_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
