/* 0x4074E0, thing_launches(thing, type): a missile from one of them (src/engine/battle/gunners.c). */
#include "battle_guest.h"

void sub_004074E0(void) {
    BATTLE(0x004074E0u, sub_004074E0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_launches(&b, a, t);
    battle_put(&b);
    RETURN_VOID();
}
