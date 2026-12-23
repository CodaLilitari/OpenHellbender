/* fighters.c - see doings.h: what goes on in the mind of one that flies after him */
#include "doings.h"
#include "../math/angle.h"
#include "../math/way.h"

#include <string.h>

/* What they are at, by the original's numbers. Of one that he is close behind, BREAKS_LEFT to BREAKS_UP choose where it breaks away to, and
 * BREAKS goes there. */
enum { ATTACKS = 200, LEAVES = 201, WAITS = 900, DODGES = 2000, STALKS = 2002, BREAKS_LEFT = 2008, BREAKS_RIGHT = 2009, BREAKS_UP = 2011, BREAKS = 2012, GOES_HOME = 3000 };
enum { NOWHERE_NEAR = 0x8000000 };
static int32_t units(int32_t n) { return ohb_signed32((uint32_t)n << 16); }

static void begins(OhbActor *a) {
    for (int i = 0; i < 3; i++) a->push[i] = a->twist[i] = 0;
    a->state = ATTACKS, a->far = NOWHERE_NEAR;
}
/* Its other gun, if it has one, when he is near enough for it. */
static void second(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    if (t->second && units(t->second_at) > a->far) ohb_doing_leads(b, a, t), ohb_doing_fires_second(b, a, t);
}

/* A fighter (0x4967B0). */
void ohb_doing_fighter(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbBody *him = b->quarry;
    int32_t to[3] = { him->at[0], him->at[1], him->at[2] }, speed = t->speed, turn = t->turn;
    float boost = 1.0f;
    OhbFly how = OHB_FLY_AT;
    if (!a->state) { begins(a), a->bolt = t->bolt; return; }
    if (a->state == OHB_STATE_FALLS) { ohb_doing_falls(b, a, t); return; }
    if (a->state == ATTACKS && ohb_doing_too_tight(a, t, turn)) a->state = DODGES;
    const int32_t opens = units(t->opens_at), turns = units(t->turns_at);
    const OhbView view = ohb_doing_view(b, a);
    if (view == OHB_VIEW_NOSES && a->far < 0x200000) a->state = LEAVES;
    if (view == OHB_VIEW_CHASED && a->state != BREAKS) {
        if (b->ahead * 2 > speed) boost = 2.0f, speed = b->ahead * 2;
        a->state = a->angle[1] <= 5461 && a->angle[1] >= -5461 ? BREAKS_UP : a->angle[1] > 0 ? BREAKS_LEFT : BREAKS_RIGHT;
    }
    if (view == OHB_VIEW_BESIDE && opens > a->far) speed = b->ahead;
    switch (a->state) {
    case ATTACKS:
        if (view == OHB_VIEW_BESIDE) how = OHB_FLY_LEADING;
        if (turns > a->far) a->state = LEAVES;
        break;
    case LEAVES:
        if (b->ahead * 2 > speed) speed = b->ahead * 2;
        how = OHB_FLY_AWAY, turn /= 8;
        if (opens < a->far) a->state = ATTACKS;
        break;
    case WAITS: speed = 0, how = OHB_FLY_LEADING; break;
    case DODGES:
        if (b->ahead * 2 > speed) speed = b->ahead * 2;
        how = OHB_FLY_AWAY;
        if (opens < a->far) a->state = ATTACKS;
        break;
    case BREAKS_LEFT: case BREAKS_RIGHT: case BREAKS_UP: {
        const OhbSinCos h = ohb_angle((uint32_t)him->angle[2]);
        const int32_t side = a->state == BREAKS_UP ? 0 : a->state == BREAKS_LEFT ? -1 : 1;
        a->way[0] = ohb_add(him->at[0], side * mul16(0x100000, h.cosine));
        a->way[1] = side ? him->at[1] : him->at[1] + 0x100000;
        a->way[2] = ohb_add(him->at[2], -side * mul16(0x100000, h.sine));
        a->state = BREAKS, a->least = NOWHERE_NEAR;
        break;
    }
    case BREAKS:                                         /* till it does not come nearer any more */
        memcpy(to, a->way, sizeof to);
        if (a->least > a->far) a->least = a->far; else a->state = LEAVES;
        break;
    default: break;
    }
    ohb_doing_steers(b, a, t, (float)speed, (float)turn, boost, to, how);
    if (opens > a->far && a->sees == OHB_AHEAD) ohb_doing_fires(b, a, t, 0, speed * 2);
    second(b, a, t);
}
/* One that takes off again after half a minute, into the clouds, and is gone (0x4210D0). */
void ohb_doing_visitor(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    if (!a->state) a->timer = 0;
    if (a->state == GOES_HOME) {
        const int32_t to[3] = { a->at[0], b->clouds, a->at[2] };
        if (ohb_within(a->at, to, 200000)) ohb_burst_round(b, a->at, 0), a->toughness = 0;
        ohb_aim(a->at, to, &a->goal_angle[0], &a->goal_angle[2]);
        ohb_doing_glides(b, a, t, t->speed + a->quick[0], t->turn + a->quick[1]);
        return;
    }
    ohb_doing_fighter(b, a, t);
    a->timer += b->seconds;
    if (a->timer > 0x1E0000) a->timer = 0, a->state = GOES_HOME;
}
/* One that hides from missiles, five seconds at most and three once there is none any more (0x422F20). */
void ohb_doing_hider(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int32_t me = (int32_t)(a - b->actors.actor);
    const OhbMissile *after = NULL;
    ohb_doing_fighter(b, a, t);
    for (const OhbMissile *m = b->missile; m < b->missile + OHB_MISSILES && !after; m++) if (m->speed && m->target == me && m->owner != me) after = m;
    if (!a->hidden) {
        if (!after || after->age <= 0x10000) return;
        a->hidden = 1, a->hidden_for = 0;
        b->host.sound(b->host.who, "cloak-b.wav", OHB_SOUND_NEAR, a->at);
        return;
    }
    a->hidden_for += b->seconds;
    if (a->hidden_for <= (after ? 0x50000 : 0x30000)) return;
    a->hidden = 0;
    b->host.sound(b->host.who, "uncloak2.wav", OHB_SOUND_NEAR, a->at);
    a->hidden_for = 0;
}

