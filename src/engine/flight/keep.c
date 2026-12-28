/* keep.c - see keep.h */
#include "keep.h"
#include "match.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    uint8_t *out;                                        /* they are written, */
    const uint8_t *in;                                   /* or read, or, with neither, counted */
    size_t at, size;
    int bad;
    int several, shared;                                 /* it is a flight of several (match.h); and only what is the same for all of them */
} Keeper;

static void bytes(Keeper *k, void *data, size_t size) {
    if (k->in && !k->bad) {
        if (size > k->size - k->at) k->bad = 1; else memcpy(data, k->in + k->at, size);
    } else if (k->out && k->at <= k->size && size <= k->size - k->at) memcpy(k->out + k->at, data, size);
    k->at += size;
}
/* A part, with its name and size before it. */
static void part(Keeper *k, const char *name, void *data, size_t size) {
    char is[12] = { 0 }, want[12] = { 0 };
    uint32_t bytes_of_it = (uint32_t)size;
    for (size_t i = 0; i < sizeof is && name[i]; i++) is[i] = want[i] = name[i];
    bytes(k, is, sizeof is), bytes(k, &bytes_of_it, sizeof bytes_of_it);
    if (k->in && (memcmp(is, want, sizeof is) || bytes_of_it != size)) k->bad = 1;
    if (k->in && k->bad) return;
    bytes(k, data, size);
}
#define PART(name, what) part(k, name, &(what), sizeof(what))
#define ALL(name, list, count) part(k, name, list, (size_t)(count) * sizeof *(list))

/* ---- the world */
/* Heights and lights may be any; a texture is the one that was there, or another one of the level's. */
static int known(const OhbTerrain *t, uint16_t is, uint16_t was) { return is == was || OHB_TEXTURE(is) < t->textures; }
static void patch(Keeper *k, const OhbTerrain *t, OhbPatch *p, const OhbPatch *first) {
    for (int z = 0; z < OHB_PATCH; z++) for (int x = 0; x < OHB_PATCH; x++) {
        const OhbGround *ground = &p->ground[z][x];
        const OhbCave *cave = &p->cave[z][x];
        bytes(k, &p->ground[z][x], sizeof *ground), bytes(k, &p->cave[z][x], sizeof *cave), bytes(k, &p->box[z][x], sizeof p->box[z][x]), bytes(k, &p->cave_box[z][x], sizeof p->cave_box[z][x]);
        if (!k->in || k->bad) continue;
        int ok = known(t, ground->texture, first->ground[z][x].texture) && known(t, cave->floor_texture, first->cave[z][x].floor_texture) && known(t, cave->ceiling_texture, first->cave[z][x].ceiling_texture);
        for (int i = 0; i < 6; i++) ok &= known(t, p->box[z][x].texture[i], first->box[z][x].texture[i]) && known(t, p->cave_box[z][x].texture[i], first->cave_box[z][x].texture[i]);
        if (!ok) k->bad = 1;
    }
}
/* Those that are not as they were when the level began. */
static void patches(Keeper *k, OhbWorld *w) {
    uint8_t moved[OHB_PATCHES][OHB_PATCHES] = { { 0 } };
    uint32_t cell[4] = { sizeof(OhbGround), sizeof(OhbCave), sizeof(OhbBlock), sizeof(OhbBlock) };
    OhbPatch is;
    int marked = 0;
    for (int i = 0; i < w->firsts; i++) ohb_world_patch(w, w->first[i].x, w->first[i].z, &is), moved[is.z][is.x] = memcmp(&is, &w->first[i], sizeof is) != 0;
    PART("patches", moved), PART("a cell's", cell);
    for (int i = 0; i < OHB_PATCHES * OHB_PATCHES; i++) marked += moved[i / OHB_PATCHES][i % OHB_PATCHES] != 0;
    for (int i = 0; i < w->firsts && !k->bad; i++) {
        const OhbPatch *first = &w->first[i];
        is = *first;
        if (moved[first->z][first->x]) {
            if (!k->in) ohb_world_patch(w, first->x, first->z, &is);
            patch(k, &w->terrain, &is, first), marked--;
        }
        if (k->in && !k->bad) ohb_world_patch_back(w, &is);
    }
    if (marked) k->bad = 1;                              /* one where nothing moves */
}
typedef struct { int32_t on, state, since, bottom, top, lit; uint32_t ways; } Quake;
static void quake(Keeper *k, OhbQuake *q, int boxes) {
    /* A fired switch remembers which door to watch (step_box in quakes.c).
     * Keep the record size and the low byte of ways. The upper bytes were
     * zero in old saves, so use box index + 1 there (0 means unknown).
     * Multiplayer snapshots and their checksums retain their wire format. */
    const uint32_t link = !k->several && q->is_switch ? (uint32_t)q->watches + 1 : 0;
    Quake is = { q->on, q->state, q->since, q->bottom_now, q->top_now, q->lit, q->ways | (link << 8) };
    PART("quake", is);
    if (k->in && !k->bad && !k->several) {
        const int watched = (int)(is.ways >> 8) - 1;
        if (watched >= boxes || (watched >= 0 && !q->is_switch)) { k->bad = 1; return; }
        q->watches = watched;
    }
    q->on = is.on, q->state = (OhbQuakeState)is.state, q->since = is.since, q->bottom_now = is.bottom, q->top_now = is.top, q->lit = is.lit, q->ways = (uint8_t)is.ways;
}
typedef struct { int32_t blinks, since, left, state; } Lamp;
static void world(Keeper *k, OhbWorld *w) {
    PART("seconds", w->seconds), PART("drift", w->drift);
    if (!k->several) PART("weather", w->weather);
    for (int i = 0; i < w->quakes.grounds; i++) quake(k, &w->quakes.ground[i], 0);
    for (int i = 0; i < w->quakes.boxes; i++) quake(k, &w->quakes.box[i], w->quakes.boxes);
    for (int i = 0; i < w->lamps.lamps; i++) {
        OhbLamp *l = &w->lamps.lamp[i];
        Lamp is = { l->blinks, l->since, l->left, l->state };
        PART("lamp", is);
        l->blinks = is.blinks, l->since = is.since, l->left = is.left, l->state = (OhbLampState)is.state;
    }
    patches(k, w);
}

