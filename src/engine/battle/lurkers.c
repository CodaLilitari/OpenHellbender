/* lurkers.c - see doings.h: things that wait at their place, come at him and blow themselves up */
#include "doings.h"
#include "../math/way.h"

#include <string.h>

/* Within five degrees of straight ahead (0x4994C0). */
int ohb_doing_faces(const OhbActor *a, const int32_t to[3]) {
    const double radians = 9.58737992401123e-05, few = 0.08726646259722222;
    float way[3];
    for (int i = 0; i < 3; i++) way[i] = (float)ohb_less(to[i], a->at[i]);
    const float flat = (float)sqrt((double)way[2] * way[2] + (double)way[0] * way[0]);
    const float across = ohb_half_turn((double)ohb_half_turn(ohb_angle_of(way[0], way[2])) - ohb_half_turn((double)a->angle[2] * radians));
    const float up = (float)((double)a->angle[0] * -radians + -ohb_angle_of(way[1], flat));
    return fabs((double)across) < few && fabs((double)up) < few;
}

/* 2006 waits, 200 comes at him, 2002 backs off while it shoots, 201 goes home, 2000 is too close to turn. */
enum { COMES = 200, HOME = 201, TOO_CLOSE = 2000, CLOSE = 2002, LURKS = 2006 };
void ohb_doing_lurks(OhbBattle *b, OhbActor *a, const OhbActorType *t, int in_caves) {
    const int32_t *him = b->quarry->at, range = (int32_t)((uint32_t)t->opens_at << 16), close = (int32_t)((uint32_t)t->turns_at << 16);
    int32_t to[3] = { him[0], him[1], him[2] }, speed = t->speed, home[2];
    OhbFly how = OHB_FLY_AT;
    if (a->state == OHB_STATE_FALLS) { ohb_doing_falls(b, a, t); return; }
    if (!a->state) {
        for (int i = 0; i < 3; i++) a->push[i] = a->twist[i] = 0;
        a->state = a->least = LURKS, a->far = 0x8000000;
        if (in_caves) {                                  /* half way up, each of a group at a height of its own */
            const int32_t half = (ohb_above(&b->ground, a->at[0], a->at[1], a->at[2]) + ohb_below(&b->ground, a->at[0], a->at[1], a->at[2])) / 2;
            a->at[1] = a->way[1] = half;
            if (a->rank == 1) a->way[1] = t->radius / 2 + half; else if (a->rank == 2) a->way[1] = t->radius + half; else if (a->rank == 3) a->way[1] = half - t->radius / 2;
        } else a->way[1] = a->at[1];
        a->way[0] = a->at[0], a->way[2] = a->at[2];
    }
    home[0] = ohb_less(a->way[0], a->at[0]), home[1] = ohb_less(a->way[2], a->at[2]);
    const double back = sqrt((double)home[0] * home[0] + (double)home[1] * home[1]);
    if ((double)range < back) speed = 0;                 /* no farther than that from its place */
    if (a->state == COMES && speed && ohb_doing_too_tight(a, t, t->turn)) a->state = TOO_CLOSE;
    const int now = a->least != a->state;                /* it has only just made up its mind */
    a->least = a->state;
    switch (a->state) {
    case COMES:
        if (!speed) { if (ohb_doing_seen(b, a) < 0) a->state = HOME; }
        else if (!now && close > a->far) a->state = CLOSE;
        break;
    case HOME:
        memcpy(to, a->way, sizeof to), speed = ohb_whole(back);
        if (back < 524288.0) a->state = LURKS;
        break;
    case TOO_CLOSE:                                      /* the original leaves where to by chance: away from him, it seems to have meant */
        if (in_caves) a->state = LURKS, memset(a->velocity, 0, sizeof a->velocity);
        else {
            how = OHB_FLY_AWAY;
            if (!now && a->far > 0x80000) a->state = HOME;
        }
        break;
    case CLOSE:
        if (!speed) { if (ohb_doing_seen(b, a) < 0) a->state = HOME; }
        else if (!now && close > a->far) {
            if (in_caves) how = OHB_FLY_LEADING, speed = 0;
            else how = OHB_FLY_BACK, speed = b->ahead > speed ? b->ahead : speed;
        }
        break;
    case LURKS:
        speed = 0, how = OHB_FLY_LEADING;
        if (!now && a->far < range) a->state = COMES;
        break;
    default: break;
    }
    if (in_caves && !ohb_doing_faces(a, to)) speed = 0, memset(a->velocity, 0, sizeof a->velocity);
    ohb_doing_steers(b, a, t, (float)speed, (float)t->turn, 1.0f, to, how);
    if (ohb_doing_sees(b, a) == OHB_AHEAD) ohb_doing_fires(b, a, t, 0, t->bolt);
    if (t->second && (int32_t)((uint32_t)t->second_at << 16) > a->far) ohb_doing_leads(b, a, t), ohb_doing_fires_second(b, a, t);
    if (now || a->far >= 0x40000 || (a->state != CLOSE && a->state != COMES && a->state != LURKS)) return;
    ohb_doing_bursts(b, a, to, 0x80000, 0x8000);
}
/* That is the end of it, and hard on him, if he is there. */
void ohb_doing_bursts(OhbBattle *b, OhbActor *a, const int32_t at[3], int32_t reach, int32_t harm) {
    ohb_actor_hurt(b, a, 0x10000, OHB_ARM_NONE, at);
    if (ohb_within(at, b->quarry->at, reach + 1)) ohb_player_hurt(b, harm);
}