/* One that has to be shot from behind: nose to nose with one who is slow it backs away, and blows itself up when it is hit then (0x498190). */
void ohb_doing_rammer(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbBody *him = b->quarry;
    int32_t to[3] = { him->at[0], him->at[1], him->at[2] }, speed = t->speed;
    const int32_t turn = t->turn, opens = units(t->opens_at);
    OhbFly how = OHB_FLY_AT;
    int backs = 0;
    if (!a->state) begins(a), a->least = a->toughness;
    if (a->state == OHB_STATE_FALLS) { ohb_doing_falls(b, a, t); return; }
    if (a->state != DODGES && ohb_doing_too_tight(a, t, turn)) a->state = DODGES;
    if (a->state != DODGES) {
        const OhbView view = ohb_doing_view(b, a);
        if (view == OHB_VIEW_NOSES && opens > a->far) a->state = LEAVES;
        if (view == OHB_VIEW_CHASES && a->far < 0x180000 && b->ahead > speed) speed = b->ahead;
        if (view == OHB_VIEW_CHASED && speed < b->ahead * 2) speed = b->ahead * 2;
    }
    switch (a->state) {
    case ATTACKS:
        if (units(t->turns_at) > a->far || a->at[1] < t->size + ohb_below(&b->ground, a->at[0], a->at[1], a->at[2]) + 16) a->state = LEAVES;
        break;
    case LEAVES:
        how = OHB_FLY_AWAY;
        if (opens < a->far) a->state = ATTACKS;
        break;
    case DODGES:
        how = OHB_FLY_AWAY;
        if (b->ahead < 0x20000 && a->far < 0x200000) {
            how = OHB_FLY_BACK, backs = 1;
            if (a->velocity[2] > 0) a->velocity[2] = 0;
        }
        if (opens < a->far) a->state = ATTACKS;
        break;
    case STALKS:
        how = OHB_FLY_LEADING, speed = b->ahead;
        if (opens < a->far) a->state = ATTACKS;
        break;
    default: break;
    }
    ohb_doing_steers(b, a, t, (float)speed, (float)turn, 1.0f, to, how);
    if (a->far < 0x400000 && a->sees == OHB_AHEAD) ohb_doing_fires(b, a, t, 0, t->bolt);
    second(b, a, t);
    if (backs && a->toughness != a->least) {
        const int32_t at[3] = { a->at[0], a->at[1], a->at[2] };
        ohb_doing_bursts(b, a, at, 0x200000, 0x4000);
    }
    a->least = a->toughness;
}

