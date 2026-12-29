/* original.c - see original.h */
#include "original.h"
#include "keep.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { LAMPS = 500, QUAKES = 250 };                      /* as many as its lists hold */

typedef struct {
    const uint8_t *in;
    uint8_t *out;                                        /* the same bytes when the flight is written into them, else NULL */
    int bad;
} Its;

/* ---- finding something of its memory */
static size_t found(Its *k, uint32_t at, size_t size) {
    const size_t from = ohb_hel_at(at, size);
    if (!from) k->bad = 1;                               /* it does not save that */
    return from;
}
static void same(Its *k, uint32_t at, void *ours, size_t size) {
    const size_t from = found(k, at, size);
    if (k->bad) return;
    if (k->out) memcpy(k->out + from, ours, size); else memcpy(ours, k->in + from, size);
}
static int32_t its(Its *k, uint32_t at) {
    int32_t is = 0;
    memcpy(&is, k->in + found(k, at, sizeof is), sizeof is);
    return is;
}
static void same_byte(Its *k, uint32_t at, int32_t *ours) {
    const size_t from = found(k, at, 1);
    if (k->out && !k->bad) k->out[from] = (uint8_t)*ours; else if (!k->bad) *ours = k->in[from];
}
/* A name of its, which ends before that many bytes; or "". */
static const char *its_name(Its *k, uint32_t at, size_t size) {
    const char *is = (const char *)k->in + found(k, at, size);
    return memchr(is, 0, size) ? is : "";
}
static int alike(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

/* ---- the world */
/* Its lists hold as many as the level's files have, in the same order; how many that is, it does not save. */
static void quake(Its *k, OhbQuake *q, uint32_t at, int box) {
    const uint32_t cell = at + 0xC, since = at + (box ? 0x3C : 0x44), ways = at + (box ? 0x40 : 0x48);
    int32_t state = q->state, went = q->ways;
    if (its(k, cell) != q->x || its(k, cell + 4) != q->z || (!box && (its(k, cell + 8) != q->x1 || its(k, cell + 12) != q->z1))) k->bad = 1;
    if (k->bad) return;
    same_byte(k, at, &q->on), same_byte(k, at + 6, &state), same(k, since, &q->since, 4), same_byte(k, ways, &went);
    q->state = (OhbQuakeState)state, q->ways = (uint8_t)went;
    if (box) same(k, at + 0x44, &q->top_now, 4), same(k, at + 0x48, &q->bottom_now, 4), same(k, at + 0xB0, &q->watches, 4);
}
static void quakes(Its *k, OhbWorld *w) {
    if (w->quakes.grounds > QUAKES || w->quakes.boxes > QUAKES) { k->bad = 1; return; }
    for (int i = 0; i < w->quakes.grounds; i++) quake(k, &w->quakes.ground[i], 0x75B0E0u + 144u * (uint32_t)i, 0);
    for (int i = 0; i < w->quakes.boxes && !k->bad; i++) {
        const uint32_t at = 0x763D90u + 184u * (uint32_t)i;
        OhbQuake *q = &w->quakes.box[i];
        int32_t lit = q->lit;                            /* 255 there while it is not known yet */
        quake(k, q, at, 1);
        if (q->is_switch) same_byte(k, at + 0x8E, &lit);
        if (q->watches < -1 || q->watches >= w->quakes.boxes) k->bad = 1;
        if (!k->bad && !k->out) ohb_world_box(w, q, q->is_switch ? (int8_t)lit : -1);
    }
}
/* Of a lamp it has an entry for each way that it shines, each with a state of its own. */
static void lamps(Its *k, OhbLamps *l) {
    static const int32_t layer[] = { OHB_HIT_GROUND, OHB_HIT_BOX, OHB_HIT_FLOOR, OHB_HIT_CEILING, OHB_HIT_CAVE_BOX };
    int entries = 0;
    for (int i = 0; i < l->lamps; i++) for (int way = OHB_SHINES_AROUND; way <= OHB_SHINES_NEAR; way *= 2) entries += (l->kind[l->lamp[i].kind].shines & way) != 0;
    if (entries > LAMPS) entries = LAMPS;
    for (int i = 0; i < l->lamps; i++) {
        OhbLamp *o = &l->lamp[i];
        int there = 0;
        for (int n = 0; n < entries && (k->out || !there); n++) {
            const uint32_t at = 0x5C13A0u + 80u * (uint32_t)n;
            const int32_t on = its(k, at + 0x44);
            if (its(k, at + 0x3C) != o->z || its(k, at + 0x40) != o->x || on < 0 || on > 4 || layer[on] != o->layer || its(k, at + 0x48) != o->side) continue;
            int32_t state = o->state == OHB_LAMP_BROKEN ? 3 : o->blinks ? 2 : o->state == OHB_LAMP_ON, shines = o->state == OHB_LAMP_ON;
            same(k, at + 0x2C, &state, 4), same(k, at + 0x34, &o->since, 4), same(k, at + 0x4C, &o->left, 4);
            if (state == 2) same(k, at + 0x30, &shines, 4);
            o->blinks = state == 2, o->state = state == 3 ? OHB_LAMP_BROKEN : (state == 2 ? shines : state) ? OHB_LAMP_ON : OHB_LAMP_OFF;
            there = 1;
        }
    }
}
/* The heights come last, by columns: the ground's, the floors' and the ceilings'. */
static void heights(Its *k, OhbWorld *w) {
    size_t at = OHB_HEL_HEIGHTS;
    uint8_t moved[OHB_PATCHES][OHB_PATCHES] = { { 0 } }, moves[OHB_PATCHES][OHB_PATCHES] = { { 0 } };
    for (int layer = 0; layer < 3; layer++) for (int x = 0; x < OHB_CELLS; x++) for (int z = 0; z < OHB_CELLS; z++, at += 2) {
        int16_t *ours = layer == 0 ? &w->terrain.ground[z][x].height : layer == 1 ? &w->terrain.cave[z][x].floor : &w->terrain.cave[z][x].ceiling;
        if (!memcmp(k->in + at, ours, 2)) continue;
        moved[z / OHB_PATCH][x / OHB_PATCH] = 1;
        if (k->out) memcpy(k->out + at, ours, 2); else memcpy(ours, k->in + at, 2);
    }
    for (int i = 0; i < w->firsts; i++) moves[w->first[i].z][w->first[i].x] = 1;
    for (int z = 0; z < OHB_PATCHES; z++) for (int x = 0; x < OHB_PATCHES; x++) {
        if (moved[z][x] && !moves[z][x]) k->bad = 1;     /* nothing moves there: it is another level */
        if (!k->out) w->changes[z][x] += moved[z][x];
    }
}

/* ---- the battle */
static void battle(Its *k, OhbFlight *f) {
    OhbScene *s = f->scene;
    OhbBattle *b = &s->battle;
    const struct { uint32_t at; int32_t *ours; } number[] = {
        { 0x612220, &b->arms.weapon }, { 0x5B39EC, &b->arms.hull }, { 0x62D63C, &b->arms.energy }, { 0x62D678, &b->arms.weapon_energy }, { 0x62D6E0, &b->arms.shield }, { 0x50E6FC, &b->arms.target },
        { 0x62D634, &b->arms.parts }, { 0x51261C, &b->hidden }, { 0x512620, &b->player.safe }, { 0x512618, &b->player.gone }, { 0x62D630, &b->player.falls },
        { 0x51255C, &b->player.look[0] }, { 0x512564, &b->player.look[1] }, { 0x5B3348, &b->destroyed[0] }, { 0x5B3A1C, &b->destroyed[1] }, { 0x5B3670, &b->destroyed[2] }, { 0x512724, &b->wards_lost },
        { 0x671980, &b->gifts }, { 0x6283AC, &b->goals }, { 0x6283BC, &b->now }, { 0x512588, &f->ship.throttle }, { 0x512628, &s->difficulty }
    };
    int32_t lit = s->headlight;
    if (its(k, 0x781848u) != b->actors.actors || b->actors.actors > 500) { k->bad = 1; return; }
    same(k, 0x782030u, b->actors.actor, (size_t)b->actors.actors * sizeof(OhbActor));
    same(k, 0x614570u, s->shot, OHB_SHOTS * sizeof(OhbShot)), same(k, 0x613700u, s->missile, OHB_MISSILES * sizeof(OhbMissile)), same(k, 0x61BDE0u, s->mine, sizeof s->mine);
    same(k, 0x612230u, s->blast, sizeof s->blast), same(k, 0x613CD0u, s->piece, sizeof s->piece), same(k, 0x612430u, s->puff, sizeof s->puff), same(k, 0x6144D0u, s->flash, sizeof s->flash);
    same(k, 0x7B3550u, s->burst, sizeof s->burst), same(k, 0x61D0C0u, s->map, sizeof s->map), same(k, 0x61BCE0u, b->arms.ammunition, sizeof b->arms.ammunition);
    for (size_t i = 0; i < sizeof number / sizeof *number; i++) same(k, number[i].at, number[i].ours, 4);
    if (b->goals < 0 || b->goals > OHB_GOALS || b->gifts < 0 || b->gifts > OHB_GIFTS) { k->bad = 1; return; }
    if (!k->out) memset(s->goal, 0, sizeof s->goal), memset(s->gift, 0, sizeof s->gift);   /* after the last ones it has those of an earlier mission */
    same(k, 0x625140u, s->goal, (size_t)b->goals * sizeof *s->goal), same(k, 0x66FD60u, s->gift, (size_t)b->gifts * sizeof *s->gift);
    same(k, 0x512624u, &lit, 4), s->headlight = lit != 0;
    if (b->arms.weapon == OHB_ARM_TURBO && b->arms.weapon_before == 0) b->arms.weapon_before = OHB_ARM_VALKYRIE;   /* which one it was, it does not say */
}
/* The track that is played, and the one before it: a guardian has his own (0x471A80, 0x4721B4). */
static void music(Its *k, OhbScene *s) {
    const char *level = s->world->file.music;
    if (k->out) {
        char now[40], before[20];
        snprintf(now, sizeof now, "%s", s->music[0] ? s->music : level), snprintf(before, sizeof before, "%.19s", s->music[0] ? level : "");
        same(k, 0x666E1Cu, now, strlen(now) + 1), same(k, 0x628390u, before, strlen(before) + 1);
        return;
    }
    const char *is = its_name(k, 0x666E1Cu, 40);
    memset(s->music, 0, sizeof s->music);
    if (alike(is, level)) return;
    if (strlen(is) < sizeof s->music) strcpy(s->music, is); else k->bad = 1;
}
static void ship(Its *k, OhbFlight *f) {
    OhbBattle *b = &f->scene->battle;
    OhbBody is = b->ship;
    if (k->out) memcpy(is.at, f->ship.at, sizeof is.at), memcpy(is.angle, f->ship.angle, sizeof is.angle), memcpy(is.axis, f->ship.axis, sizeof is.axis);
    same(k, 0x5B3830u, &is, sizeof is);
    if (k->out || k->bad) return;
    ohb_ship_place(&f->ship, is.at, is.angle);           /* at rest: how fast it was is not in it */
    b->ship = f->scene->quarry = is, b->eye_heading = is.angle[2];
    memcpy(b->ship.axis, f->ship.axis, sizeof b->ship.axis);
}

static int all(Its *k, OhbFlight *f, size_t size) {
    OhbWorld *w = f->world;
    if (size != OHB_HEL_SIZE || !alike(its_name(k, 0x666CDCu, sizeof(OhbName)), w->file.heights)) return 0;
    ship(k, f), battle(k, f), music(k, f->scene);
    if (!k->bad) heights(k, w), quakes(k, w), lamps(k, &w->lamps);
    return !k->bad;
}
int ohb_original_back(OhbFlight *f, const uint8_t *from, size_t size) {
    Its k = { from, NULL, 0 };
    if (!all(&k, f, size) || !ohb_flight_sound(f)) return 0;
    f->last = f->ship;
    ohb_scene_again(f->scene);
    return 1;
}
int ohb_original_put(const OhbFlight *f, uint8_t *in, size_t size) {
    OhbFlight same = *f;                                 /* nothing is written into it */
    Its k = { in, in, 0 };
    return all(&k, &same, size);
}

int ohb_original_read(OhbOriginal *out, const uint8_t *from, size_t size) {
    Its k = { from, NULL, 0 };
    OhbArms *a = &out->arms;
    memset(out, 0, sizeof *out);
    if (size != OHB_HEL_SIZE || !ohb_hel_read(&out->head, from)) return 0;
    same(&k, 0x61BCE0u, a->ammunition, sizeof a->ammunition);
    a->hull = its(&k, 0x5B39ECu), a->energy = its(&k, 0x62D63Cu), a->weapon_energy = its(&k, 0x62D678u), a->shield = its(&k, 0x62D6E0u), a->parts = its(&k, 0x62D634u);
    a->weapon = its(&k, 0x612220u), a->weapon_before = OHB_ARM_VALKYRIE, a->target = -1;
    out->difficulty = its(&k, 0x512628u);
    return out->head.mission == its(&k, 0x611C18u) && out->difficulty >= 0 && out->difficulty <= 3 && a->weapon >= 0 && a->weapon < OHB_WEAPONS;
}
