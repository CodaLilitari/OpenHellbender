/* 0x497BE0, thing_lurks_low(thing, type): the same in caves (src/engine/battle/lurkers.c). */
#include "battle_guest.h"

void sub_00497BE0(void) {
    BATTLE(0x00497BE0u, sub_00497BE0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_lurks(&b, a, t, 1);
    battle_put(&b);
    RETURN_VOID();
}
