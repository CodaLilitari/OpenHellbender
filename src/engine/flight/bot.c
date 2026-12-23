/* bot.c - see bot.h */
#include "bot.h"
#include "../math/way.h"

#include <math.h>
#include <string.h>

enum { UNIT = 0x10000 };

static uint32_t chance(OhbBot *o, uint32_t of) {         /* 0 to of - 1 */
    o->chance ^= o->chance << 13, o->chance ^= o->chance >> 17, o->chance ^= o->chance << 5;
    return o->chance % of;
}
void ohb_bot_begin(OhbBot *o, uint32_t from, int32_t skill) {
    memset(o, 0, sizeof *o);
    o->chance = from ? from : 1, o->skill = skill, o->after = -1;
}

static float along(const OhbShip *s, const float way[3], int axis) {
    return (way[0] * (float)s->axis[0][axis] + way[1] * (float)s->axis[1][axis] + way[2] * (float)s->axis[2][axis]) / 65536.0f;
}
/* How much of the way is free, so far ahead, so much to the right and up: a trace goes no farther than a cell at once. */
static float room(const OhbSolids *all, const OhbShip *s, float right, float up, float far) {
    const int parts = (int)(far / 6.0f) + 1;
    int32_t from[3], to[3];
    memcpy(from, s->at, sizeof from);
    for (int k = 1; k <= parts; k++) {
        const float so_far = far * (float)k / (float)parts;
        for (int i = 0; i < 3; i++) to[i] = s->at[i] + (int32_t)(((float)s->axis[i][2] + (float)s->axis[i][0] * right + (float)s->axis[i][1] * up) * so_far / sqrtf(1 + right * right + up * up));
        OhbHit hit = { .when = 0x10000 };
        ohb_trace(all, from, to, OHB_SOLID_ALL, &hit);
        if (hit.hit) return ((float)(k - 1) + (float)hit.when / 65536.0f) / (float)parts;
        memcpy(from, to, sizeof from);
    }
    return 1.0f;
}
static int16_t stick(float v) { return (int16_t)(32767.0f * (v > 1 ? 1 : v < -1 ? -1 : v)); }

/* Together: the way to what he is to do next, in units, over the hills between; 1 when that is something to shoot at. */
static int to_do(const OhbFlight *f, const OhbPilot *me, const OhbShip *ship, float way[3]) {
    const OhbBattle *b = &f->scene->battle;
    const OhbHeights h = ohb_heights(&f->world->terrain);
    const int32_t aim = b->goal[me->now].aim;
    const int shoots = aim == OHB_DESTROY || aim == OHB_GUARDIAN || aim == OHB_DESTROY_ONE;
    for (int i = 0; i < 3; i++) way[i] = (float)ohb_less(me->there[i], ship->at[i]) / UNIT;
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (flat > (shoots ? 45 : 60)) {
        int32_t high = -OHB_OPEN;
        for (int k = 0; k < 4; k++) {
            const int32_t low = ohb_ground_at(&h, ship->at[0] + (int32_t)(way[0] / flat * (float)(k * 10) * UNIT), ship->at[2] + (int32_t)(way[2] / flat * (float)(k * 10) * UNIT));
            if (low > high) high = low;
        }
        way[1] = (float)(high - ship->at[1]) / UNIT + 22;
    } else if (aim == OHB_WAY_DOWN || aim == OHB_JUMP) way[1] += aim == OHB_JUMP ? 9 : -12;
    return shoots;
}

