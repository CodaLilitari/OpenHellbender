/* 0x40BB00, thing_step(thing): one of those near does what its kind does (src/engine/battle/doings.c). */
#include "battle_guest.h"

void sub_0040BB00(void) {
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(MEM32(0x500748u) + (uint32_t)sizeof(OhbActorType) * (uint32_t)a->type);
    if (!ohb_actor_known(t->kind)) { sub_0040BB00_lifted(); return; }   /* not here yet */
    BATTLE(0x0040BB00u, sub_0040BB00_lifted);
    ohb_actor_step(&b, a);
    battle_put(&b);
    RETURN_VOID();
}
