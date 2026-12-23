/* 0x4976D0, thing_lurks(thing, type): what waits at its place for him does in a step (src/engine/battle/lurkers.c). */
#include "battle_guest.h"

void sub_004976D0(void) {
    BATTLE(0x004976D0u, sub_004976D0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_lurks(&b, a, t, 0);
    battle_put(&b);
    RETURN_VOID();
}
