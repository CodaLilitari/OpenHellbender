/* actors.c - see actors.h and battle.h */
#include "battle.h"
#include "../math/vector.h"
#include "../math/way.h"

#include <string.h>

static int32_t chance(const OhbBattle *b) { return b->host.chance(b->host.who); }
static void place(int32_t to[3], const int32_t from[3]) { for (int i = 0; i < 3; i++) to[i] = from[i]; }

/* ---- where it is, and whether something is within it ------------------- */
void ohb_actor_corner(const OhbBattle *b, const OhbActor *a, const OhbActorType *t, int32_t n, int32_t out[3]) {
    int32_t c[3];
    b->host.corner(b->host.who, t, n, c);
    for (int i = 0; i < 3; i++) out[i] = a->at[i] + mul16(c[2], a->axis[i][2]) + mul16(c[1], a->axis[i][1]) + mul16(c[0], a->axis[i][0]);
}
OhbObstacle ohb_actor_box(const OhbActor *a, const OhbActorType *t) {
    const int ruin = a->state == OHB_STATE_RUIN;
    OhbObstacle o;
    memcpy(o.at, a->at, sizeof o.at), memcpy(o.axis, a->axis, sizeof o.axis);
    memcpy(o.low, ruin ? t->ruin_low : t->low, sizeof o.low), memcpy(o.high, ruin ? t->ruin_high : t->high, sizeof o.high), o.radius = ruin ? t->ruin_size : t->size;
    return o;
}
int ohb_actor_solid(const OhbActorType *t) { return !t->kind || t->kind == 9; }
void ohb_actor_aim_at(const OhbBattle *b, const OhbActor *a, int32_t out[3]) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    if (t->spots) ohb_actor_corner(b, a, t, t->spot[0], out); else place(out, a->at);
}
void ohb_quarry(OhbBattle *b) {
    if (!b->hidden) *b->quarry = b->ship;
    for (int i = 0; i < b->actors.nears; i++) {
        const OhbActor *a = ohb_actor_near(&b->actors, i);
        const OhbActorType *t = ohb_actor_type(&b->actors, a);
        if (t->kind != 50 || !t->friendly) continue;
        place(b->quarry->at, a->at), place(b->quarry->angle, a->angle), memcpy(b->quarry->axis, a->axis, sizeof a->axis);
        return;
    }
}
int ohb_actor_at(const OhbBattle *b, OhbActor *a, const int32_t at[3], int32_t damage) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    const int parts = b->host.has_parts(b->host.who, t);
    if (t->spots && a->state != OHB_STATE_SHUT && !parts) {
        for (int i = 0; i < t->spots; i++) {
            int32_t c[3];
            ohb_actor_corner(b, a, t, t->spot[i], c);
            if (ohb_within(c, at, t->spot_size[i])) return 1;
        }
        return 0;
    }
    const int ruin = a->state == OHB_STATE_RUIN;
    const int32_t *low = ruin ? t->ruin_low : t->low, *high = ruin ? t->ruin_high : t->high;
    const int32_t d[3] = { ohb_less(at[0], a->at[0]), ohb_less(at[1], a->at[1]), ohb_less(at[2], a->at[2]) };
    for (int i = 0; i < 3; i++) {
        const int32_t along = mul16(d[0], a->axis[0][i]) + mul16(d[1], a->axis[1][i]) + mul16(d[2], a->axis[2][i]);
        if (low[i] > along || high[i] < along) return 0;
    }
    return !parts || b->host.parts_hit(b->host.who, a, at, damage);
}

