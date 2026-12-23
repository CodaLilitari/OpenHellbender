/*
 * actors.h - the things of a mission while it is played: what they are and do
 * just now, what hits them, and what becomes of them then.
 *
 * As the rest of the battle's (battle.h), the records are the original's to the
 * byte: 404 of them for a thing, 664 for a kind.
 */
#ifndef OHB_ACTORS_H
#define OHB_ACTORS_H

#include "../world/collide.h"

/* A place, how something there is turned, and its axes: right, up and ahead, axis[x][right] ..., 16.16. */
typedef struct { int32_t at[3], angle[3], unused, axis[3][3]; } OhbBody;

enum {                                                   /* what state one is in, besides those of its own kind */
    OHB_STATE_WHOLE = 0, OHB_STATE_SHUT = 100, OHB_STATE_OPENED = 101, OHB_STATE_LANDED = 201, OHB_STATE_STANDS = 300, OHB_STATE_RUIN = 301, OHB_STATE_FALLS = 600
};

typedef struct {
    int32_t at[3], angle[3];                             /* pitch, bank, heading */
    int32_t type;                                        /* +0x18 */
    int32_t toughness;                                   /* what is left of it: 0 when it is no more */
    int32_t unknown20;
    int32_t whole;                                       /* +0x24: what it had */
    int32_t unknown28[15];
    int32_t state;                                       /* +0x64 */
    int32_t unknown68[7];
    int32_t near;                                        /* +0x84: near enough to be drawn, and to be hit */
    int32_t axis[3][3];                                  /* +0x88: as a ship's */
    int32_t unknownAC[5];
    int32_t part[35];                                    /* +0xC0: what is left of each part of a model that has parts */
    int32_t hidden;                                      /* +0x14C: missiles lose it */
    int32_t unknown150[10];
    int32_t push[3];                                     /* +0x178: by what hit it last, */
    int32_t twist[3];                                    /* +0x184: and how that turns it */
    int32_t unknown190;
} OhbActor;

typedef struct {
    uint32_t unknown0, model;                            /* the original's pointers */
    int32_t radius, kind, origin[3], unknown1C;
    uint32_t unknown20;
    char    ruin[32], name[32];                          /* +0x24 and +0x44: its models */
    int32_t a[4];                                        /* +0x64 */
    int32_t low[3], high[3], middle[3], size, reach[3];  /* +0x74: the box about it, where it blows up, and how far it reaches */
    int32_t ruin_low[3], ruin_high[3], ruin_middle[3], ruin_size, ruin_reach[3];   /* +0xA8 */
    int32_t b[3];                                        /* +0xDC */
    int32_t leaves, what;                                /* +0xE8: in how many of 100 cases it leaves something to pick up, and what, -1 for anything */
    char    said[160];                                   /* +0xF0 */
    int32_t c[9];                                        /* +0x190 */
    int32_t spots, spot[8], spot_size[8];                /* +0x1B4: only near these corners of its model can it be hit, when there are any */
    int32_t attack[5];                                   /* +0x1F8 */
    int32_t second_weapon[4];                            /* +0x20C */
    char    sound[2][20];                                /* +0x21C */
    int32_t path;                                        /* +0x244 */
    int32_t cannon, laser, missile;                      /* +0x248: how much of what each does, it feels */
    int32_t friendly;                                    /* +0x254 */
    char    escaped[32], destroyed[32];                  /* +0x258: what E.V.E. says of it */
} OhbActorType;

_Static_assert(sizeof(OhbActor) == 404 && sizeof(OhbActorType) == 664, "the original's");

typedef struct {
    OhbActor *actor;
    const OhbActorType *type;
    int32_t actors, types;
    const uint32_t *near;                                /* those near enough to be hit, each as near_base + near_step * its number */
    int32_t nears;
    uint32_t near_base, near_step;
} OhbActors;
static inline OhbActor *ohb_actor_near(const OhbActors *a, int i) { return &a->actor[(a->near[i] - a->near_base) / a->near_step]; }
static inline const OhbActorType *ohb_actor_type(const OhbActors *a, const OhbActor *of) { return &a->type[of->type]; }

#endif
