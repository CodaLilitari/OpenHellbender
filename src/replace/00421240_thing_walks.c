/* 0x421240, thing_walks(thing, type): what goes along a path does in a step (src/engine/battle/walkers.c). */
#include "battle_guest.h"

void sub_00421240(void) {
    BATTLE(0x00421240u, sub_00421240_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_walks(&b, a, t);
    battle_put(&b);
    RETURN_VOID();
}
