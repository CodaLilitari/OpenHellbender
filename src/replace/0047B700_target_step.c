/*
 * 0x47B700, target_step(): the missiles' target, once a frame, while the picture
 * is drawn (src/engine/battle/weapons.c); and the brackets about it, and about
 * what the objective is.
 */
#include "battle_guest.h"

void sub_0047B700(void) {
    BATTLE(0x0047B700u, sub_0047B700_lifted);
    uint8_t *key = (uint8_t *)ADDR(0x5B36C0u + MEM32(0x512784u));
    const int asked = *key;
    if (asked) *key = 0;
    ohb_target_step(&b, asked);
    battle_put(&b);
    if (b.arms.target >= 0) {
        const OhbActor *a = &b.actors.actor[b.arms.target];
        GUEST(sub_0047C2D0, guest_va(a), guest_va(ohb_actor_type(&b.actors, a)), 151, 0, 0x11);
    }
    g_esp -= 4u, MEM32(g_esp) = 0, sub_00472AE0();
    RETURN_VOID();
}
