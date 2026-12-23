/* 0x4068F0, thing_goes(thing, move, turn): so much of the way to its goal (src/engine/battle/gunners.c). */
#include "battle_guest.h"

void sub_004068F0(void) {
    BATTLE(0x004068F0u, sub_004068F0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    ohb_doing_goes(&b, a, (int32_t)ARG(1), (int32_t)ARG(2));
    battle_put(&b);
    RETURN_VOID();
}
