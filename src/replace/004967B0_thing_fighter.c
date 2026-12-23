/* 0x4967B0, thing_fighter(thing, type): what a fighter does in a step (src/engine/battle/pilots.c). */
#include "battle_guest.h"

void sub_004967B0(void) {
    BATTLE(0x004967B0u, sub_004967B0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_fighter(&b, a, t);
    battle_put(&b);
    RETURN_VOID();
}