/* ---- the battle */
static void bursts(Keeper *k, OhbBurst *all) {           /* they are large, and few of them live */
    int32_t sparks[OHB_BURSTS];
    for (int i = 0; i < OHB_BURSTS; i++) sparks[i] = all[i].life > 0 ? all[i].sparks : -1;
    PART("bursts", sparks);
    for (int i = 0; i < OHB_BURSTS && !k->bad; i++) {
        if (sparks[i] > OHB_SPARKS) k->bad = 1;
        else if (sparks[i] >= 0) part(k, "burst", &all[i], offsetof(OhbBurst, spark)), ALL("sparks", all[i].spark, sparks[i]);
    }
}
static void player(Keeper *k, OhbPlayer *p) { part(k, "player", p, offsetof(OhbPlayer, rate)); }   /* not whose rate it is: the ship's, wherever that is */
/* The one who flies alone, and his cockpit. */
static void alone(Keeper *k, OhbScene *s) {
    OhbBattle *b = &s->battle;
    PART("arms", b->arms), player(k, &b->player);
    PART("ship's place", b->ship), PART("quarry", s->quarry), PART("ahead", b->ahead), PART("velocity", b->velocity), PART("outside", b->outside), PART("hidden", b->hidden);
    PART("heading", b->eye_heading), PART("steps", s->steps), PART("headlight", s->headlight), PART("turbo", s->turbo);
    PART("there", b->there), PART("distance", b->distance), PART("bearing", b->bearing), PART("close", b->close);
}
/* What is only seen, heard and read. */
static void shows(Keeper *k, OhbScene *s) {
    OhbBattle *b = &s->battle;
    PART("blasts", s->blast), PART("pieces", s->piece), PART("puffs", s->puff), PART("flashes", s->flash), bursts(k, s->burst);
    PART("next piece", b->next_piece), PART("next puff", b->next_puff), PART("next burst", b->next_burst), PART("lit", b->lit), PART("flicker", s->flicker);
    PART("shown", s->shown), PART("shown for", s->shown_for), PART("hunted", s->hunted), PART("shaken", s->shaken), PART("shield", s->shield), PART("map", s->map);
}
static void battle(Keeper *k, OhbScene *s) {
    OhbBattle *b = &s->battle;
    int32_t hit = b->hit && !k->several ? (int32_t)(b->hit - b->actors.actor) : -1, now = k->several ? 0 : b->now;   /* each of several has his own */
    ALL("things", b->actors.actor, b->actors.actors);
    ALL("shots", s->shot, b->shots), ALL("missiles", s->missile, b->missiles), PART("mines", s->mine), PART("laid", s->laid);
    PART("gifts", s->gift), PART("gifts of it", b->gifts), PART("goals", s->goal), PART("goals of it", b->goals), PART("goal now", now);
    PART("aside", b->aside), PART("swarm", b->swarm), PART("hit", hit);
    PART("destroyed", b->destroyed), PART("wards lost", b->wards_lost), PART("failed", b->failed), PART("won", b->won), PART("all done", b->all_done);
    PART("difficulty", s->difficulty), PART("chance", s->chance), PART("music", s->music), PART("route", s->route);
    if (!k->several) alone(k, s);
    for (int i = 0; i < OHB_PILOTS && k->several; i++) part(k, "pilot", &s->pilot[i], offsetof(OhbPilot, player)), player(k, &s->pilot[i].player);
    if (!k->shared) shows(k, s);
    if (k->in && !k->bad) b->hit = hit >= 0 && hit < b->actors.actors ? &b->actors.actor[hit] : NULL, b->now = now;
}
static void ship(Keeper *k, OhbShip *s) { part(k, "ship", s, offsetof(OhbShip, throttle) + sizeof s->throttle), PART("attitude", s->attitude); }

