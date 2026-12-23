/*
 * 0x471DF0, goals_step(): a frame's last step, after it has been drawn and
 * shown: is the present objective done (src/engine/battle/goals.c), and what
 * the display says of it and of the weapon. The mission's loop looks at Escape
 * right after it (0x4823D9), so this is where the new menus' pause stands still
 * (menu_hooks.h).
 *
 * Leaving a flight is Escape with the demo's flag [0x512630], which ends one
 * without asking: past 0x4824FF a flight does the same with it and without.
 * 0x483210 clears it.
 */
#include "battle_guest.h"
#include "menu_hooks.h"

void sub_00471DF0(void) {
    if (!g_alias_entry && !ohb_use_lifted(0x00471DF0u) && ohb_menu_hooks.frame && ohb_menu_hooks.frame()) {
        MEM8(0x005B36C1u) = 1;
        MEM32(0x00512630u) = 1;
    }
    const uint32_t goal = 0x625140u + 0x100u * MEM32(0x6283BCu), beacon = 0x5B36C0u + MEM32(0x512788u);
    /* Not ours: a guardian with helpers and a gate that throws one somewhere else, which no mission has; and the word that takes one to what is to be done. */
    if (MEM32(goal + 0xCu) == OHB_TELEPORT || (MEM32(goal + 0xCu) == OHB_GUARDIAN && MEM32(goal + 0xD0u)) || (MEM8(0x5B36F1u) && MEM32(0x512570u))) { sub_00471DF0_lifted(); return; }
#ifdef OHB_TEST_BOTH                                     /* once it is done, the original takes its place from where nobody has put one: see ohb_goals_step */
    const OhbGoal *g = (const OhbGoal *)ADDR(goal);
    memcpy((void *)ADDR(g_esp - 0x4Cu), g->aim == OHB_GUARDIAN ? (const int32_t *)ADDR(MEM32(0x50074Cu) + 404u * (uint32_t)g->number[0]) : g->at, 12);
#endif
    BATTLE(0x00471DF0u, sub_00471DF0_lifted);
    const int32_t was = b.now, done = b.goal[was].done;
    char words[48];
    strcpy((char *)ADDR(0x6250E0u), (const char *)ADDR(MEM32(0x50E700u + 4u * (uint32_t)b.arms.weapon)));
    if (MEM8(beacon) && !MEM32(0x503BC8u)) MEM8(beacon) = 0, ohb_goal_beacon(&b, (int32_t)guest_call(sub_0046F160, 0, NULL));
    ohb_goals_step(&b);
    MEM32(0x59D100u) = b.close ? 31u : 16u;
    if (ohb_goal_words(&b, was, words)) strcpy((char *)ADDR(0x625110u), words);
    battle_put(&b);
    if (b.now != was || b.goal[was].done != done) guest_call(sub_004062F0, 0, NULL);   /* for more fighters, which never come */
    RETURN_VOID();
}
