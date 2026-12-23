/* 0x40D850, thing_pushed(thing, type, place, place before): what flew from the one to the other has hit it (src/engine/battle/actors.c). */
#include "battle_guest.h"

void sub_0040D850(void) {
    BATTLE(0x0040D850u, sub_0040D850_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    ohb_actor_pushed(&b, a, (const int32_t *)ADDR(ARG(2)), (const int32_t *)ADDR(ARG(3)));
    battle_put(&b);
    RETURN_VOID();
}