/* ---- the end of one ---------------------------------------------------- */
void ohb_actor_blows_up(OhbBattle *b, const OhbActor *a, const OhbActorType *t) {
    static const uint8_t in_the_air[64] = { [1] = 1, [2] = 1, [4] = 1, [7] = 1, [8] = 1, [10] = 1, [11] = 1, [16] = 1, [17] = 1, [18] = 1, [25] = 1, [26] = 1,
        [28] = 1, [29] = 1, [32] = 1, [35] = 1, [38] = 1, [39] = 1, [40] = 1, [43] = 1, [44] = 1, [46] = 1, [48] = 1, [49] = 1, [50] = 1, [51] = 1, [52] = 1,
        [53] = 1, [54] = 1, [55] = 1, [56] = 1, [57] = 1, [58] = 1, [59] = 1, [60] = 1, [63] = 1 };
    const int32_t at[3] = { a->at[0] + t->middle[0], a->at[1] + t->middle[1], a->at[2] + t->middle[2] };
    if (t->kind == 33) ohb_blast(b, at, t->radius / 2, OHB_BLAST_WATER, 0), b->destroyed[2]++;
    else if ((uint32_t)t->kind > 63 || in_the_air[t->kind]) ohb_blast(b, at, t->radius, OHB_BLAST_AIR, OHB_BLAST_PIECES), b->destroyed[1]++;
    else ohb_blast(b, at, t->radius, OHB_BLAST_GROUND, OHB_BLAST_PIECES), b->destroyed[0]++;
}
void ohb_actor_dies(OhbBattle *b, OhbActor *a) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    const int32_t was = a->state;
    ohb_actor_blows_up(b, a, t);
    if (was == OHB_STATE_SHUT) a->state = OHB_STATE_OPENED, a->toughness = a->whole *= 2;
    if (was == OHB_STATE_STANDS) a->state = OHB_STATE_RUIN, a->toughness = a->whole *= 2;
    if (t->kind == 2 || t->kind == 4 || t->kind == 7 || (t->kind >= 43 && t->kind <= 45))   /* now and then one falls out of the sky */
        if (chance(b) < (was == OHB_STATE_LANDED ? 0x3FFF : 0x1FFF)) a->state = OHB_STATE_FALLS, a->toughness = a->whole * 2;
    if (a->state == OHB_STATE_RUIN && a->toughness <= 0) return;
    if (!t->leaves || t->leaves < chance(b) * 100 / 0x7FFF) return;
    ohb_gift_left(b, a->at, t->what == -1 ? chance(b) * OHB_GIFT_KINDS / 0x7FFF : t->what);
}

void ohb_actor_hurt(OhbBattle *b, OhbActor *a, int32_t damage, int32_t weapon, const int32_t at[3]) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    int missile = 0;
    if (weapon >= OHB_ARM_SERVO_KINETIC && weapon <= OHB_ARM_RAPID_FIRE) damage = mul16(damage, t->laser);
    else if (weapon == OHB_ARM_VALKYRIE) damage = mul16(damage, t->cannon);
    else if (weapon == OHB_ARM_DEAD_ON || weapon == OHB_ARM_VIPER || (weapon >= OHB_ARM_CRUISE && weapon <= OHB_ARM_MINE)) damage = mul16(damage, t->missile), missile = 1;
    a->toughness -= damage;
    if (a->toughness <= 0) {
        const int32_t me = b->me, by = b->sides == OHB_TOGETHER ? b->by : -1;
        ohb_actor_dies(b, a);
        if (t->friendly) b->wards_lost++; else if (by >= 0) b->pilot[by].kills++;
        if (b->wards_lost >= 3) b->failed = 1;
        if (!ohb_goal_left(b)) return;
        if (by >= 0) b->me = by;                         /* she says it to him who did it */
        b->host.say_of(b->host.who, t->destroyed), b->me = me;
        return;
    }
    ohb_blast(b, at, 60000, OHB_BLAST_AIR, OHB_BLAST_QUIET);                     /* 0x47F170 */
    if (missile) ohb_blast_cloud(b, at, 0x10000, 3);
    if (t->kind != 33 && (b->pieces == 2 || chance(b) <= 0x2000)) ohb_piece(b, a->at, t->kind == 2 || t->kind == 4 || t->kind == 7);
}

