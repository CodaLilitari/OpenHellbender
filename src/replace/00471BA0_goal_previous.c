/* 0x471BA0, goal_previous(): the one before that is not done (src/engine/battle/goals.c). */
#include "battle_guest.h"

void sub_00471BA0(void) {
    BATTLE(0x00471BA0u, sub_00471BA0_lifted);
    ohb_goal_previous(&b);
    battle_put(&b);
    RETURN_VOID();
}
