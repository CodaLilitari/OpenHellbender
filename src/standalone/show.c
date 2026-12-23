/* show.c - see show.h */
#include "show.h"

#include <math.h>
#include <string.h>

void ohb_shown_begin(OhbShown *s, OhbWorld *w, int several) {
    /* The original's table (0x50E784). */
    static const char *const bolt[OHB_WEAPONS] = { "laser.bin", "laser3.bin", "laser4.bin", "laser5.bin", "laser6.bin", "laser7.bin", "laser8.bin", "laser9.bin", "bullet.bin",
        "wboss1.bin", "wboss2.bin", "wboss3.bin", "wboss4.bin", "wboss5.bin", "wboss6.bin", "wboss7.bin", "wboss8.bin", "missile.bin", "rocket4.bin", "viper6.bin",
        [OHB_ARM_CRUISE] = "cruise5.bin", [OHB_ARM_CLUSTER] = "cluster7.bin", [OHB_ARM_MIRV] = "mirv8.bin", [OHB_ARM_GUIDED_MIRV] = "gmirv9.bin", [OHB_ARM_MINE] = "mine.bin", [OHB_ARM_SUPER] = "mine.bin" };
    static const char *const muzzle[3] = { "muzzle.bin", "muzzle2.bin", "muzzle3.bin" };
    static const char *const piece[5] = { "frag1.bin", "frag2.bin", "frag3.bin", "pipe.bin", "chunk.bin" };
    s->pictures = 0;
    s->ship = s->theirs[1] = ohb_world_shape(w, "SHIP.BIN"), s->gate = ohb_world_shape(w, "JUMP-PNT.BIN");
    for (int i = 2; i <= OHB_LOOKS && several; i++) {
        char name[16];
        SDL_snprintf(name, sizeof name, "netship%d.bin", i), s->theirs[i] = ohb_world_shape(w, name);
    }
    for (int i = 0; i < OHB_WEAPONS; i++) s->bolt[i] = bolt[i] ? ohb_world_shape(w, bolt[i]) : -1;
    for (int i = 0; i < 3; i++) s->muzzle[i] = ohb_world_shape(w, muzzle[i]);
    for (int i = 0; i < 5; i++) s->piece[i] = ohb_world_shape(w, piece[i]);
}

static void guest(OhbShown *s, int shape, OhbFrame where, float radius) {
    if (shape >= 0 && s->show.guests < OHB_MOST_GUESTS) s->guest[s->show.guests++] = (OhbGuest){ shape, where, radius };
}
static void sprite(OhbShown *s, const int32_t at[3], float half, float low, float high, float alpha, int picture) {
    if (s->show.sprites < OHB_MOST_SPRITES) s->sprite[s->show.sprites++] = (OhbSprite){ { at[0], at[1], at[2] }, half, low, high, alpha, picture, { 0 } };
}
static OhbFrame frame(const int32_t at[3], const int32_t angle[3]) { return ohb_frame(at, (uint32_t)angle[0], (uint32_t)angle[1], (uint32_t)angle[2]); }
static float units(int32_t v) { return (float)v / 65536.0f; }
static int32_t round_map(int32_t v) { return (int32_t)((uint32_t)v << 6) >> 6; }

/* Things fly, and stand still, where the original did not show them any more, 80 units away. What flies comes out of the distance there: it
 * grows to its size within eight units. */