/* ---- what a hit does to one that flies --------------------------------- */
void ohb_actor_pushed(OhbBattle *b, OhbActor *a, const int32_t at[3], const int32_t was[3]) {
    static const uint8_t feels[65] = { [7] = 1, [38] = 1, [39] = 1, [43] = 1, [44] = 1, [45] = 1, [49] = 1, [53] = 1, [54] = 1, [55] = 1, [56] = 1, [57] = 1, [58] = 1,
        [59] = 1, [60] = 1, [61] = 1, [64] = 1 };
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    if ((uint32_t)t->kind > 64 || !feels[t->kind]) return;
    const OhbObstacle o = ohb_actor_box(a, t);
    const OhbSolids only = { b->ground, &o, 1 };
    OhbHit hit = { .when = 0x10000 };
    ohb_trace(&only, was, at, OHB_SOLID_THINGS, &hit);
    if (!hit.hit) return;
    /* 0x493AF0: as long as 1 along the way, and what that turns it by, about the map's middle: the original's, and so it is as good as by chance. */
    float from[3], way[3], turn[3], most[3];
    for (int i = 0; i < 3; i++) from[i] = (float)hit.at[i], way[i] = (float)ohb_less(at[i], was[i]);
    ohb_v_scale(from, from, 0x1p-26f), ohb_v_unit(way, way), ohb_v_scale(way, way, 65536.0f);
    for (int i = 0; i < 3; i++) a->push[i] = ohb_whole(way[i]);
    ohb_v_scale(way, way, 4.793690095539205e-05f), ohb_v_cross(turn, way, from), ohb_v_scale(turn, turn, 10430.3779296875f);
    ohb_v_unit(most, turn), ohb_v_scale(most, most, 65536.0f);
    for (int i = 0; i < 3; i++) {
        const float m = most[i] < 0.0f ? -most[i] : most[i];
        a->twist[i] = ohb_whole(turn[i] > m ? m : turn[i] < -m ? -m : turn[i]);
    }
}

/* ---- which one --------------------------------------------------------- */
static void is_hit(OhbBattle *b, const OhbActor *a) {
    b->hit = a;
    if (b->sides == OHB_TOGETHER && b->me < 0 && b->by >= 0) b->pilot[b->by].hit = 1 + (int32_t)(a - b->actors.actor);
}
OhbActor *ohb_actors_hit(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t weapon) {
    int32_t there[3];
    place(there, at);
    for (int i = 0; i < b->actors.nears; i++) {
        OhbActor *a = ohb_actor_near(&b->actors, i);
        if (a->toughness <= 0 || !a->near || !ohb_actor_at(b, a, there, damage)) continue;
        ohb_actor_hurt(b, a, damage, weapon, there), is_hit(b, a);
        return a;
    }
    return NULL;
}
OhbActor *ohb_ward_hit(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t weapon) {
    for (int i = 0; i < b->actors.nears; i++) {
        OhbActor *a = ohb_actor_near(&b->actors, i);
        const OhbActorType *t = ohb_actor_type(&b->actors, a);
        if (t->kind != 50 || !t->friendly) continue;
        if (a->toughness <= 0 || !ohb_actor_at(b, a, at, damage)) return NULL;
        ohb_actor_hurt(b, a, damage, weapon, at);
        if (a->toughness <= 0) b->failed = 1;
        is_hit(b, a);
        return a;
    }
    return NULL;
}
void ohb_actors_about(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage, int32_t weapon) {
    for (OhbActor *a = b->actors.actor; a < b->actors.actor + b->actors.actors; a++) {
        if (!a->near || !ohb_within(at, a->at, ohb_add(reach, 1))) continue;
        const int32_t there[3] = { a->at[0], a->at[1], a->at[2] };
        ohb_actor_hurt(b, a, damage, weapon, there);
    }
}
