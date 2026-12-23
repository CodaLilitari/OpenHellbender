/* 0x47DAE0, weapons_step(): the weapons' keys, once a frame (src/engine/battle/weapons.c). */
#include "battle_guest.h"

/* A key's place in the list of what is down (0x5B36C0), by the control that it is for. */
static uint8_t *key(uint32_t control) { return (uint8_t *)ADDR(0x5B36C0u + MEM32(control)); }
static int pressed(uint32_t control) {
    uint8_t *k = key(control);
    const int down = *k != 0;
    if (down) *k = 0;
    return down;
}

void sub_0047DAE0(void) {
    static const struct { uint32_t control, weapon; } keys[] = {
        { 0x5127B0, OHB_ARM_VALKYRIE }, { 0x5127B4, OHB_ARM_DISPERSION }, { 0x5127B8, OHB_ARM_SERVO_KINETIC }, { 0x5127BC, OHB_ARM_RAPID_FIRE }, { 0x5127C0, OHB_ARM_DEAD_ON },
        { 0x5127C4, OHB_ARM_CRUISE }, { 0x5127C8, OHB_ARM_VIPER }, { 0x5127CC, OHB_ARM_CLUSTER }, { 0x5127D0, OHB_ARM_MIRV }, { 0x5127D4, OHB_ARM_GUIDED_MIRV }, { 0x5127D8, OHB_ARM_MINE } };
    /* A demo's shots come from its file; and there is one more thing that the trigger does while a list is open. */
    if (MEM32(0x503BC8u) || MEM32(0x505128u)) { sub_0047DAE0_lifted(); return; }
    BATTLE(0x0047DAE0u, sub_0047DAE0_lifted);
    OhbTriggers t = { .fire = *key(0x51275Cu) || MEM32(0x59D130u), .turbo = *key(0x512758u) || MEM32(0x59D134u) == 1 };
    if (b.arms.hull > 0 && b.seconds && !MEM8(0x5B36EAu) && !MEM8(0x5B36F6u) && !MEM8(0x5B36DDu)) {   /* not with Shift or Ctrl */
        for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) if (pressed(keys[i].control)) t.chosen |= 1u << keys[i].weapon;
        t.cloak = *key(0x512780u) != 0, t.next = pressed(0x5127E0u), t.previous = pressed(0x5127DCu);
    }
    ohb_weapons_step(&b, &t);
    battle_put(&b);
    RETURN_VOID();
}
