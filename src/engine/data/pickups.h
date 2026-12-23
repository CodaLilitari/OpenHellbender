/*
 * pickups.h - DATA\*.PUP: what lies in a level to be picked up (the original's
 * loader is 0x426540). Of the 23 missions' only MORBOS3's has something in it.
 */
#ifndef OHB_PICKUPS_H
#define OHB_PICKUPS_H

#include "pod.h"

enum { OHB_PICKUPS = 16 };
typedef struct { int32_t at[3], kind; } OhbPickup;       /* kind: an OhbGiftKind (battle/battle.h) */
typedef struct { OhbPickup pickup[OHB_PICKUPS]; int pickups; } OhbPickups;

void ohb_pickups_read(OhbPickups *p, const char *text);
int  ohb_pickups_load(OhbPickups *p, const OhbPod *game, const char *name);   /* 0 when there is no such file */

#endif
