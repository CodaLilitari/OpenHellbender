/*
 * 0x4649F0, player_step(): the player's ship, once a frame: his keys, how it
 * flies, what it meets, what he gets back; or how it falls (src/engine/flight,
 * src/engine/battle/player.c).
 */
#include "battle_guest.h"
#include "../engine/flight/ship.h"

static void call(void (*sub)(void)) { guest_call(sub, 0, NULL); }

void sub_004649F0(void) {
    static const uint32_t held[OHB_TURN_KEYS] = { 0x62D6D0u, 0x62D670u, 0x62D668u, 0x62D638u, 0x62D674u, 0x62D66Cu };
    enum { SHIP = 0x5B3830, BEFORE = 0x56F900, MOVED = 0x62D6D4 };
    if (MEM8(0x5B36DDu) && MEM32(0x512570u)) { sub_004649F0_lifted(); return; }   /* Ctrl with a word that he typed: the ship goes off */
    BATTLE(0x004649F0u, sub_004649F0_lifted);
    if (b.arms.hull <= 0) {
        MEM32(0x512568u) = 2, MEM32(0x5125D4u) = 0;      /* seen from outside, without the cockpit */
        call(sub_0047FEF0), call(sub_004842F0);
        battle_in(&b);
        if (!b.player.falls) b.player.gone += b.seconds, battle_put(&b);
        else if (MEM32(0x62514Cu + 0x100u * MEM32(0x6283BCu)) != 14) {
            MEM32(0x5B3A00u) = MEM32(0x5B3A04u) = MEM32(0x5B3A08u) = 0;
            const int down = ohb_player_falls(&b);
            battle_put(&b);
            if (!down) GUEST(sub_00430550, SHIP, 0x20000, MEM32(0x59D108u));
        }
        RETURN_VOID();
    }
    if (!MEM32(0x503BC8u)) for (uint32_t i = 0; i < OHB_TURN_KEYS; i++)
        MEM32(held[i]) = (uint32_t)ohb_key_way((int32_t)MEM32(held[i]), MEM8(0x5B36C0u + MEM32(0x512760u + 4u * i)) != 0, b.seconds);
    MEM32(0x5B36A4u) = (uint32_t)(b.player.struck < b.seconds ? 0 : b.player.struck - b.seconds);
    memcpy((void *)ADDR(BEFORE), (const void *)ADDR(SHIP), sizeof(OhbPlace));
    const uint32_t entry = g_esp;
    g_esp -= 0x34u;                                      /* as deep as from the original: one of its numbers is what the stack held (0x463AA0) */
    call(sub_00463AA0);
    GUEST(sub_00427280, SHIP, BEFORE);
    g_esp = entry;
    static const uint32_t moved[3] = { 4, 8, 0 };
    for (uint32_t i = 0; i < 3; i++) MEM32(MOVED + moved[i]) = (uint32_t)((int32_t)((MEM32(SHIP + 4u * i) - MEM32(BEFORE + 4u * i)) << 6) >> 6);
    battle_take(&b);
    ohb_player_step(&b, MEM8(0x5B36C0u + MEM32(0x512780u)) != 0);
    battle_put(&b);
    RETURN_VOID();
}