/* ---- both ways */
static void all(Keeper *k, OhbFlight *f) {
    OhbSeveral *m = &f->several;
    if (!k->several) ship(k, &f->ship), ship(k, &f->last), PART("crushed", f->crushed), PART("failed for", f->failed_for);
    else PART("steps", m->steps), PART("round", m->round), PART("time", m->time), PART("over", m->over), PART("brings", m->brings), PART("bring", m->bring);
    for (int i = 0; i < OHB_PILOTS && k->several; i++) {
        ship(k, &m->ship[i]);
        if (!k->shared) ship(k, &m->last[i]); else if (k->in) m->last[i] = m->ship[i];
    }
    world(k, f->world), battle(k, f->scene);
}
size_t ohb_keep(const OhbFlight *f, uint8_t *out, size_t room) {
    OhbFlight same = *f;                                 /* nothing is written into it */
    Keeper k = { out, NULL, 0, out ? room : 0, 0, 0, 0 };
    all(&k, &same);
    return k.at;
}

static int in(int32_t n, int32_t low, int32_t high) { return n >= low && n < high; }
#define ENDS(text) (memchr(text, 0, sizeof(text)) != NULL)
static int armed(const OhbArms *a, int32_t things, int several) {
    return in(a->weapon, 0, OHB_WEAPONS) && in(a->weapon_before, 0, OHB_WEAPONS) && (in(a->target, -1, things) || (several && in(a->target, OHB_RIVAL, OHB_RIVAL + OHB_PILOTS))) &&
           in(a->spread, 0, 5) && in(a->pick, 0, things + 1);
}
/* Every number that something is looked up by. */
static int sound(const OhbFlight *f) {
    const OhbScene *s = f->scene;
    const OhbBattle *b = &s->battle;
    const OhbWorld *w = f->world;
    const int32_t things = b->actors.actors;
    int ok = in(b->gifts, 0, OHB_GIFTS + 1) && in(b->goals, 0, OHB_GOALS + 1) && in(b->now, 0, OHB_GOALS) && (b->pilot || armed(&b->arms, things, 0)) && in(b->next_piece, 0, OHB_PIECES) && in(b->next_puff, 0, OHB_PUFFS) && in(b->next_burst, 0, OHB_BURSTS) && ENDS(s->shown) && ENDS(s->music) &&
             in(s->difficulty, 0, 4);
    for (int i = 0; i < things && ok; i++) {
        const OhbActor *a = &b->actors.actor[i];
        ok &= in(a->type, 0, b->actors.types) && in(a->volley, 0, 5);
        const int32_t path = ok ? ohb_actor_type(&b->actors, a)->path : -1;
        if (in(path, 0, OHB_PATHS) && b->path[path].points) ok &= in(a->point, 0, b->path[path].points);
    }
    const int32_t first = b->pilot ? 1 - OHB_PILOTS : 0;
    for (int i = 0; i < b->shots; i++) ok &= !s->shot[i].speed || (in(s->shot[i].weapon, 0, OHB_WEAPONS) && in(s->shot[i].owner, first, things + 1));
    for (int i = 0; i < b->missiles; i++) {
        const OhbMissile *m = &s->missile[i];
        const int32_t end = b->pilot && m->owner > 0 ? OHB_PILOTS : things;
        ok &= !m->speed || (in(m->weapon, 0, OHB_WEAPONS) && in(m->owner, first, things + 1) && (in(m->target, -1, end) || (b->pilot && m->owner <= 0 && in(m->target, OHB_RIVAL, OHB_RIVAL + OHB_PILOTS))));
    }
    for (int i = 0; i < OHB_MINES; i++) ok &= !s->mine[i].on || in(s->mine[i].owner, first, 1);
    for (int i = 0; i < OHB_PILOTS && b->pilot; i++) ok &= armed(&s->pilot[i].arms, things, 1) && in(s->pilot[i].here, 0, OHB_LOOKS + 1) && in(s->pilot[i].now, 0, OHB_GOALS) &&
        in(s->pilot[i].hit, 0, things + 1) && armed(&f->several.brings[i], things, 1);
    for (int i = 0; i < OHB_PIECES; i++) ok &= !s->piece[i].life || in(s->piece[i].model, 0, 5);
    for (int i = 0; i < OHB_BURSTS; i++) ok &= in(s->burst[i].sparks, 0, OHB_SPARKS + 1);
    for (int i = 0; i < OHB_GIFTS; i++) ok &= s->gift[i].kind < OHB_GIFT_KINDS;
    for (int i = 0; i < OHB_GOALS; i++) {
        const OhbGoal *g = &s->goal[i];
        const int one = g->aim == OHB_GUARDIAN || g->aim == OHB_ESCORT || g->aim == OHB_DESTROY_ONE;
        ok &= in(g->aim, OHB_DESTROY, OHB_DESTROY_ONE + 1) && ENDS(g->text) && ENDS(g->done_sound) && ENDS(g->done_text) && ENDS(g->near_sound);
        if (one) ok &= in(g->number[0], 0, things);      /* those after the last are empty, which is the same as nothing to destroy */
        if (g->aim == OHB_GUARDIAN) ok &= memchr(&g->number[1], 0, 16) != NULL;
        if (g->aim == OHB_MESSAGE) ok &= in(g->number[0], 0, OHB_GIFTS);
        if (g->aim == OHB_DESTROY) for (int k = 1; k <= g->number[0]; k++) ok &= k < 17 && in(g->number[k], 0, things);
    }
    for (int i = 0; i < w->quakes.grounds; i++) ok &= in((int32_t)w->quakes.ground[i].state, OHB_QUAKE_STILL, OHB_QUAKE_WAITS + 1);
    for (int i = 0; i < w->quakes.boxes; i++) ok &= in((int32_t)w->quakes.box[i].state, OHB_QUAKE_STILL, OHB_QUAKE_WAITS + 1) && in(w->quakes.box[i].lit, -1, 2);
    for (int i = 0; i < w->lamps.lamps; i++) ok &= in((int32_t)w->lamps.lamp[i].state, OHB_LAMP_ON, OHB_LAMP_BROKEN + 1);
    return ok;
}
int ohb_keep_back(OhbFlight *f, const uint8_t *from, size_t size) {
    Keeper k = { NULL, from, 0, size, 0, 0, 0 };
    all(&k, f);
    return !k.bad && k.at == size && sound(f) && (ohb_scene_again(f->scene), 1);
}

