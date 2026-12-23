/*
 * doings.h - what the things of a mission do, each once a step: how they get
 * about, see him and shoot (the original's 0x406650 and what it calls). For
 * the files of this folder; battle.h has the step of them all.
 *
 * The arithmetic is the original's, floats where it has floats, in its order:
 * the same memory before gives the same after.
 */
#ifndef OHB_DOINGS_H
#define OHB_DOINGS_H

#include "battle.h"
#include "../math/trig.h"

/* Where one is for the other, 30 or 15 degrees being ahead. */
typedef enum { OHB_BEHIND = -2, OHB_AHEAD = 1, OHB_BESIDE = 2 } OhbSees;
/* How a pilot flies toward a place: at it, away from it, backward, at him where he will be, and that backward. */
typedef enum { OHB_FLY_AT, OHB_FLY_AWAY, OHB_FLY_BACK, OHB_FLY_LEADING, OHB_FLY_BACK_LEADING } OhbFly;

/* How they are to one another: nose to nose, it behind him, he behind it, he behind its back, or off to a side of it. */
typedef enum { OHB_VIEW_OTHER, OHB_VIEW_NOSES, OHB_VIEW_CHASES, OHB_VIEW_CHASED, OHB_VIEW_PAST, OHB_VIEW_BESIDE } OhbView;

/* gunners.c. */
void ohb_doing_goes(OhbBattle *b, OhbActor *a, int32_t move, int32_t turn);           /* 0x4068F0: so much of the way to its goal in a second */
void ohb_doing_leads(const OhbBattle *b, OhbActor *a, const OhbActorType *t);         /* 0x4922A0: where to shoot at him */
void ohb_doing_shoots(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t bolt);   /* 0x406DC0: if he is not behind it; how fast the bolt is */
void ohb_doing_launches(OhbBattle *b, OhbActor *a, const OhbActorType *t);            /* 0x4074E0: a missile */
void ohb_doing_fires(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t away, int32_t bolt);   /* 0x407770: one or the other, when it has loaded again */
void ohb_doing_fires_second(OhbBattle *b, OhbActor *a, const OhbActorType *t);        /* 0x408460: its other gun, as ohb_doing_leads has it */
void ohb_doing_turret(OhbBattle *b, OhbActor *a, const OhbActorType *t);              /* 0x4077C0, 0x4087E0, 0x408C30, 0x408D50, 0x409DE0 */
/* pilots.c. */
OhbSees ohb_doing_seen(const OhbBattle *b, const OhbActor *a);                        /* 0x492750: by him */
OhbSees ohb_doing_sees(const OhbBattle *b, OhbActor *a);                              /* 0x492940: him, within 15 degrees */
OhbView ohb_doing_view(const OhbBattle *b, OhbActor *a);
void ohb_doing_steers(OhbBattle *b, OhbActor *a, const OhbActorType *t, float speed, float turn, float boost, int32_t to[3], OhbFly how);   /* 0x4944C0 */
void ohb_doing_glides(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t speed, int32_t turn);
void ohb_doing_falls(OhbBattle *b, OhbActor *a, const OhbActorType *t);               /* 0x407D80 */
int  ohb_doing_too_tight(const OhbActor *a, const OhbActorType *t, int32_t turn);     /* nearer to where it flies than its tightest turn goes round */
/* fighters.c. */
void ohb_doing_fighter(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_visitor(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_hider(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_rammer(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_layer(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_diver(OhbBattle *b, OhbActor *a, const OhbActorType *t);
/* lurkers.c. */
void ohb_doing_lurks(OhbBattle *b, OhbActor *a, const OhbActorType *t, int in_caves); /* 0x4976D0; 0x497BE0 in caves */
int  ohb_doing_faces(const OhbActor *a, const int32_t to[3]);                         /* 0x4994C0: within five degrees */
void ohb_doing_bursts(OhbBattle *b, OhbActor *a, const int32_t at[3], int32_t reach, int32_t harm);   /* it blows itself up there, and harms him who is so near */
/* swarm.c. */
void ohb_doing_swarms(OhbBattle *b, OhbActor *a, const OhbActorType *t);              /* 0x4999A0 */
/* walkers.c. */
void ohb_doing_walks(OhbBattle *b, OhbActor *a, const OhbActorType *t);               /* 0x421240, 0x4213A0 */
void ohb_doing_traveller(OhbBattle *b, OhbActor *a, const OhbActorType *t);
void ohb_doing_shuttle(OhbBattle *b, OhbActor *a, const OhbActorType *t);
/* doings.c. */
void ohb_doing_seen_from(OhbBattle *b, OhbActor *a, const OhbActorType *t);           /* how far from the eye, and how fine it has to be */
void ohb_doing_passes(OhbBattle *b, OhbActor *a, const OhbActorType *t);              /* 0x4089E0: the same, and one hears it go by */

/* The angle of a way that goes x aside and z ahead. */
static inline float ohb_angle_of(float x, float z) {
    if (x == 0.0f) return z < 0.0f ? 3.1415927410125732f : 0.0f;
    if (z == 0.0f) return x < 0.0f ? -1.5707963705062866f : 1.5707963705062866f;
    return (float)ohb_fpatan(x, z);
}
/* A float angle within half a turn, as the original brings it there; v is what it was before it became a float. */
static inline float ohb_half_turn(double v) {
    const double half = 3.1415926535, whole = 6.283185307;
    float a = (float)v;
    if (v > half) do v = (double)a - whole, a = (float)v; while (v > half);
    if (a < -half) do v = (double)a + whole, a = (float)v; while (v < -half);
    return a;
}

#endif
