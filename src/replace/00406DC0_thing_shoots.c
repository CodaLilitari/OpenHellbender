/* 0x406DC0, thing_shoots(thing, type): one bolt from one of its guns (src/engine/battle/gunners.c). */
#include "battle_guest.h"

void sub_00406DC0(void) {
    BATTLE(0x00406DC0u, sub_00406DC0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    ohb_doing_shoots(&b, a, t, t->bolt);
    battle_put(&b);
    RETURN_VOID();
}
