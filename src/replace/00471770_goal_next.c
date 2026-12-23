/* 0x471770, goal_next(): the next thing to do that is not done, for the Tab key too (src/engine/battle/goals.c). */
#include "battle_guest.h"

void sub_00471770(void) {
    BATTLE(0x00471770u, sub_00471770_lifted);
    ohb_goal_next(&b);
    battle_put(&b);
    RETURN_VOID();
}
