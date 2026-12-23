/* 0x407D80, thing_falls(thing, type): it has been shot down (src/engine/battle/pilots.c). */
#include "battle_guest.h"

void sub_00407D80(void) {
    BATTLE(0x00407D80u, sub_00407D80_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_falls(&b, a, t);
    battle_put(&b);
    RETURN_VOID();
}