/* One that flies ahead of him and leaves a mine in his way (0x496060). */
void ohb_doing_layer(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbBody *him = b->quarry;
    int32_t to[3] = { him->at[0], him->at[1], him->at[2] }, speed = t->speed, turn = t->turn;
    OhbFly how = OHB_FLY_AT;
    if (a->state == OHB_STATE_FALLS) { ohb_doing_falls(b, a, t); return; }
    if (!a->state) begins(a), a->least = NOWHERE_NEAR;
    if (a->state != DODGES && ohb_doing_too_tight(a, t, turn)) a->state = DODGES;
    const OhbView view = ohb_doing_view(b, a);
    switch (a->state) {
    case ATTACKS: if (view == OHB_VIEW_BESIDE) a->state = STALKS; break;
    case LEAVES:
        speed *= 2, turn /= 2, how = OHB_FLY_AWAY;
        if (units(t->opens_at) < a->far) a->state = ATTACKS;
        break;
    case DODGES:
        speed *= 2, turn /= 2, how = OHB_FLY_AWAY;
        if (a->far > 0x80000) a->state = STALKS;
        break;
    case STALKS:                                         /* 24 units ahead of him, till it does not come nearer to that any more */
        to[0] = ohb_add(to[0], mul16(him->axis[0][2], 0x180000)), to[2] = ohb_add(to[2], mul16(him->axis[2][2], 0x180000));
        if (a->least >= a->far) { a->least = a->far; break; }
        a->state = LEAVES, a->least = NOWHERE_NEAR;
        if (b->arms.hull > 0) {
            const double x = ohb_less(him->at[0], a->at[0]), z = ohb_less(him->at[2], a->at[2]);
            if (ohb_whole(sqrt(x * x + z * z)) > 0x80000) ohb_mine_laid(b, a->at, units(t->turns_at), t->damage);
        }
        break;
    default: break;
    }
    ohb_doing_steers(b, a, t, (float)speed, (float)turn, 1.0f, to, how);
    if (a->state == ATTACKS) second(b, a, t);
}

/* One that comes down on him from the clouds, and shoots from beside him (0x497050). */
void ohb_doing_diver(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbBody *him = b->quarry;
    int32_t to[3] = { him->at[0], him->at[1], him->at[2] }, speed = t->speed, turn = t->turn;
    OhbFly how = OHB_FLY_AT;
    if (!a->state) {
        begins(a), a->bolt = t->bolt;
        for (int i = 0; i < 3; i++) a->way[i] = a->at[i];
    }
    if (a->state == OHB_STATE_FALLS) { ohb_doing_falls(b, a, t); return; }
    a->sees = 0;
    if (a->state == ATTACKS && ohb_doing_too_tight(a, t, turn)) a->state = DODGES;
    const OhbView view = ohb_doing_view(b, a);
    const int over = view == OHB_VIEW_PAST || units(t->turns_at) > a->far;
    switch (a->state) {
    case ATTACKS:
        if (speed < b->ahead * 2) speed = b->ahead * 2;
        if (view == OHB_VIEW_BESIDE && a->far < 0x200000) a->state = STALKS; else if (over) a->state = LEAVES;
        break;
    case LEAVES:
        to[1] = b->clouds;
        if (speed < b->ahead * 2) speed = b->ahead * 2;
        if (a->at[1] > b->clouds || a->far > 0x300000) a->state = ATTACKS;
        break;
    case DODGES:                                         /* the original leaves by chance what it flies away from: from him, it seems to have meant */
        how = OHB_FLY_AWAY;
        if (a->far > 0x80000) a->state = LEAVES;
        break;
    case STALKS:
        if (b->ahead > speed) speed = b->ahead;
        how = OHB_FLY_LEADING, turn = 0x8000;
        if (over) a->state = LEAVES;
        break;
    default: break;
    }
    ohb_doing_steers(b, a, t, (float)speed, (float)turn, 1.0f, to, how);
    if (a->sees == OHB_AHEAD) ohb_doing_fires(b, a, t, 0, speed * 2);
    second(b, a, t);
}
