/* 0x4922A0, thing_leads(thing, type): where it has to shoot to hit him (src/engine/battle/gunners.c). */
#include "battle_guest.h"

void sub_004922A0(void) {
    BATTLE(0x004922A0u, sub_004922A0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_leads(&b, a, t);
    battle_put(&b);
    RETURN_VOID();
}
