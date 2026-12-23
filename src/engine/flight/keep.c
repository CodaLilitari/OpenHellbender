/* keep.c - see keep.h */
#include "keep.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    uint8_t *out;                                        /* they are written, */
    const uint8_t *in;                                   /* or read, or, with neither, counted */
    size_t at, size;
    int bad;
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
static void patch(Keeper *k, OhbTerrain *t, int pz, int px) {
    for (int z = pz * OHB_PATCH; z < (pz + 1) * OHB_PATCH; z++) for (int x = px * OHB_PATCH; x < (px + 1) * OHB_PATCH; x++) {
        const OhbGround ground = t->ground[z][x];
        const OhbCave cave = t->cave[z][x];
        const OhbBlock box = t->box[z][x], cave_box = t->cave_box[z][x];
        bytes(k, &t->ground[z][x], sizeof ground), bytes(k, &t->cave[z][x], sizeof cave), bytes(k, &t->box[z][x], sizeof box), bytes(k, &t->cave_box[z][x], sizeof cave_box);
        if (!k->in || k->bad) continue;
        int ok = known(t, t->ground[z][x].texture, ground.texture) && known(t, t->cave[z][x].floor_texture, cave.floor_texture) && known(t, t->cave[z][x].ceiling_texture, cave.ceiling_texture);
        for (int i = 0; i < 6; i++) ok &= known(t, t->box[z][x].texture[i], box.texture[i]) && known(t, t->cave_box[z][x].texture[i], cave_box.texture[i]);
        if (!ok) k->bad = 1;
    }
}
typedef struct { int32_t on, state, since, bottom, top, lit, ways; } Quake;
static void quake(Keeper *k, OhbQuake *q) {
    Quake is = { q->on, q->state, q->since, q->bottom_now, q->top_now, q->lit, q->ways };
    PART("quake", is);
    q->on = is.on, q->state = (OhbQuakeState)is.state, q->since = is.since, q->bottom_now = is.bottom, q->top_now = is.top, q->lit = is.lit, q->ways = (uint8_t)is.ways;
}
typedef struct { int32_t blinks, since, left, state; } Lamp;
static void world(Keeper *k, OhbWorld *w) {
    uint8_t moved[OHB_PATCHES][OHB_PATCHES];
    PART("seconds", w->seconds), PART("drift", w->drift), PART("weather", w->weather);
    for (int i = 0; i < w->quakes.grounds; i++) quake(k, &w->quakes.ground[i]);
    for (int i = 0; i < w->quakes.boxes; i++) quake(k, &w->quakes.box[i]);
    for (int i = 0; i < w->lamps.lamps; i++) {
        OhbLamp *l = &w->lamps.lamp[i];
        Lamp is = { l->blinks, l->since, l->left, l->state };
        PART("lamp", is);
        l->blinks = is.blinks, l->since = is.since, l->left = is.left, l->state = (OhbLampState)is.state;
    }
    for (int z = 0; z < OHB_PATCHES; z++) for (int x = 0; x < OHB_PATCHES; x++) moved[z][x] = w->changes[z][x] != 0;
    PART("patches", moved);
    uint32_t cell[4] = { sizeof(OhbGround), sizeof(OhbCave), sizeof(OhbBlock), sizeof(OhbBlock) };
    PART("a cell's", cell);
    for (int z = 0; z < OHB_PATCHES; z++) for (int x = 0; x < OHB_PATCHES; x++) if (moved[z][x]) {
        patch(k, &w->terrain, z, x);
        if (k->in) w->changes[z][x]++;
    }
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
static void battle(Keeper *k, OhbScene *s) {
    OhbBattle *b = &s->battle;
    int32_t hit = b->hit ? (int32_t)(b->hit - b->actors.actor) : -1;
    OhbPlayer player = b->player;
    player.rate = NULL;                                  /* the ship's, wherever that is */
    ALL("things", b->actors.actor, b->actors.actors);
    PART("shots", s->shot), PART("missiles", s->missile), PART("blasts", s->blast), PART("pieces", s->piece), PART("puffs", s->puff);
    PART("mines", s->mine), PART("laid", s->laid), PART("flashes", s->flash), bursts(k, s->burst);
    PART("gifts", s->gift), PART("gifts of it", b->gifts), PART("goals", s->goal), PART("goals of it", b->goals), PART("goal now", b->now);
    PART("arms", b->arms);
    PART("player", player);
    PART("next piece", b->next_piece), PART("next puff", b->next_puff), PART("next burst", b->next_burst);
    PART("ship's place", b->ship), PART("quarry", s->quarry), PART("ahead", b->ahead), PART("velocity", b->velocity), PART("outside", b->outside), PART("hidden", b->hidden);
    PART("lit", b->lit), PART("aside", b->aside), PART("swarm", b->swarm), PART("heading", b->eye_heading), PART("hit", hit);
    PART("destroyed", b->destroyed), PART("wards lost", b->wards_lost), PART("failed", b->failed), PART("won", b->won), PART("all done", b->all_done);
    PART("there", b->there), PART("distance", b->distance), PART("bearing", b->bearing), PART("close", b->close);
    PART("steps", s->steps), PART("difficulty", s->difficulty), PART("chance", s->chance), PART("shown", s->shown), PART("shown for", s->shown_for);
    PART("headlight", s->headlight), PART("turbo", s->turbo), PART("hunted", s->hunted), PART("shaken", s->shaken), PART("shield", s->shield), PART("music", s->music);
    PART("map", s->map), PART("route", s->route);
    if (!k->in || k->bad) return;
    player.rate = b->player.rate, b->player = player;
    b->hit = hit >= 0 && hit < b->actors.actors ? &b->actors.actor[hit] : NULL;
}

/* ---- both ways */
static void all(Keeper *k, OhbFlight *f) {
    PART("ship", f->ship), PART("ship before", f->last), PART("crushed", f->crushed), PART("failed for", f->failed_for);
    world(k, f->world), battle(k, f->scene);
}
size_t ohb_keep(const OhbFlight *f, uint8_t *out, size_t room) {
    OhbFlight same = *f;                                 /* nothing is written into it */
    Keeper k = { out, NULL, 0, out ? room : 0, 0 };
    all(&k, &same);
    return k.at;
}

static int in(int32_t n, int32_t low, int32_t high) { return n >= low && n < high; }
#define ENDS(text) (memchr(text, 0, sizeof(text)) != NULL)
/* Every number that something is looked up by. */
static int sound(const OhbFlight *f) {
    const OhbScene *s = f->scene;
    const OhbBattle *b = &s->battle;
    const OhbWorld *w = f->world;
    const int32_t things = b->actors.actors;
    int ok = in(b->gifts, 0, OHB_GIFTS + 1) && in(b->goals, 0, OHB_GOALS + 1) && in(b->now, 0, OHB_GOALS) && in(b->arms.weapon, 0, OHB_WEAPONS) && in(b->arms.weapon_before, 0, OHB_WEAPONS) &&
             in(b->arms.target, -1, things) && in(b->next_piece, 0, OHB_PIECES) && in(b->next_puff, 0, OHB_PUFFS) && in(b->next_burst, 0, OHB_BURSTS) && ENDS(s->shown) && ENDS(s->music) &&
             in(s->difficulty, 0, 4);
    for (int i = 0; i < things && ok; i++) {
        const OhbActor *a = &b->actors.actor[i];
        ok &= in(a->type, 0, b->actors.types) && in(a->volley, 0, 5);
        const int32_t path = ok ? ohb_actor_type(&b->actors, a)->path : -1;
        if (in(path, 0, OHB_PATHS) && b->path[path].points) ok &= in(a->point, 0, b->path[path].points);
    }
    for (int i = 0; i < OHB_SHOTS; i++) ok &= !s->shot[i].speed || (in(s->shot[i].weapon, 0, OHB_WEAPONS) && in(s->shot[i].owner, 0, things + 1));
    for (int i = 0; i < OHB_MISSILES; i++) ok &= !s->missile[i].speed || (in(s->missile[i].weapon, 0, OHB_WEAPONS) && in(s->missile[i].owner, 0, things + 1) && in(s->missile[i].target, -1, things));
    for (int i = 0; i < OHB_PIECES; i++) ok &= !s->piece[i].life || in(s->piece[i].model, 0, 5);
    for (int i = 0; i < OHB_BURSTS; i++) ok &= in(s->burst[i].sparks, 0, OHB_SPARKS + 1);
    for (int i = 0; i < OHB_GIFTS; i++) ok &= s->gift[i].kind < OHB_GIFT_KINDS;
    for (int i = 0; i < OHB_GOALS; i++) {
        const OhbGoal *g = &s->goal[i];
        const int one = g->aim == OHB_GUARDIAN || g->aim == OHB_ESCORT || g->aim == OHB_DESTROY_ONE;
        ok &= in(g->aim, OHB_DESTROY, OHB_DESTROY_ONE + 1) && ENDS(g->text) && ENDS(g->done_sound) && ENDS(g->done_text) && ENDS(g->near_sound);
        if (i < b->goals && one) ok &= in(g->number[0], 0, things);
        if (i < b->goals && g->aim == OHB_GUARDIAN) ok &= memchr(&g->number[1], 0, 16) != NULL;
        if (i < b->goals && g->aim == OHB_MESSAGE) ok &= in(g->number[0], 0, OHB_GIFTS);
        if (i < b->goals && g->aim == OHB_DESTROY) for (int k = 1; k <= g->number[0]; k++) ok &= k < 17 && in(g->number[k], 0, things);
    }
    for (int i = 0; i < w->quakes.grounds; i++) ok &= in((int32_t)w->quakes.ground[i].state, OHB_QUAKE_STILL, OHB_QUAKE_WAITS + 1);
    for (int i = 0; i < w->quakes.boxes; i++) ok &= in((int32_t)w->quakes.box[i].state, OHB_QUAKE_STILL, OHB_QUAKE_WAITS + 1) && in(w->quakes.box[i].lit, -1, 2);
    for (int i = 0; i < w->lamps.lamps; i++) ok &= in((int32_t)w->lamps.lamp[i].state, OHB_LAMP_ON, OHB_LAMP_BROKEN + 1);
    return ok;
}
int ohb_keep_back(OhbFlight *f, const uint8_t *from, size_t size) {
    Keeper k = { NULL, from, 0, size, 0 };
    all(&k, f);
    return !k.bad && k.at == size && sound(f) && (ohb_scene_again(f->scene), 1);
}