OhbAsk ohb_bot_asks(OhbBot *o, const OhbFlight *f, int pilot) {
    static const struct { float turns, off; int32_t shoots; } can[4] = { { 1.2f, 0.10f, 25 }, { 1.8f, 0.06f, 45 }, { 2.4f, 0.03f, 70 }, { 3.0f, 0.015f, 100 } };
    const OhbScene *s = f->scene;
    const OhbBattle *b = &s->battle;
    const OhbPilot *me = &s->pilot[pilot];
    const OhbShip *ship = &f->several.ship[pilot];
    const int skill = o->skill < 0 ? 0 : o->skill > 3 ? 3 : o->skill;
    OhbAsk a = { 0, 0, 0, OHB_ASKS_LEVEL, 0, 0 };
    if (me->arms.hull <= 0) {                            /* another ship, soon */
        o->after = -1;
        if (!chance(o, 40)) a.does |= OHB_ASKS_FIRE;
        return a;
    }
    const OhbSolids all = ohb_scene_solids(s);
    if (o->after < 0 || !ohb_flies(b, o->after) || s->pilot[o->after].hidden || o->since > 600) o->after = ohb_nearest(b, ship->at, pilot), o->since = 0;
    o->since++;
    float way[3] = { 0, 0, 0 }, far = 1e9f;
    int shoots = o->after >= 0;
    if (o->after >= 0) {                                 /* where he will be when a bolt gets there */
        const OhbShip *his = &f->several.ship[o->after];
        const float when = (float)ohb_far(ship->at, his->at) / (float)(0x800000);
        far = (float)ohb_far(ship->at, his->at) / UNIT;
        for (int i = 0; i < 3; i++) way[i] = ((float)ohb_less(his->at[i], ship->at[i]) + (float)his->velocity[i] * when) / UNIT;
    } else if (b->sides == OHB_TOGETHER) {
        shoots = to_do(f, me, ship, way), far = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        if (b->goal[me->now].aim == OHB_BEACON_HERE && fabsf(way[0]) < 7 && fabsf(way[2]) < 7 && !(o->since % 30)) a.does |= OHB_ASKS_BEACON;
        if (shoots && far < 22 && o->veers <= 0) o->veers = 50, o->veer[0] = (int32_t)chance(o, 3) - 1, o->veer[1] = 1;   /* away over it, and back */
    } else for (int i = 0; i < 3; i++) way[i] = (float)ship->axis[i][2] / UNIT * 40;
    if (!(o->since % 45)) for (int i = 0; i < 2; i++) o->aim[i] = ((float)chance(o, 2001) / 1000.0f - 1.0f) * can[skill].off;

    const float ahead = along(ship, way, 2), right = along(ship, way, 0), up = along(ship, way, 1), size = sqrtf(ahead * ahead + right * right + up * up) + 0.001f;
    float turn = right / size + o->aim[0], climb = up / size + o->aim[1];
    if (ahead < 0) turn = turn < 0 ? -1.0f : 1.0f;       /* he is behind: round */
    /* Not into what stands in the way: to the side with the most room. */
    const float free = room(&all, ship, 0, 0, 22);
    if (free < 1 && o->veers <= 0) {
        static const float side[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
        float best = -1;
        for (int i = 0; i < 8; i++) {
            const float here = room(&all, ship, side[i][0], side[i][1], 26) + (side[i][0] * turn + side[i][1] * climb > 0 ? 0.1f : 0) + (float)chance(o, 100) / 2000.0f;
            if (here > best) best = here, o->veer[0] = (int32_t)side[i][0], o->veer[1] = (int32_t)side[i][1];
        }
        o->veers = 12 + (int32_t)chance(o, 12);
    }
    const int veers = o->veers-- > 0;
    if (veers) turn = (float)o->veer[0], climb = (float)o->veer[1];
    else if (far < 14 && ahead > 0 && shoots) turn += 0.6f;   /* past him, not through him */
    a.turn = stick(turn * (veers ? 1 : can[skill].turns)), a.up = stick(climb * (veers ? 1 : can[skill].turns));

    const int32_t wants = free < 0.5f ? 0x5000 : far < 40 ? 0xA000 : 0xFFFF;
    if (ship->throttle < wants - 0x800) a.does |= OHB_ASKS_FASTER;
    if (ship->throttle > wants + 0x800) a.does |= OHB_ASKS_SLOWER;
    if (far > 160 && far < 1e8f && free >= 1 && ahead > 0.9f * size && me->arms.ammunition[OHB_ARM_TURBO][0] > 0x2000) a.does |= OHB_ASKS_TURBO;
    if (!shoots) return a;

    /* What for: missiles that find him when he is far, rockets when he is near and ahead, and else the guns. */
    const int32_t (*left)[2] = me->arms.ammunition;
    const int seen = ahead > 0 && ahead / size > 0.97f - 0.04f * (float)(3 - skill);
    int32_t weapon = OHB_ARM_VALKYRIE;
    if (far > 50 && left[OHB_ARM_CLUSTER][0]) weapon = OHB_ARM_CLUSTER;
    else if (far > 40 && left[OHB_ARM_VIPER][0]) weapon = OHB_ARM_VIPER;
    else if (far > 40 && left[OHB_ARM_CRUISE][0]) weapon = OHB_ARM_CRUISE;
    else if (far < 45 && left[OHB_ARM_DEAD_ON][0] && ahead / size > 0.99f) weapon = OHB_ARM_DEAD_ON;
    else if (left[OHB_ARM_RAPID_FIRE][0]) weapon = OHB_ARM_RAPID_FIRE;
    if (me->arms.weapon != weapon && me->arms.weapon != OHB_ARM_TURBO && !(o->since % 20)) a.chosen = (uint8_t)weapon;
    if (seen && far < 150 && (int32_t)chance(o, 100) < can[skill].shoots) a.does |= OHB_ASKS_FIRE;
    if (me->arms.weapon_energy < 0x6000 && me->arms.energy > 0x8000 && !(o->since % 30)) a.does |= OHB_ASKS_TO_WEAPONS;
    if (me->arms.shield < 0x6000 && me->arms.energy > 0x8000 && o->since % 30 == 15) a.does |= OHB_ASKS_TO_SHIELD;
    return a;
}
