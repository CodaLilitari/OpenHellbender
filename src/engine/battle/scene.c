/* scene.c - see scene.h */
#include "scene.h"
#include "../math/angle.h"
#include "../math/way.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- what the battle asks for ------------------------------------------ */
static OhbScene *scene(void *who) { return (OhbScene *)who; }
/* It is about him whose cockpit this is; or, of several who fly, about all of them. */
static int his(const OhbScene *s) { return !s->battle.pilot || s->battle.me < 0 || s->battle.me == s->local; }
static int32_t chance(void *who) {                       /* the C library's that the original was made with */
    OhbScene *s = scene(who);
    s->chance = s->chance * 214013u + 2531011u;
    return (int32_t)(s->chance >> 16 & 0x7FFF);
}
static int32_t flicker(void *who) {
    OhbScene *s = scene(who);
    s->flicker = s->flicker * 214013u + 2531011u;
    return (int32_t)(s->flicker >> 16 & 0x7FFF);
}
static int sound(void *who, const char *name, OhbSoundOf of, const int32_t at[3]) {
    OhbScene *s = scene(who);
    if (!at && !his(s)) {                                /* in another one's cockpit: his guns are heard from there, and what his ship does; the rest is his alone */
        if (of != OHB_SOUND_FIRED && of != OHB_SOUND_NEAR) return -1;
        at = s->battle.ship.at, of = of == OHB_SOUND_FIRED ? OHB_SOUND_THEIRS : of;
    }
    if (s->noises == OHB_NOISES) return -1;
    OhbNoise *n = &s->noise[s->noises];
    memset(n, 0, sizeof *n);
    strncpy(n->name, name, sizeof n->name - 1), n->of = of, n->here = !at;
    if (at) memcpy(n->at, at, sizeof n->at);
    return s->noises++;
}
static void light(void *who, const int32_t at[3], int32_t reach, int32_t bright) {
    OhbScene *s = scene(who);
    if (s->glows == OHB_GLOWS) return;
    OhbGlow *g = &s->glow[s->glows++];
    memcpy(g->at, at, sizeof g->at), g->reach = reach, g->bright = bright;
}
static void shaken(void *who) {
    OhbScene *s = scene(who);
    if (s->battle.pilot) s->battle.pilot[s->battle.me].shield = 0x4000;
    if (his(s)) s->shaken = 0x2000, s->shield = 0x4000;
}
static void trace(void *who, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit) {
    const OhbSolids all = ohb_scene_solids(scene(who));
    ohb_trace(&all, from, to, look_at, hit);
}
static void struck(void *who, const int32_t at[3], int32_t weapon) { ohb_world_shot(scene(who)->world, at, weapon); }
static int moving(void *who, const int32_t at[3]) { return ohb_quakes_moving(&scene(who)->world->quakes, at); }
static int lamp(void *who, const int32_t at[3], const int32_t was[3]) { return ohb_world_lamp_shot(scene(who)->world, at, was); }
static const OhbModel *model(void *who, const OhbActorType *t) {
    const OhbScene *s = scene(who);
    const int shape = s->shape[0][t - s->battle.actors.type];
    return shape < 0 ? NULL : &s->world->shape[shape].model;
}
static void corner(void *who, const OhbActorType *t, int32_t n, int32_t out[3]) {
    const OhbModel *m = model(who, t);
    out[0] = out[1] = out[2] = 0;
    if (m) ohb_model_point(m, n, scene(who)->world->seconds, out);
}
static int has_parts(void *who, const OhbActorType *t) { const OhbModel *m = model(who, t); return m && m->angle; }
/* The first part that a place is in feels it; those that hang on it go with it when it does not last (0x46E4F0). */
static void part_goes(OhbScene *s, const OhbModel *m, OhbActor *a, int part, int depth) {
    a->part[part] = 0;
    ohb_blast(&s->battle, a->at, 0x10000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
    for (int i = 0; i < m->parts && i < OHB_PARTS && depth < OHB_PARTS; i++) if (m->part[i].parent == part && i != part && a->part[i] > 0) part_goes(s, m, a, i, depth + 1);
}
static int32_t left(const OhbModel *m, const OhbActor *a) {   /* 0x46E4A0 */
    int32_t sum = 0;
    for (int i = 0; i < m->parts && i < OHB_PARTS; i++) sum += a->part[i];
    return m->part[0].leg ? sum : a->part[0];
}
static int parts_hit(void *who, OhbActor *a, const int32_t at[3], int32_t damage) {
    OhbScene *s = scene(who);
    const OhbModel *m = model(who, ohb_actor_type(&s->battle.actors, a));
    float local[3];
    if (!m) return 0;
    for (int i = 0; i < 3; i++) {
        local[i] = 0;
        for (int k = 0; k < 3; k++) local[i] += (float)ohb_less(at[k], a->at[k]) / 65536.0f * (float)a->axis[k][i] / 65536.0f;
    }
    for (int p = 0; p < m->parts && p < OHB_PARTS; p++) {
        if (a->part[p] <= 0) continue;
        const OhbPose pose = ohb_model_pose(m, p, s->world->seconds);
        int in = 1;
        for (int i = 0; i < 3 && in; i++) {
            float along = 0;
            for (int k = 0; k < 3; k++) along += (local[k] - pose.at[k]) * pose.axis[i][k];
            in = along > m->part[p].low[i] && along < m->part[p].high[i];
        }
        if (!in) continue;
        if (!m->part[0].leg) a->part[0] = a->part[0] < damage ? 0 : a->part[0] - damage;
        if (m->part[p].leg) {
            a->part[p] -= damage;
            if (a->part[p] < 0) part_goes(s, m, a, p, 0);
        }
        a->toughness = left(m, a);
        return 1;
    }
    return 0;
}
static void speaks(OhbScene *s, int32_t number, const char *file) {
    if (s->says == OHB_SAYS || !his(s)) return;
    OhbSaid *a = &s->said[s->says++];
    memset(a, 0, sizeof *a), a->number = number, strncpy(a->file, file, sizeof a->file - 1);
}
static void say_of(void *who, const char *name) { if (name && name[0]) speaks(scene(who), -1, name); }
static int32_t gift_size(void *who, int32_t kind) {
    const OhbScene *s = scene(who);
    const int shape = kind >= 0 && kind < OHB_GIFT_KINDS ? s->gift_shape[kind] : -1;
    int32_t box[4][3];
    return shape < 0 ? 0x10000 : ohb_model_box(&s->world->shape[shape].model, box[0], box[1], box[2], box[3]);
}
static void begins(void *who, int32_t goal) { ohb_world_objective(scene(who)->world, goal); }
static void music(void *who, const char *name) {
    OhbScene *s = scene(who);
    memset(s->music, 0, sizeof s->music);
    if (name) strncpy(s->music, name, sizeof s->music - 1);
}
static void say(void *who, int32_t number) { speaks(scene(who), number, ""); }
static void show(void *who, const char *text, int32_t seconds) {
    OhbScene *s = scene(who);
    if (!his(s)) return;
    memset(s->shown, 0, sizeof s->shown), strncpy(s->shown, text, sizeof s->shown - 1), s->shown_for = seconds;
}
static void nothing(void *who) { (void)who; }
static void turbo(void *who, int on) {
    OhbScene *s = scene(who);
    int32_t *burns = s->battle.pilot ? &s->battle.pilot[s->battle.me].turbo : &s->turbo;
    if (on && !*burns) sound(who, "blast7.wav", OHB_SOUND_NEAR, NULL);
    if (!on && *burns) sound(who, "shut-dn7.wav", OHB_SOUND_NEAR, NULL);
    *burns = on;
}
static void lost(void *who, int32_t pilot, int32_t by) {
    OhbScene *s = scene(who);
    if (s->losses < OHB_LOSSES) s->loss[s->losses++] = (OhbLoss){ pilot, by };
}

/* As wide as a wide picture, whatever this one's shape is. */
static int in_sight(void *who, const int32_t at[3]) {
    const OhbBattle *b = &scene(who)->battle;
    double to[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) to[i] += (double)(k == 1 ? at[k] - b->eye[k] : ohb_less(at[k], b->eye[k])) * b->ship.axis[k][i];
    return to[2] > 0 && fabs(to[0]) <= to[2] * 16 / 9 && fabs(to[1]) <= to[2];
}

/* ---- the things -------------------------------------------------------- */
static void type(OhbScene *s, int n) {
    const OhbThingType *from = &s->world->things.type[n];
    OhbActorType *t = (OhbActorType *)&s->battle.actors.type[n];
    t->kind = from->kind, t->radius = from->radius;
    memcpy(t->origin, from->origin, sizeof t->origin), memcpy(t->name, from->model, sizeof t->name), memcpy(t->ruin, from->ruin, sizeof t->ruin);
    t->speed = from->a[0], t->turn = from->a[1], t->reload = from->a[2], t->damage = from->a[3], t->weapon = from->a[4];
    memcpy(t->said, from->said, sizeof t->said), t->muzzles = from->c[0], memcpy(t->muzzle, from->c + 1, sizeof t->muzzle);
    t->b[0] = from->b[0], t->b[1] = from->b[1], t->leaves = from->b[2], t->what = from->b[3];
    t->spots = from->hit[0];
    for (int i = 0; i < 8; i++) t->spot[i] = i < 3 ? from->hit[1 + 2 * i] : i == 3 ? from->hit[15] : 0, t->spot_size[i] = from->hit[2 + 2 * i];
    t->opens_at = from->attack[0], t->turns_at = from->attack[1], t->guardian = from->attack[2], t->unknown204[0] = from->attack[3];
    t->spread = from->second_weapon[0], t->second = from->second_weapon[1], t->second_at = from->second_weapon[2], t->bolt = from->second_weapon[3];
    memcpy(t->sound, from->sound, sizeof t->sound), t->path = from->path;
    t->cannon = from->damage[0], t->laser = from->damage[1], t->missile = from->damage[2], t->friendly = from->friendly;
    memcpy(t->escaped, from->escaped, sizeof t->escaped), memcpy(t->destroyed, from->destroyed, sizeof t->destroyed);
    s->shape[0][n] = ohb_world_shape(s->world, from->model), s->shape[1][n] = ohb_world_shape(s->world, from->ruin);
    if (s->shape[0][n] >= 0) t->size = ohb_model_box(&s->world->shape[s->shape[0][n]].model, t->low, t->high, t->middle, t->reach);
    if (s->shape[1][n] >= 0) t->ruin_size = ohb_model_box(&s->world->shape[s->shape[1][n]].model, t->ruin_low, t->ruin_high, t->ruin_middle, t->ruin_reach);
    if (t->kind == 6) memcpy(t->reach, t->high, sizeof t->reach);
    else if (t->kind < 0 || t->kind > 42 || !(0x63E07C07201ull >> t->kind & 1)) t->reach[0] = t->reach[1] = t->reach[2] = t->size;
}
static void actor(OhbScene *s, int n) {
    const OhbThing *from = &s->world->things.thing[n];
    OhbActor *a = &s->battle.actors.actor[n];
    memcpy(a->at, from->at, sizeof a->at), memcpy(a->angle, from->angle, sizeof a->angle);
    a->type = from->type, a->toughness = from->toughness;
    if (s->difficulty >= 2) a->toughness = s->difficulty == 2 ? a->toughness * 3 / 2 : a->toughness * 2;
    const OhbModel *m = model(s, ohb_actor_type(&s->battle.actors, a));
    if (m && m->angle) {                                 /* what its parts have, or the first of them */
        for (int i = 0; i < m->parts && i < OHB_PARTS; i++) a->part[i] = m->part[i].toughness;
        a->toughness = left(m, a);
    }
    a->whole = a->toughness, a->fine = 1, a->onward = 1;
    /* No two of a kind are quite alike (0x404E90). */
    a->reload = chance(s), a->spin = chance(s), a->timer = chance(s), a->rank = n & 3;
    a->quick[0] = a->quick[1] = (n & 3) == 1 ? 0x4000 : (n & 3) == 2 ? -0x8000 : (n & 3) == 3 ? -0x4000 : 0;
    if (ohb_actor_type(&s->battle.actors, a)->turn + a->quick[1] <= 0) a->quick[1] /= 2;
    ohb_ship_axes(a->axis, a->angle);
}
/* What the ship and its shots meet in their way. */
static void stands(OhbScene *s, const OhbActor *a, const OhbActorType *t) {
    OhbObstacle *o = &s->solid[s->solids++];
    const int ruin = a->state == OHB_STATE_RUIN;
    memcpy(o->at, a->at, sizeof o->at), memcpy(o->axis, a->axis, sizeof o->axis);
    memcpy(o->low, ruin ? t->ruin_low : t->low, sizeof o->low), memcpy(o->high, ruin ? t->ruin_high : t->high, sizeof o->high), o->radius = ruin ? t->ruin_size : t->size;
}
/* All of them, one after the other: those near enough do something, and only then are they there for the others and for shots (0x406650). */
static int in_reach(const OhbScene *s, const OhbActor *a) {
    const OhbBattle *b = &s->battle;
    if (!b->pilot) return ohb_sight_near(&s->sight, b->eye, a->at);
    for (int32_t i = 0; i < OHB_PILOTS; i++) if (ohb_flies(b, i) && ohb_sight_near(&s->sights[i], b->pilot[i].ship.at, a->at)) return 1;
    return 0;
}
static void things(OhbScene *s, int only_look) {
    OhbBattle *b = &s->battle;
    OhbActors *all = &b->actors;
    const int guardians = ohb_goal_sought(b, OHB_GUARDIAN) >= 0;   /* they are there only then */
    all->nears = 0, s->solids = 0, b->swarm = 0;
    for (int i = 0; i < all->actors; i++) {
        OhbActor *a = &all->actor[i];
        const OhbActorType *t = &all->type[a->type];
        memcpy(s->was[i].at, a->at, sizeof a->at), memcpy(s->was[i].angle, a->angle, sizeof a->angle);
        a->near = 0;
        if (a->toughness <= 0 || (t->guardian && !guardians) || !in_reach(s, a)) continue;
        if (!only_look && b->pilot) ohb_as(b, ohb_nearest(b, a->at, -1));   /* he is the one that it has to do with */
        if (!only_look) ohb_actor_step(b, a);
        a->near = 1, s->near[all->nears++] = (uint32_t)i;
        if (!t->kind || t->kind == 9) stands(s, a, t);
    }
    ohb_as(b, -1);
}
void ohb_scene_again(OhbScene *s) {
    OhbActors *all = &s->battle.actors;
    all->nears = 0, s->solids = 0;
    for (int i = 0; i < all->actors; i++) {
        const OhbActor *a = &all->actor[i];
        const OhbActorType *t = &all->type[a->type];
        memcpy(s->was[i].at, a->at, sizeof a->at), memcpy(s->was[i].angle, a->angle, sizeof a->angle);
        if (!a->near) continue;
        s->near[all->nears++] = (uint32_t)i;
        if (!t->kind || t->kind == 9) stands(s, a, t);
    }
}
/* What lies there from the beginning, each two of its sizes over the ground (0x426540). */
static void gifts(OhbScene *s) {
    static const char *const names[OHB_GIFT_KINDS] = {   /* 0x502288 */
        "f6rfl.bin", "powerpla.bin", "f6dc.bin", "f6dom.bin", "f6vip.bin", "powersup.bin", "powershe.bin", "powervis.bin", "powerinv.bin", "f6gmv.bin", "powerzap.bin", "powercan.bin",
        "f6cru.bin", "f6cls.bin", "f6mirv.bin", "f6mine.bin", "f6dam1.bin", "f6dam2.bin", "f6dam3.bin", "f6eng1.bin", "f6eng2.bin", "f6eng3.bin", "powercan.bin",
        "f6swep.bin", "f6swep.bin", "f6swep.bin", "f6swep.bin", "f6swep.bin", "f6swep.bin", "f6swep.bin", "f6swep.bin" };
    OhbBattle *b = &s->battle;
    for (int i = 0; i < OHB_GIFT_KINDS; i++) s->gift_shape[i] = ohb_world_shape(s->world, names[i]);
    for (int i = 0; i < s->world->pickups.pickups; i++) {
        const OhbPickup *p = &s->world->pickups.pickup[i];
        const int32_t size = gift_size(s, p->kind);
        s->gift[b->gifts++] = (OhbGift){ { p->at[0], ohb_below(&b->ground, p->at[0], p->at[1], p->at[2]) + size * 2, p->at[2] }, p->kind, size, 0 };
    }
}
static void looks(OhbScene *s, const OhbShip *ship) {
    const int32_t ahead[3] = { ship->axis[0][2], ship->axis[1][2], ship->axis[2][2] };
    OhbSight *of = s->battle.pilot ? &s->sights[s->battle.me] : &s->sight;
    if (s->battle.pilot) of->map = his(s) ? s->map : NULL;
    ohb_sight_ahead(of, &s->battle.ground, s->battle.eye, ahead), ohb_sight_about(of, &s->battle.ground, s->battle.eye, ship->at);
}
OhbSolids ohb_scene_solids(const OhbScene *s) { return (OhbSolids){ ohb_heights(&s->world->terrain), s->solid, s->solids }; }

/* It takes a five hundredth of the ship's energy in a second, and goes out with the last of it (0x499EC0). */
static void headlight(OhbScene *s, int key) {
    const int32_t takes = (int32_t)((int64_t)0x80 * s->battle.seconds >> 16);
    int32_t *on = s->battle.pilot ? &s->battle.pilot[s->battle.me].headlight : &s->headlight;
    if (key) *on = !*on;
    if (*on && takes * 4 >= s->battle.arms.energy) *on = 0;
    if (*on) ohb_ship_energy(&s->battle, -takes);
}

/* ---- its steps --------------------------------------------------------- */
static void take(OhbScene *s, OhbShip *ship, int32_t seconds) {
    OhbBattle *b = &s->battle;
    memcpy(b->ship.at, ship->at, sizeof ship->at), memcpy(b->ship.angle, ship->angle, sizeof ship->angle), memcpy(b->ship.axis, ship->axis, sizeof ship->axis);
    memcpy(b->velocity, ship->velocity, sizeof b->velocity);
    b->ahead = ship->speed[2], b->player.rate = ship->rate, b->seconds = seconds, b->eye_heading = ship->angle[2];
}
int ohb_scene_begin(OhbScene *s, OhbWorld *w, OhbShip *ship, int32_t difficulty, const OhbArms *arms) {
    const OhbArms has = arms ? *arms : (OhbArms){ 0 };   /* it may be this scene's own */
    memset(s, 0, sizeof *s);
    const size_t types = (size_t)w->things.types + 1, all = (size_t)w->things.things + 1;
    OhbBattle *b = &s->battle;
    s->world = w, s->difficulty = difficulty, s->chance = 1;
    b->actors = (OhbActors){ (OhbActor *)calloc(all, sizeof(OhbActor)), (const OhbActorType *)calloc(types, sizeof(OhbActorType)), w->things.things, w->things.types,
                             NULL, 0, 0, 1 };
    s->near = (uint32_t *)calloc(all, sizeof *s->near), s->was = (OhbStand *)calloc(all, sizeof *s->was), s->solid = (OhbObstacle *)calloc(all, sizeof *s->solid);
    for (int i = 0; i < 2; i++) s->shape[i] = (int *)calloc(types, sizeof(int));
    b->actors.near = s->near;
    if (!b->actors.actor || !b->actors.type || !s->near || !s->was || !s->solid || !s->shape[0] || !s->shape[1]) return 0;
    b->shots = OHB_SHOTS, b->ours = OHB_SHOTS / 2, b->missiles = OHB_MISSILES, b->by = -1;
    b->shot = s->shot, b->missile = s->missile, b->blast = s->blast, b->piece = s->piece, b->puff = s->puff, b->mine = s->mine, b->laid = s->laid, b->flash = s->flash, b->burst = s->burst, b->gift = s->gift, b->goal = s->goal;
    b->quarry = &s->quarry, b->eye = b->ship.at, b->ground = ohb_heights(&w->terrain), b->path = w->path;
    ohb_caves(s->cells, &b->ground);
    b->cells = (const uint8_t *)s->cells, b->route = s->route, s->sight.map = s->map;
    b->pieces = 2, b->alone = 1, b->clouds = w->file.clouds * 0x8000, b->player.easy = !difficulty;
    b->host = (OhbBattleHost){ s, chance, sound, NULL, light, shaken, trace, struck, moving, lamp, corner, has_parts, parts_hit, say_of, gift_size, begins, music, say, show,
                               nothing, turbo, nothing, in_sight, NULL, lost };
    for (int i = 0; i < w->things.types; i++) type(s, i);
    for (int i = 0; i < w->things.things; i++) actor(s, i);
    gifts(s), ohb_goals_begin(b, &w->objectives);
    take(s, ship, 0);
    b->arms.hull = OHB_FULL, b->arms.target = -1;
    ohb_player_begin(b);
    if (arms) ohb_player_goes_on(b, &has);
    s->quarry = b->ship;
    looks(s, ship), things(s, 1);
    return 1;
}
void ohb_scene_end(OhbScene *s) {
    free(s->battle.actors.actor), free((void *)s->battle.actors.type), free(s->near), free(s->was), free(s->solid), free(s->shape[0]), free(s->shape[1]);
    memset(s, 0, sizeof *s);
}
void ohb_scene_begins(OhbScene *s, int32_t seconds) {
    s->noises = s->says = s->world->hears = s->glows = s->losses = 0;
    if (s->shown_for) s->shown_for = s->shown_for < seconds ? 0 : s->shown_for - seconds;
    if (s->shaken) s->shaken = s->shaken < seconds ? 0 : s->shaken - seconds;
    if (s->shield) s->shield = s->shield < seconds ? 0 : s->shield - seconds;
}
void ohb_scene_moved(OhbScene *s, OhbShip *ship, int32_t seconds, int cloak) {
    OhbBattle *b = &s->battle;
    take(s, ship, seconds);
    if (b->player.struck) b->player.struck = b->player.struck < seconds ? 0 : b->player.struck - seconds;
    const int32_t outside = b->outside;
    b->outside = outside && (s->steps++ & 1);            /* our steps are shorter than its frames were: as many sparks behind the ship as there */
    ohb_player_step(b, cloak);
    b->outside = outside;
    memcpy(ship->at, b->ship.at, sizeof ship->at);
    ohb_quarry(b);
}
void ohb_scene_player(OhbScene *s, OhbShip *ship, int32_t seconds, int cloak) { ohb_scene_begins(s, seconds), ohb_scene_moved(s, ship, seconds, cloak); }
void ohb_scene_lost(OhbScene *s, OhbShip *ship, int32_t seconds) {
    OhbBattle *b = &s->battle;
    if (!b->pilot) ohb_scene_begins(s, seconds);
    take(s, ship, seconds);
    if (!b->player.falls) b->player.gone += seconds;
    else ohb_player_falls(b), ohb_ship_place(ship, b->ship.at, b->ship.angle);
    memset(ship->speed, 0, sizeof ship->speed), memset(ship->velocity, 0, sizeof ship->velocity), memset(ship->rate, 0, sizeof ship->rate);
}
void ohb_scene_asks(OhbScene *s, OhbShip *ship, const OhbTriggers *t, int32_t seconds) {
    OhbBattle *b = &s->battle;
    take(s, ship, seconds);
    headlight(s, t->headlight);
    if (t->to_weapons && b->arms.hull > 0) ohb_energy_moves(b, 0);
    if (t->to_shield && b->arms.hull > 0) ohb_energy_moves(b, 1);
    if (t->next_goal) ohb_goal_next(b);
    if (t->previous_goal) ohb_goal_previous(b);
    looks(s, ship);
    ohb_weapons_step(b, t);
}
void ohb_scene_all(OhbScene *s, int32_t seconds) {
    OhbBattle *b = &s->battle;
    b->seconds = seconds;
    ohb_shots_step(b), ohb_blasts_step(b), ohb_missiles_step(b), ohb_pieces_step(b), ohb_flashes_step(b);
    things(s, 0), ohb_gifts_step(b);
    ohb_bursts_step(b), ohb_puffs_step(b), ohb_mines_step(b), ohb_laid_step(b);
}
void ohb_scene_sees(OhbScene *s, const OhbTriggers *t) {
    OhbBattle *b = &s->battle;
    ohb_target_step(b, t->target);
    if (!his(s)) return;
    const int hunted = (b->pilot ? ohb_missile_after_pilot(b, b->me) : ohb_missile_after(b, 0)) != NULL;
    if (hunted && !s->hunted) show(s, "Enemy Missile Lock", 0x20000);
    s->hunted = hunted;
}
void ohb_scene_step(OhbScene *s, OhbShip *ship, const OhbTriggers *t, int32_t seconds) {
    ohb_scene_asks(s, ship, t, seconds), ohb_scene_all(s, seconds), ohb_scene_sees(s, t);
    if (t->beacon) ohb_goal_beacon(&s->battle, (int32_t)(s->world->seconds * 1000.0));
    ohb_goals_step(&s->battle);
}
void ohb_scene_several(OhbScene *s, OhbSides sides, uint32_t chance) {
    OhbBattle *b = &s->battle;
    s->chance = s->flicker = chance;
    memset(s->pilot, 0, sizeof s->pilot);
    for (int i = 0; i < OHB_PILOTS; i++) s->pilot[i].arms.target = -1;
    b->pilot = s->pilot, b->me = b->by = -1, b->sides = sides, b->alone = 0;
    b->shots = OHB_ALL_SHOTS, b->ours = OHB_ALL_SHOTS * 3 / 4, b->missiles = OHB_ALL_MISSILES;
    b->host.flicker = flicker;
}