/* ---- several who fly */
size_t ohb_match_keep(OhbFlight *f, OhbKept what, uint8_t *out, size_t room) {
    Keeper k = { out, NULL, 0, out ? room : 0, 0, 1, what == OHB_SAME_FLIGHT };
    ohb_as(&f->scene->battle, -1);                       /* all of them are in their places */
    all(&k, f);
    ohb_as(&f->scene->battle, f->scene->local);
    return k.at;
}
int ohb_match_keep_back(OhbFlight *f, OhbKept what, const uint8_t *from, size_t size) {
    OhbScene *s = f->scene;
    Keeper k = { NULL, from, 0, size, 0, 1, what == OHB_SAME_FLIGHT };
    ohb_as(&s->battle, -1);
    all(&k, f);
    const int ok = !k.bad && k.at == size && sound(f);
    for (int i = 0; i < OHB_PILOTS; i++) s->pilot[i].player.rate = f->several.ship[i].rate;
    if (ok) ohb_scene_again(s), ohb_match_look(f, s->local);
    return ok;
}
uint32_t ohb_match_sum(OhbFlight *f, uint8_t *room, size_t size) {
    const size_t n = ohb_match_keep(f, OHB_SAME_FLIGHT, room, size);
    uint64_t sum = 0xCBF29CE484222325u;
    for (size_t i = 0; i < n && i < size; i += 4) {
        uint32_t four = 0;
        memcpy(&four, room + i, n - i < 4 ? n - i : 4);
        sum = (sum ^ four) * 0x100000001B3u, sum ^= sum >> 29;
    }
    return (uint32_t)(sum ^ sum >> 32);
}
