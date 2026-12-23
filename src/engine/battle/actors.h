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

enum { OHB_PARTS = 32 };
typedef struct {
    int32_t at[3], angle[3];                             /* pitch, bank, heading */
    int32_t type;                                        /* +0x18 */
    int32_t toughness;                                   /* what is left of it: 0 when it is no more */
    int32_t fine;                                        /* +0x20: near enough for its better model; a ruin has only the other */
    int32_t whole;                                       /* +0x24: what it had */
    int32_t lean[3];                                     /* +0x28: how it is turned besides, for the eye alone */
    int32_t goal[3], goal_angle[3];                      /* +0x34: where it is going, and how it will be turned there */
    int32_t post[3];                                     /* +0x4C: where it belongs, or goes by way of */
    int32_t lead[3];                                     /* +0x58: where to shoot to hit him: ohb_doing_leads */
    int32_t state;                                       /* +0x64 */
    int32_t reload;                                      /* +0x68: since its last shot */
    int32_t spin;                                        /* +0x6C */
    int32_t timer;                                       /* +0x70 */
    int32_t quick[2];                                    /* +0x74: how much faster than others of its kind it moves, and turns */
    int32_t away;                                        /* +0x7C: how far from the eye */
    int32_t rank;                                        /* +0x80: its place in a group, 1 to 3 */
    int32_t near;                                        /* +0x84: near enough to be drawn, and to be hit */
    int32_t axis[3][3];                                  /* +0x88: as a ship's */
    int32_t volley;                                      /* +0xAC: which shot of a few is next */
    int32_t reload_second;                               /* +0xB0: since the last shot of its other gun */
    int32_t way[3];                                      /* +0xB4: a place it flies to first */
    int32_t part[OHB_PARTS];                             /* +0xC0: what is left of each part of a model that has parts */
    int32_t point, onward;                               /* +0x140: the next of its path's, and 1 as long as that is one more, else -1 */
    int32_t unknown148;
    int32_t hidden;                                      /* +0x14C: missiles lose it */
    int32_t hidden_for;                                  /* +0x150 */
    int32_t least;                                       /* +0x154: the nearest it has come to where it is going, or whatever its kind has to remember */
    int32_t bolt;                                        /* +0x158: how fast its shots are */
    int32_t velocity[3];                                 /* +0x15C: along its own axes */
    int32_t rate[3];                                     /* +0x168: bank, pitch and heading in a second */
    int32_t far;                                         /* +0x174: from where it is flying to */
    int32_t push[3];                                     /* +0x178: by what hit it last, */
    int32_t twist[3];                                    /* +0x184: and how that turns it */
    int32_t sees;                                        /* +0x190: him, an OhbSees */
} OhbActor;

typedef struct {
    uint32_t unknown0, model;                            /* the original's pointers */
    int32_t radius, kind, origin[3], unknown1C;
    uint32_t unknown20;
    char    ruin[32], name[32];                          /* +0x24 and +0x44: its models */
    int32_t speed, turn, reload, damage;                 /* +0x64: in a second, both; the time between its shots, and what each does */
    int32_t low[3], high[3], middle[3], size, reach[3];  /* +0x74: the box about it, where it blows up, and how far it reaches */
    int32_t ruin_low[3], ruin_high[3], ruin_middle[3], ruin_size, ruin_reach[3];   /* +0xA8 */
    int32_t weapon, b[2];                                /* +0xDC: what it shoots with */
    int32_t leaves, what;                                /* +0xE8: in how many of 100 cases it leaves something to pick up, and what, -1 for anything */
    char    said[160];                                   /* +0xF0 */
    int32_t muzzles, muzzle[8];                          /* +0x190: corners of its model that it shoots from */
    int32_t spots, spot[8], spot_size[8];                /* +0x1B4: only near these corners of its model can it be hit, when there are any */
    int32_t opens_at, turns_at;                          /* +0x1F8: so many units from him it begins to shoot, and flies off */
    int32_t guardian, unknown204[2];                     /* +0x200: it is there only while the objective is one */
    int32_t spread, second, second_at, bolt;             /* +0x20C: of its shots, 0 to 2; its other gun, and from how near; how fast a bolt is */
    char    sound[2][20];                                /* +0x21C: of a shot, and now and then */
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
