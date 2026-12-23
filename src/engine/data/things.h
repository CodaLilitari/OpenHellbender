/*
 * things.h - DATA\*.DEF: the kinds of thing a level has, and where each one
 * stands (the original's loader is 0x404F60). The numbers that nothing of ours
 * uses yet are kept as they are, by the original's places for them.
 */
#ifndef OHB_THINGS_H
#define OHB_THINGS_H

#include "pod.h"

typedef struct {
    int32_t kind;                                        /* what it does (+0xC) */
    int32_t unknown;                                     /* +0x1C */
    int32_t radius;                                      /* 16.16 (+8) */
    int32_t origin[3];                                   /* +0x10 */
    char    model[32], ruin[32];                         /* +0x44 and +0x24: "reac1.txt", "cube.bin" */
    int32_t a[5], b[4], c[9];                            /* +0x64 to +0x70 and +0xDC; +0xE0; +0x190 */
    int32_t hit[17];                                     /* ;NewHit */
    int32_t attack[4];                                   /* !NewAtakRet: +0x1F8. With the third, it is there only while the guardian is wanted */
    char    said[160];                                   /* what the target camera says of it (+0xF0) */
    int32_t second_weapon[4];                            /* +0x20C */
    char    sound[2][20];                                /* +0x21C and +0x230, empty for none */
    int32_t path;                                        /* +0x244, -1 for none */
    int32_t damage[3];                                   /* a cannon's, a laser's and a missile's, 16.16 (+0x248) */
    int32_t friendly;                                    /* +0x254 */
    char    escaped[32], destroyed[32];                  /* sounds: +0x258 and +0x278 */
} OhbThingType;

typedef struct {
    int32_t type, toughness;                             /* its number; hit points */
    int32_t at[3], angle[3];                             /* 16.16; pitch, bank and heading, 65536 a turn */
} OhbThing;

typedef struct { OhbThingType *type; OhbThing *thing; int types, things; } OhbThings;

void ohb_things_read(OhbThings *t, const char *text);
int  ohb_things_load(OhbThings *t, const OhbPod *game, const char *name);   /* 0 when there are none */
void ohb_things_free(OhbThings *t);

#endif