static float grown(const OhbActor *a, const OhbActorType *t, const OhbCamera *c) {
    static const uint64_t stay = 1 << 0 | 1 << 1 | 1 << 3 | 1 << 9 | 1 << 10 | 1 << 11 | 1 << 14 | 1 << 15 | 1 << 26 | (uint64_t)1 << 35;
    if ((uint32_t)t->kind < 64 && stay >> t->kind & 1) return 1.0f;
    if (!a->near) return 0.0f;
    const float x = fabsf(units(round_map(a->at[0] - c->from.at[0]))), z = fabsf(units(round_map(a->at[2] - c->from.at[2]))), k = SDL_clamp((80.0f - SDL_max(x, z)) / 8.0f, 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}
/* Where it is between the last step and this one. */
static OhbFrame thing(const OhbScene *s, int i, float part) {
    const OhbActor *a = &s->battle.actors.actor[i];
    int32_t at[3], angle[3];
    for (int k = 0; k < 3; k++) {
        const int32_t by = round_map(a->at[k] - s->was[i].at[k]), turn = (int16_t)(a->angle[k] - s->was[i].angle[k]);
        const int jumps = by > 0x80000 || by < -0x80000;
        at[k] = jumps ? a->at[k] : a->at[k] - (int32_t)((float)by * (1.0f - part)), angle[k] = a->angle[k] - (int32_t)((float)turn * (1.0f - part)) + a->lean[k];
    }
    return frame(at, angle);
}

/* The ships of all who fly, but for the one that he sits in; the first of them is as large as in the original's (0x431158). His own he sees
 * from two units behind it, as when he flies alone, and as small as it is then. */
static void ships(OhbShown *s, const OhbFlight *f, const OhbFrame *ship) {
    const OhbBattle *b = &f->scene->battle;
    for (int i = 0; i < OHB_PILOTS && b->pilot; i++) {
        const OhbPilot *p = &b->pilot[i];
        const int him = i == b->me, looks = SDL_clamp(p->here, 1, OHB_LOOKS);
        if (!ohb_flies(b, i) || (him ? b->hidden || f->view == OHB_FROM_SHIP : p->hidden)) continue;
        OhbFrame where = ship[i];
        const float size = (looks == 1 ? 4.0f : 1.0f) * (him ? units(f->several.size[1]) / 4 / units(p->size) : 1.0f);
        for (int k = 0; k < 3; k++) where.right[k] *= size, where.up[k] *= size, where.ahead[k] *= size;
        guest(s, s->theirs[looks], where, units(p->size) + 4.0f);
        const float about = him ? 1.0f : units(p->size);
        if (p->shield) sprite(s, where.at, about, -about, about, 1, OHB_OF_SHIELD + SDL_clamp((0x4000 - p->shield) / 0x1000, 0, 3));
    }
}
const OhbShow *ohb_shown(OhbShown *s, const OhbFlight *f, const OhbFrame *ship, const OhbCamera *camera, float part, float step) {
    const OhbScene *scene = f->scene;
    const OhbBattle *b = &scene->battle;
    const float back = (1.0f - part) * step;             /* how long ago that is, from where they are now */
    const float ahead[3] = { camera->from.ahead[0], camera->from.ahead[1], camera->from.ahead[2] };
    const int32_t to_eye[3] = { (int32_t)(-asinf(ahead[1]) * 10430.378f), 0, (int32_t)(atan2f(ahead[0], ahead[2]) * 10430.378f) };
    s->show = (OhbShow){ s->guest, s->sprite, s->spark, s->light, 0, 0, 0, 0, scene->headlight && b->arms.hull > 0, ship[b->pilot && b->me >= 0 ? b->me : 0] };
    s->pictures++;
    ships(s, f, ship);
    if (!b->pilot && f->view != OHB_FROM_SHIP && (b->arms.hull > 0 || b->player.falls) && !b->hidden) guest(s, s->ship, *ship, 8.0f);
    if (!b->pilot && scene->shield && f->view != OHB_FROM_SHIP && b->arms.hull > 0)   /* 16 pictures a second (0x464FB0) */
        sprite(s, ship->at, 1, -1, 1, 1, OHB_OF_SHIELD + SDL_clamp((0x4000 - scene->shield) / 0x1000, 0, 3));

    const int guardians = ohb_goal_sought(b, OHB_GUARDIAN) >= 0, jump = ohb_goal_sought(b, OHB_JUMP);
    for (int i = 0; i < b->actors.actors; i++) {
        const OhbActor *a = &b->actors.actor[i];
        const OhbActorType *t = ohb_actor_type(&b->actors, a);
        const int ruin = a->state == OHB_STATE_RUIN;
        const float size = a->toughness > 0 && !(t->guardian && !guardians) && !a->hidden ? grown(a, t, camera) : 0.0f;
        if (size <= 0.0f) continue;
        OhbFrame where = thing(scene, i, part);
        for (int k = 0; k < 3; k++) where.right[k] *= size, where.up[k] *= size, where.ahead[k] *= size;
        guest(s, scene->shape[ruin][a->type], where, units(ruin ? t->ruin_size : t->size) + 1.0f);
    }
    for (int i = 0; i < b->shots; i++) {
        const OhbShot *k = &b->shot[i];
        if (!k->speed) continue;
        const int w = k->weapon, turns = w == OHB_ARM_DISPERSION || w == 4 || (w >= 9 && w <= 16);
        int32_t at[3];
        for (int a = 0; a < 3; a++) at[a] = k->at[a] - (int32_t)((float)k->axis[a][2] * units(k->speed) * back);
        guest(s, w == OHB_ARM_VALKYRIE ? s->muzzle[(s->pictures / 2 + (unsigned)i) % 3] : w >= 0 && w < OHB_WEAPONS ? s->bolt[w] : -1, frame(at, turns ? to_eye : k->angle), 4.0f);
    }
    for (int i = 0; i < b->missiles; i++) {
        const OhbMissile *m = &b->missile[i];
        int32_t at[3];
        if (!m->speed) continue;
        for (int a = 0; a < 3; a++) at[a] = m->was[a] && m->age ? m->at[a] - (int32_t)((float)(m->at[a] - m->was[a]) * 4.0f * (1.0f - part)) : m->at[a];
        guest(s, s->bolt[m->weapon], frame(at, m->angle), 4.0f);
    }
    for (int i = 0; i < OHB_PIECES; i++) {
        const OhbPiece *p = &b->piece[i];
        int32_t at[3];
        if (!p->life) continue;
        for (int a = 0; a < 3; a++) at[a] = p->at[a] - (int32_t)((float)p->velocity[a] * back);
        guest(s, s->piece[p->model < 5 ? p->model : 4], frame(at, p->angle), 4.0f);
    }
    for (int i = 0; i < OHB_MINES; i++) if (b->mine[i].on)
        guest(s, s->bolt[OHB_ARM_MINE], ohb_frame(b->mine[i].at, (uint32_t)b->mine[i].angle[0], 0, (uint32_t)b->mine[i].angle[1]), 4.0f);
    for (int i = 0; i < OHB_MINES; i++) if (b->laid[i].on) guest(s, s->bolt[OHB_ARM_MINE], ohb_frame(b->laid[i].at, 0, 0, 0), 4.0f);

    if (jump >= 0) {                                     /* the way out, on the ground; it is there only then (0x472CD0) */
        const int32_t *at = b->goal[jump].at;
        guest(s, s->gate, ohb_frame((const int32_t[3]){ at[0], ohb_ground_at(&b->ground, at[0], at[2]), at[2] }, 0, 0, 0), 12.0f);
    }
    const int32_t had = b->sides == OHB_TOGETHER && b->me >= 0 ? 1 << b->me : 0;   /* what he has had already is there only for the others */
    for (int i = 0; i < b->gifts; i++) if (b->gift[i].kind >= 0 && b->gift[i].kind < OHB_GIFT_KINDS && !(b->gift[i].taken_for & had))
        guest(s, scene->gift_shape[b->gift[i].kind], frame(b->gift[i].at, to_eye), units(b->gift[i].size));

    for (int i = 0; i < OHB_BLASTS; i++) {               /* 16 pictures in a second, or in a second and a half on the ground (0x4771E0, 0x477590) */
        const OhbBlast *e = &b->blast[i];
        if (!e->life) continue;
        const int low = e->kind == OHB_BLAST_GROUND, n = e->age / (low ? 0x1800 : 0x1000);
        const float size = units(e->size);
        if (n > 15) continue;
        if (low) sprite(s, e->at, size / 2, 0, size, 1, OHB_OF_FIRE + n); else sprite(s, e->at, size, -size, size, 1, OHB_OF_BLAST + n);
    }
    for (int i = 0; i < OHB_FLASHES; i++) if (b->flash[i].life) {
        const float size = units(b->flash[i].size);
        sprite(s, b->flash[i].at, size, -size, size, 1, OHB_OF_PUFF + SDL_clamp((0x8000 - b->flash[i].life) / 0x2000, 0, 3));
    }
    for (int i = 0; i < OHB_PUFFS; i++) {                /* the original draws a tube with three sides (0x479040) */
        const OhbPuff *p = &b->puff[i];
        const int n = s->show.sprites;
        if (p->life <= 0 || p->age <= p->delay) continue;
        const float half = units(p->look) * (float)(p->life - p->age) / (float)p->life;
        sprite(s, p->from, half, 0, 0, 1, OHB_OF_PUFF + 3);
        for (int a = 0; a < 3 && s->show.sprites > n; a++) s->sprite[n].along[a] = units((int32_t)((uint32_t)(p->to[a] - p->from[a]) << 6) >> 6);
    }
    for (int i = 0; i < OHB_BURSTS; i++) {
        const OhbBurst *e = &b->burst[i];
        for (int k = 0; e->life > 0 && k < e->sparks && s->show.sparks < OHB_MOST_SPARKS; k++) {
            const OhbSpark *p = &e->spark[k];
            if (p->on != 1) continue;
            const float left = (float)(p->life - p->age) / (float)(p->life + 1);
            const int from = p->look == 8 ? 176 : 160, colour = from + (int)(15.0f * SDL_clamp(left, 0.0f, 1.0f));   /* two ramps of the palette's (0x4566C0) */
            OhbStroke *q = &s->spark[s->show.sparks++];
            for (int a = 0; a < 3; a++) {
                const int32_t d = a == 1 ? p->at[1] - camera->from.at[1] : (int32_t)(((uint32_t)p->at[a] - (uint32_t)camera->from.at[a]) << 6) >> 6;
                q->from[a] = units(d) - units(p->velocity[a]) * back, q->to[a] = q->from[a] - units(p->velocity[a]) * 0.012f;
                q->colour[a] = (float)f->world->palette.colour[colour][a] / 255.0f;
            }
            q->width = 0.0f, q->alpha = 1.0f, q->colour[3] = 1.0f;
        }
    }

    /* The nearest of what shines count. */
    float far[OHB_MOST_LIGHTS];
    for (int i = 0; i < scene->glows; i++) {
        const OhbGlow *g = &scene->glow[i];
        float d = 0;
        for (int a = 0; a < 3; a++) { const float x = units((int32_t)(((uint32_t)g->at[a] - (uint32_t)camera->from.at[a]) << 6) >> 6); d += x * x; }
        int n = s->show.lights;
        if (n == OHB_MOST_LIGHTS && d >= far[n - 1]) continue;
        if (n < OHB_MOST_LIGHTS) s->show.lights++; else n--;
        for (; n > 0 && far[n - 1] > d; n--) far[n] = far[n - 1], s->light[n] = s->light[n - 1];
        far[n] = d, s->light[n] = (OhbLight){ { g->at[0], g->at[1], g->at[2] }, units(g->bright) };
    }
    return &s->show;
}
