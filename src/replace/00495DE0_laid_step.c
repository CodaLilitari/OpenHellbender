/* 0x495DE0, laid_step(): the mines that some fighters leave in his way (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_00495DE0(void) {
    BATTLE(0x00495DE0u, sub_00495DE0_lifted);
    ohb_laid_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
