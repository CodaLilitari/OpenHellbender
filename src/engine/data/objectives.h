/*
 * objectives.h - DATA\*.NAV: what there is to do in a mission, in order (the
 * original's loader is 0x470BD0). The first is where the flight begins.
 */
#ifndef OHB_OBJECTIVES_H
#define OHB_OBJECTIVES_H

#include "pod.h"

typedef enum {
    OHB_DESTROY, OHB_WAY_DOWN, OHB_CHECKPOINT, OHB_JUMP, OHB_WAY_UP, OHB_GUARDIAN, OHB_START, OHB_SYNC, OHB_BEACON_HERE, OHB_LAST,
    OHB_TELEPORT, OHB_BEACON, OHB_ESCORT, OHB_MESSAGE, OHB_DESTROY_ONE
} OhbAim;

enum { OHB_AIM_NUMBERS = 24 };
typedef struct {
    int32_t aim;                                         /* an OhbAim */
    int32_t at[3];                                       /* 16.16 */
    int32_t priority, time;
    char    done_sound[32], done_text[48], near_sound[32];   /* empty for none */
    char    text[128];                                   /* "Proceed to checkpoint Alpha." */
    int32_t number[OHB_AIM_NUMBERS];                     /* the things to destroy, to escort; at the start: pitch, bank and heading */
    int     numbers;
    char    music[32];                                   /* a guardian's */
} OhbObjectiveFile;

typedef struct { OhbObjectiveFile *aim; int aims; } OhbObjectives;

void ohb_objectives_read(OhbObjectives *o, const char *text);
int  ohb_objectives_load(OhbObjectives *o, const OhbPod *game, const char *name);   /* 0 when there are none */
void ohb_objectives_free(OhbObjectives *o);

#endif
