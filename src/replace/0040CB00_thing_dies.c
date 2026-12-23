/* 0x40CB00, thing_dies(thing, type): it has nothing left (src/engine/battle/actors.c). */
#include "battle_guest.h"

void sub_0040CB00(void) {
    BATTLE(0x0040CB00u, sub_0040CB00_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    ohb_actor_dies(&b, a);
    battle_put(&b);
    RETURN_VOID();
}
