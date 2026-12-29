/*
 * agent.c - one campaign flight on the other end of two private pipes.
 * See tools/standalone_agent.py. Each request is a little-endian pair
 * (operation, bytes) and that many bytes. Each answer has the same header,
 * with 0 for success or 1 for refusal in place of the operation, as in the
 * recompiled game's agent. Only the first answer is unsolicited.
 *
 * No player profile, wall clock, event pump, network or memory addresses.
 * A step is the only way to advance. EOF ends the session.
 */
#include "app.h"
#include "bot.h"
#include "keep.h"
#include "ui_sdl.h"
#include "../engine/math/way.h"

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { ADVANCE = 1, PICTURE, THINGS, GOALS, SAVE, RESTORE, ROUTE, RADAR, PICKUPS, NEXT_MISSION, CLEARANCE, SLOTS = 4, WORDS = 11 };

typedef struct {
    OhbControls controls;
    uint64_t    held;
    uint32_t    frame;
    float       mx, my;
    int         view, look, instruments, map, cells, crosshair, tells, goal, eve;
    double      since;
} Pilot;

typedef struct {
    Pilot    pilot;
    uint8_t *bytes;
    size_t   size;
    /* Frame-local light sources disappear at the next step. Player saves
     * omit them, but a paused picture must still show the same flashes. */
    int      glows;
    OhbGlow  glow[OHB_GLOWS];
} Checkpoint;

typedef struct {
    App        *app;
    Checkpoint  now, saved[SLOTS];
    OhbCapture  picture;
    int         ready;
} Agent;

static int answer(int refused, const void *data, uint32_t size) {
    const uint32_t head[] = { SDL_Swap32LE((uint32_t)refused), SDL_Swap32LE(size) };
    return fwrite(head, 1, sizeof head, stdout) == sizeof head && (!size || fwrite(data, 1, size, stdout) == size) && !fflush(stdout);
}
static int refuse(const char *why) { return answer(1, why, (uint32_t)strlen(why)); }

/* Integer fields keep the full precision of the engine, independent of locale.
 * Text from the archives is a bounded string of single-byte characters. */
static void quoted(SDL_IOStream *out, const char *text, size_t size) {
    SDL_WriteU8(out, '"');
    for (size_t i = 0; i < size && text[i]; i++) {
        const uint8_t c = (uint8_t)text[i];
        if (c < 32 || c >= 127 || c == '"' || c == '\\') SDL_IOprintf(out, "\\u%04x", (unsigned)c);
        else SDL_WriteU8(out, c);
    }
    SDL_WriteU8(out, '"');
}
static int send_json(SDL_IOStream *out) {
    const Sint64 size = SDL_GetIOSize(out);
    const void *data = SDL_GetPointerProperty(SDL_GetIOProperties(out), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, NULL);
    const int ok = data && size > 0 && size <= SDL_MAX_UINT32 && answer(0, data, (uint32_t)size);
    SDL_CloseIO(out);
    return ok;
}
static int alive(const OhbActors *all, int i) {
    return i >= 0 && i < all->actors && all->actor[i].toughness > 0 && all->actor[i].state != OHB_STATE_RUIN;
}
static void thing(SDL_IOStream *out, const OhbActors *all, int i) {
    const OhbActor *a = &all->actor[i];
    if (a->type < 0 || a->type >= all->types) { SDL_IOprintf(out, "null"); return; }
    const OhbActorType *t = ohb_actor_type(all, a);
    SDL_IOprintf(out, "{\"index\":%d,\"at\":[%d,%d,%d],\"kind\":%d,\"hp\":%d,\"whole\":%d,\"model\":",
                 i, a->at[0], a->at[1], a->at[2], t->kind, a->toughness, a->whole);
    quoted(out, t->name, sizeof t->name);
    SDL_IOprintf(out, ",\"friendly\":%d,\"about\":", !!t->friendly);
    quoted(out, t->said, sizeof t->said);
    SDL_WriteU8(out, '}');
}
static void goal(SDL_IOStream *out, const OhbBattle *b, int i) {
    const OhbGoal *g = &b->goal[i];
    /* The static coordinates can refer to a defeated actor, or to actor
     * zero for a guardian. Follow the same live place as the compass. */
    const int32_t *at = ohb_goal_place(b, i);
    SDL_IOprintf(out, "{\"index\":%d,\"at\":[%d,%d,%d],\"kind\":%d,\"done\":%d,\"optional\":%d,\"text\":",
                 i, at[0], at[1], at[2], g->aim, g->done, g->optional);
    quoted(out, g->text, sizeof g->text);
    if (g->time > 0) SDL_IOprintf(out, ",\"time\":%d", g->time);
    if (g->aim == OHB_DESTROY || g->aim == OHB_GUARDIAN || g->aim == OHB_ESCORT || g->aim == OHB_DESTROY_ONE) {
        int n = 0, left = 0;
        const int first = g->aim == OHB_DESTROY ? 1 : 0, last = first ? SDL_clamp(g->number[0], 0, 16) : 0;
        SDL_IOprintf(out, ",\"targets\":[");
        for (int j = first; j <= last; j++) {
            const int index = g->number[j];
            if (index < 0 || index >= b->actors.actors) continue;
            SDL_IOprintf(out, "%s%d", n++ ? "," : "", index);
            left += alive(&b->actors, index);
        }
        SDL_IOprintf(out, "],\"targets_left\":%d", left);
    }
    SDL_WriteU8(out, '}');
}
static int list(const OhbBattle *b, int goals) {
    SDL_IOStream *out = SDL_IOFromDynamicMem();
    if (!out) return refuse("No memory for the list");
    SDL_WriteU8(out, '[');
    int n = 0;
    for (int i = 0; i < (goals ? b->goals : b->actors.actors); i++) {
        if (!goals && !alive(&b->actors, i)) continue;
        if (n++) SDL_WriteU8(out, ',');
        if (goals) goal(out, b, i);
        else thing(out, &b->actors, i);
    }
    SDL_WriteU8(out, ']');
    return send_json(out);
}

/* Actor positions alone do not tell us whether a shot can hit. Use the
 * scene's active list (battle/scene.c), and the same local axes, weak
 * spots and multipart exception as ohb_actor_at. Never run a hit test:
 * hitting a part, even in a query, can change the battle. */
static void contact(SDL_IOStream *out, const OhbBattle *b, const OhbActor *a) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    const int parts = b->host.has_parts(b->host.who, t);
    const int spot = t->spots && a->state != OHB_STATE_SHUT && !parts;
    int32_t aim[3], v[3] = { 0 };
    for (int i = 0; i < 3; i++) {
        aim[i] = a->at[i];
        for (int j = 0; j < 3; j++) {
            aim[i] = ohb_add(aim[i], mul16(a->axis[i][j], t->middle[j]));
            v[i] = ohb_add(v[i], mul16(a->axis[i][j], a->velocity[j]));
        }
    }
    if (spot) ohb_actor_aim_at(b, a, aim);
    SDL_IOprintf(out, "{\"thing\":");
    thing(out, &b->actors, (int)(a - b->actors.actor));
    SDL_IOprintf(out, ",\"aim\":[%d,%d,%d],\"velocity\":[%d,%d,%d],\"lane\":%d,\"spot\":%d,\"parts\":%d",
                 aim[0], aim[1], aim[2], v[0], v[1], v[2], ohb_ways_sees(&b->ground, b->ship.at, aim), spot, parts);
    SDL_IOprintf(out, ",\"reload\":%d,\"bolt\":%d,\"damage\":%d,\"cannon\":%d,\"laser\":%d,\"missile\":%d}",
                 t->reload, t->bolt, t->damage, t->cannon, t->laser, t->missile);
}
static void projectile(SDL_IOStream *out, int first, const int32_t *at, const int32_t axis[3][3],
                       int32_t speed, int32_t life, int missile) {
    SDL_IOprintf(out, "%s{\"at\":[%d,%d,%d],\"velocity\":[%d,%d,%d],\"life\":%d,\"missile\":%d}",
                 first ? "" : ",", at[0], at[1], at[2], mul16(axis[0][2], speed), mul16(axis[1][2], speed),
                 mul16(axis[2][2], speed), life, missile);
}
static int radar(const OhbBattle *b) {
    SDL_IOStream *out = SDL_IOFromDynamicMem();
    if (!out) return refuse("No memory for radar");
    SDL_IOprintf(out, "{\"contacts\":[");
    int n = 0;
    for (int i = 0; i < b->actors.nears; i++) {
        const OhbActor *a = ohb_actor_near(&b->actors, i);
        if (!a->near || a->hidden || a->state == OHB_STATE_FALLS || !alive(&b->actors, (int)(a - b->actors.actor))) continue;
        if (n++) SDL_WriteU8(out, ',');
        contact(out, b, a);
    }
    SDL_IOprintf(out, "],\"incoming\":[");
    n = 0;
    for (int i = 0; i < b->shots; i++) {
        const OhbShot *s = &b->shot[i];
        if (s->owner > 0 && s->speed && s->damage) projectile(out, !n++, s->at, s->axis, s->speed, s->life, 0);
    }
    for (int i = 0; i < b->missiles; i++) {
        const OhbMissile *m = &b->missile[i];
        if (m->owner <= 0 || !m->speed) continue;
        int32_t axis[3][3];
        ohb_ship_axes(axis, m->angle);
        projectile(out, !n++, m->at, axis, m->speed, SDL_max(0, m->life - m->age), 1);
    }
    SDL_IOprintf(out, "]}");
    return send_json(out);
}
static int pickups(const OhbBattle *b) {
    SDL_IOStream *out = SDL_IOFromDynamicMem();
    if (!out) return refuse("No memory for pickups");
    SDL_WriteU8(out, '[');
    int n = 0;
    for (int i = 0; i < b->gifts; i++) {
        const OhbGift *g = &b->gift[i];
        if (g->kind < 0) continue;
        SDL_IOprintf(out, "%s{\"index\":%d,\"kind\":%d,\"at\":[%d,%d,%d],\"size\":%d}",
                     n++ ? "," : "", i, g->kind, g->at[0], g->at[1], g->at[2], g->size);
    }
    SDL_WriteU8(out, ']');
    return send_json(out);
}

/* Current objective, a numbered objective, actor or pickup. The reply is
 * advice only. None of the search or the pilot's memory survives it. */
static int route(const OhbFlight *f, const uint32_t *w, int resume) {
    const OhbBattle *b = &f->scene->battle;
    if (w[0] > 3 || (!w[0] && w[1]) || w[1] > INT32_MAX) return refuse("Invalid route request");
    const int goal = w[0] >= 2 ? -1 : w[0] == 1 ? (int)w[1] : b->now;
    const int actor = w[0] == 2 ? (int)w[1] : -1;
    OhbGuide g;
    const int pickup = w[0] == 3 ? (int)w[1] : -1;
    OhbDoor gate;
    if (resume) {
        const uint32_t cells = OHB_CELLS * OHB_CELLS;
        if (w[2] >= 2 * cells || w[3] >= 4 * cells || w[4] > 8) return refuse("Invalid gate reference");
        gate = (OhbDoor){ (int32_t)w[2], (int32_t)w[3], (int32_t)w[4] - 1 };
    }
    if (!ohb_bot_guide(f, goal, actor, pickup, resume ? &gate : NULL, &g)) return refuse("Cannot plan a route. Choose an objective, live actor or available pickup");
    SDL_IOStream *out = SDL_IOFromDynamicMem();
    if (!out) return refuse("No memory for the route");
    const int32_t *at = f->ship.at;
    SDL_IOprintf(out, "{\"goal\":%d,\"actor\":%d,\"at\":[%d,%d,%d],\"sees\":%d,\"below\":%d,\"above\":%d",
                 goal, g.actor, g.at[0], g.at[1], g.at[2], g.sees,
                 ohb_below(&b->ground, at[0], at[1], at[2]), ohb_above(&b->ground, at[0], at[1], at[2]));
    if (g.gate.cell >= 0) SDL_IOprintf(out, ",\"gate\":[%d,%d,%d]", g.gate.cell, g.gate.before, g.gate.by + 1);
    if (g.detour) SDL_IOprintf(out, ",\"detour\":[%d,%d,%d]", g.around[0], g.around[1], g.around[2]);
    if (g.found) SDL_IOprintf(out, ",\"next\":[%d,%d,%d],\"clear\":%d,\"waits\":%d,\"opens\":%d,\"bears\":%d",
                              g.next[0], g.next[1], g.next[2], g.clear, g.waits, g.opens, g.bears);
    SDL_WriteU8(out, '}');
    return send_json(out);
}

/* Up to three signed XYZ offsets fit in a normal pipe request. */
static int clearance(const OhbFlight *f, const uint32_t *w, uint32_t count) {
    uint32_t result[3];
    for (uint32_t i = 0; i < count; i++) {
        int32_t way[3];
        for (int j = 0; j < 3; j++) {
            way[j] = (int32_t)*w++;
            if (way[j] < -128 * 65536 || way[j] > 128 * 65536) return refuse("Clearance offset out of range");
        }
        if (!(way[0] || way[1] || way[2])) return refuse("Empty clearance direction");
        result[i] = SDL_Swap32LE((uint32_t)ohb_bot_clearance(f, way));
    }
    return answer(0, result, count * 4);
}

static uint64_t fingerprint(uint64_t h, const void *data, size_t n) {
    const uint8_t *p = data;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * UINT64_C(0x100000001b3);
    return h;
}

/* Use the player's flight save plus the controls and display state needed
 * to continue exactly. Hash the saved bytes and individual pilot fields
 * independently of GPU pixels. A map toggle matters even without a display. */
static int remember(Agent *g, uint64_t *hash) {
    const App *a = g->app;
    Checkpoint *k = &g->now;
    const size_t n = ohb_keep(a->now, NULL, 0);
    if (!n) return 0;
    if (n != k->size) {
        uint8_t *bytes = SDL_realloc(k->bytes, n);
        if (!bytes) return 0;
        k->bytes = bytes, k->size = n;
    }
    if (ohb_keep(a->now, k->bytes, n) != n) return 0;
    Pilot *p = &k->pilot;
    p->held = a->was, p->mx = a->input.mx, p->my = a->input.my;
    p->view = a->host.view, p->look = a->now->look, p->instruments = a->host.instruments;
    p->map = a->host.map, p->cells = a->map_cells, p->crosshair = a->host.crosshair;
    p->tells = a->tells, p->goal = a->goal, p->since = a->goal_since, p->eve = a->eve;
    const int32_t extra[] = { a->host.mission, p->view, p->look, p->instruments, p->map, p->cells, p->crosshair,
                              p->tells, p->goal, p->eve, p->controls.turn, p->controls.nose_up, p->controls.roll };
    uint64_t h = fingerprint(UINT64_C(0xcbf29ce484222325), k->bytes, n);
    h = fingerprint(h, extra, sizeof extra);
    h = fingerprint(h, p->controls.held, sizeof p->controls.held);
    h = fingerprint(h, &p->held, sizeof p->held);
    h = fingerprint(h, &p->mx, sizeof p->mx);
    h = fingerprint(h, &p->my, sizeof p->my);
    *hash = fingerprint(h, &p->since, sizeof p->since);
    return 1;
}

static uint64_t controls(void) {
    return ((UINT64_C(1) << OHB_TALK) - 1) | (UINT64_C(1) << OHB_LOOK_LEFT) |
           (UINT64_C(1) << OHB_LOOK_RIGHT) | (UINT64_C(1) << OHB_LOOK_BACK);
}

/* Report only the first occurrence of each event in a step. An agent can
 * also pause on the exact tick of a transition, even a short-lived lock. */
enum { GOT_LOCK, LOST_LOCK, INCOMING, DAMAGE, WRECKED, DESTROYED, OBJECTIVE, FAILED, CONTACT, MOVING, CRUSHED, EVENTS };
static const char *const events[EVENTS] = { "lock", "lost_lock", "incoming", "damage", "wrecked", "destroyed", "objective", "failed", "contact", "moving_terrain", "crushed" };
typedef struct { int target, hunted, hull, destroyed, goal, failed, moving, crushed; } Watch;
static Watch watch(const OhbFlight *f) {
    const OhbBattle *b = &f->scene->battle;
    return (Watch){ b->arms.target, f->scene->hunted, b->arms.hull, b->destroyed[0] + b->destroyed[1] + b->destroyed[2],
                    b->now, b->failed, ohb_quakes_moving(&f->world->quakes, f->ship.at), f->crushed };
}
static uint32_t changes(Watch was, Watch now, int touching) {
    uint32_t flags = 0;
    if (was.target != now.target) {
        if (was.target >= 0) flags |= 1u << LOST_LOCK;
        if (now.target >= 0) flags |= 1u << GOT_LOCK;
    }
    if (!was.hunted && now.hunted) flags |= 1u << INCOMING;
    if (was.hull > now.hull) flags |= 1u << DAMAGE;
    if (was.hull > 0 && now.hull <= 0) flags |= 1u << WRECKED;
    if (was.destroyed < now.destroyed) flags |= 1u << DESTROYED;
    if (was.goal != now.goal) flags |= 1u << OBJECTIVE;
    if (!was.failed && now.failed) flags |= 1u << FAILED;
    if (was.hull > 0 && touching) flags |= 1u << CONTACT;
    if (!was.moving && now.moving) flags |= 1u << MOVING;
    if (!was.crushed && now.crushed) flags |= 1u << CRUSHED;
    return flags;
}
static int paused(Agent *g, int hello, const uint32_t *first) {
    const App *a = g->app;
    const OhbScene *s = a->now->scene;
    const OhbShip *v = &a->now->ship;
    const OhbBattle *b = &s->battle;
    const OhbArms *r = &b->arms;
    const Pilot *p = &g->now.pilot;
    uint64_t hash;
    if (!remember(g, &hash)) return 0;
    g->ready = 0;
    SDL_IOStream *out = SDL_IOFromDynamicMem();
    if (!out) return 0;
    if (hello) {
        SDL_IOprintf(out, "{\"protocol\":\"standalone-1\",\"hz\":%d,\"slots\":%d,\"pictures\":%d,\"controls\":{",
                     STEPS, SLOTS, !a->args.state_only);
        for (int i = 0; i < OHB_CONTROLS; i++) if (controls() >> i & 1)
            SDL_IOprintf(out, "%s\"%s\":[%d,\"%s\"]", i ? "," : "", ohb_controls[i].name, i, ohb_controls[i].ini);
        SDL_IOprintf(out, "},\"events\":[");
        for (int i = 0; i < EVENTS; i++) SDL_IOprintf(out, "%s\"%s\"", i ? "," : "", events[i]);
        SDL_IOprintf(out, "],\"state\":");
    }
    SDL_IOprintf(out, "{\"frame\":%u,\"end\":%d,\"level_index\":%d,\"difficulty\":%d,\"data_hash\":\"%08x%08x\",\"level\":",
                 p->frame, (int)ohb_flight_end(a->now), a->host.mission, s->difficulty, (unsigned)(hash >> 32), (unsigned)hash);
    quoted(out, a->level, sizeof a->level);
    SDL_IOprintf(out, ",\"at\":[%d,%d,%d],\"angle\":[%d,%d,%d],\"velocity\":[%d,%d,%d],\"speed\":%d,\"throttle\":%d,",
                 v->at[0], v->at[1], v->at[2], v->angle[0], v->angle[1], v->angle[2], v->velocity[0], v->velocity[1], v->velocity[2],
                 v->speed[2], v->throttle);
    SDL_IOprintf(out, "\"hull\":%d,\"ship_energy\":%d,\"weapon_energy\":%d,\"shield_energy\":%d,\"cloaked\":%d,\"headlight\":%d,"
                 "\"weapon\":%d,\"before\":%d,\"ammo\":[", r->hull, r->energy, r->weapon_energy, r->shield, b->hidden, s->headlight,
                 r->weapon, r->weapon_before);
    for (int i = 0; i < 32; i++) SDL_IOprintf(out, "%s%d", i ? "," : "", r->ammunition[i][0]);
    SDL_IOprintf(out, "],\"camera\":%d,\"cockpit\":%d,\"map\":%d,\"cells\":%d,\"crosshair\":%d,\"nav\":%d,\"look\":%d,"
                 "\"held\":[%u,%u],\"mouse\":[%d,%d],\"objective\":", p->view, p->instruments, p->map, p->cells, p->crosshair,
                 p->tells, p->look, (unsigned)p->held, (unsigned)(p->held >> 32), (int)p->mx, (int)p->my);
    if (b->now >= 0 && b->now < b->goals) goal(out, b, b->now);
    else SDL_IOprintf(out, "null");
    SDL_IOprintf(out, ",\"target\":");
    if (r->target >= 0 && r->target < b->actors.actors) thing(out, &b->actors, r->target);
    else SDL_IOprintf(out, "null");
    SDL_IOprintf(out, ",\"incoming\":%d,\"failed\":%d,\"destroyed\":[%d,%d,%d],\"wards_lost\":%d,\"message\":",
                 s->hunted, b->failed, b->destroyed[0], b->destroyed[1], b->destroyed[2], b->wards_lost);
    quoted(out, s->shown_for ? s->shown : "", sizeof s->shown);
    SDL_IOprintf(out, ",\"moving_terrain\":%d,\"crushed\":%d,\"last_hit\":",
                 ohb_quakes_moving(&s->world->quakes, v->at), a->now->crushed);
    if (b->hit) thing(out, &b->actors, (int)(b->hit - b->actors.actor));
    else SDL_IOprintf(out, "null");
    if (first) {
        int n = 0;
        SDL_IOprintf(out, ",\"events\":{");
        for (int i = 0; i < EVENTS; i++) if (first[i]) SDL_IOprintf(out, "%s\"%s\":%u", n++ ? "," : "", events[i], first[i]);
        SDL_WriteU8(out, '}');
    }
    SDL_WriteU8(out, '}');
    if (hello) SDL_WriteU8(out, '}');
    return send_json(out);
}

/* ticks, two words each of held and tapped keys, three signed 16.16
 * axes (right, up, roll right), relative mouse x and y. Last word:
 * shift, center, then one bit per event to stop on. */
static int advance(Agent *g, const uint32_t *w) {
    App *a = g->app;
    const uint64_t held = w[1] | ((uint64_t)w[2] << 32), tap = w[3] | ((uint64_t)w[4] << 32);
    const uint32_t until = w[10] >> 2;
    uint32_t first[EVENTS] = { 0 };
    if (!w[0] || w[0] > 60 * STEPS || (held & tap) || ((held | tap) & ~controls()) || until >> EVENTS) return refuse("Invalid flight controls");
    for (int i = 5; i <= 9; i++) if ((int32_t)w[i] < -OHB_FULL || (int32_t)w[i] > OHB_FULL) return refuse("Invalid axis or mouse delta");
    if (ohb_flight_end(a->now) != OHB_FLIES_ON) return refuse("The mission has ended. Restore or start a new flight");
    OhbControls *c = &g->now.pilot.controls;
    Watch was = watch(a->now);
    for (uint32_t i = 0; i < w[0]; i++) {
        const uint64_t down = held | (i < STEPS / 10 ? tap : 0), pressed = down & ~a->was;
        const OhbTriggers t = app_buttons(a, c, down, (int)(w[10] & 1));
        float x = (float)(int32_t)w[5] / OHB_FULL, y = (float)(int32_t)w[6] / -OHB_FULL;
        a->input.moved_x = i ? 0 : (float)(int32_t)w[8], a->input.moved_y = i ? 0 : (float)(int32_t)w[9];
        ohb_input_mouse(&a->input, a->args.h, STEP, !i && (w[10] & 2), &x, &y);
        c->turn = (int32_t)(SDL_clamp(x, -1.0f, 1.0f) * OHB_FULL);
        c->nose_up = (int32_t)(SDL_clamp(y, -1.0f, 1.0f) * -OHB_FULL);
        c->roll = (int32_t)w[7];
        const OhbEnd end = app_step(a, c, &t);
        app_switches(a, pressed);
        g->now.pilot.frame++;
        const Watch now = watch(a->now);
        const uint32_t seen = changes(was, now, a->now->touching);
        for (int k = 0; k < EVENTS; k++) if ((seen >> k & 1) && !first[k]) first[k] = g->now.pilot.frame;
        if ((seen & until) || end != OHB_FLIES_ON) break;
        was = now;
    }
    return paused(g, 0, first);
}

static int checkpoint(Agent *g, int save, uint32_t slot) {
    if (slot >= SLOTS) return refuse("Invalid checkpoint number");
    Checkpoint *k = &g->saved[slot];
    if (save) {
        uint8_t *copy = SDL_realloc(k->bytes, g->now.size);
        if (!copy) return refuse("No room for the checkpoint");
        *k = g->now;
        k->bytes = memcpy(copy, g->now.bytes, k->size);
        const OhbScene *s = g->app->now->scene;
        k->glows = s->glows;
        memcpy(k->glow, s->glow, (size_t)k->glows * sizeof k->glow[0]);
        return answer(0, NULL, 0);
    }
    if (!k->bytes) return refuse("Empty checkpoint");
    App *a = g->app;
    const Pilot *p = &k->pilot;
    const char *level = a->host.campaign.level[a->host.mission].level;
    a->host.view = p->view;
    if (!app_take_off(a, level, NULL, k->bytes, k->size)) {
        SDL_Log("Cannot restore the checkpoint");
        return 0;                                       /* no live world to continue with */
    }
    g->now.pilot = *p;
    a->scene.glows = k->glows;
    memcpy(a->scene.glow, k->glow, (size_t)k->glows * sizeof k->glow[0]);
    a->was = p->held, a->input.mx = p->mx, a->input.my = p->my, a->now->look = p->look;
    a->host.instruments = p->instruments, a->host.map = p->map, a->map_cells = p->cells, a->host.crosshair = p->crosshair;
    a->tells = p->tells, a->goal = p->goal, a->goal_since = p->since, a->eve = p->eve;
    return paused(g, 0, NULL);
}

/* A picture is sampled at a step, not at the time of the request. Even
 * the muzzle flash phase depends on the flight, never on the observer. */
static int picture(Agent *g, const uint32_t *w) {
    App *a = g->app;
    if (a->args.state_only) return refuse("This session has no pictures");
    const uint32_t width = (uint32_t)a->args.w, height = (uint32_t)a->args.h;
    if (w[0] >= width || w[1] >= height || !w[2] || w[2] > width - w[0] || !w[3] || w[3] > height - w[1] || !w[4] || w[4] > w[2])
        return refuse("Invalid picture dimensions");
    if (!g->ready) {
        ohb_draw_settle(a->draw);
        a->shown.pictures = g->now.pilot.frame;
        if (!app_still(a, &g->picture) || (a->args.display && !g->picture.over)) return refuse("Cannot draw this picture");
        g->ready = 1;
    }
    const SDL_Rect rect = { (int)w[0], (int)w[1], (int)w[2], (int)w[3] };
    const int wide = (int)w[4], tall = SDL_max(1, rect.h * wide / rect.w);
    SDL_Surface *s = g->picture.page, *scaled = NULL;
    const uint8_t *pixels = (const uint8_t *)s->pixels + rect.y * s->pitch + rect.x * 4;
    if (wide < rect.w) {
        scaled = SDL_CreateSurface(wide, tall, SDL_PIXELFORMAT_ARGB8888);
        if (!scaled || !SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE) || !SDL_BlitSurfaceScaled(s, &rect, scaled, NULL, SDL_SCALEMODE_LINEAR)) {
            SDL_DestroySurface(scaled);
            return refuse("Cannot scale this picture");
        }
        s = scaled, pixels = s->pixels;
    }
    const uint32_t size = (uint32_t)(wide * tall * 3);
    void *rgb = SDL_malloc(size);
    const int ok = rgb && SDL_ConvertPixels(wide, tall, s->format, pixels, s->pitch, SDL_PIXELFORMAT_RGB24, rgb, wide * 3);
    SDL_DestroySurface(scaled);
    const int sent = ok ? answer(0, rgb, size) : refuse("Cannot read this picture");
    SDL_free(rgb);
    return sent;
}

static void fresh_controls(Agent *g) {
    App *a = g->app;
    ohb_input_fly(&a->input, 1);
    g->now.pilot = (Pilot){ 0 };
    g->now.pilot.controls.level = a->input.level, g->now.pilot.controls.boost = 1;
}

/* Like Next in the campaign menu. There is no destination or inventory
 * in this request. The completed battle supplies both. Only a full win
 * qualifies for a verified run, even where the menu also offers ejection. */
static int next_mission(Agent *g) {
    App *a = g->app;
    const int next = a->host.mission + 1;
    if (ohb_flight_end(a->now) != OHB_HAS_WON) return refuse("Win this mission first");
    if (next <= 0 || next >= OHB_LEVELS) return refuse("No more campaign missions");
    const char *level = a->host.campaign.level[next].level;
    if (!level[0] || !app_take_off(a, level, &a->now->scene->battle.arms, NULL, 0) || a->host.mission != next) {
        refuse("Cannot load the next campaign mission");
        return 0;
    }
    for (int i = 0; i < SLOTS; i++) {
        SDL_free(g->saved[i].bytes);
        g->saved[i].bytes = NULL;
    }
    a->was = 0, a->input.mx = a->input.my = 0;
    a->goal_since = 0, a->eve = 0;
    fresh_controls(g);
    return paused(g, 0, NULL);
}

static int session(Agent *g) {
    App *a = g->app;
    const int mission = a->args.mission ? a->args.mission : 1;
    const char *level = a->host.campaign.level[mission - 1].level;
    if (!level[0] || !app_take_off(a, level, NULL, NULL, 0) || a->host.mission != mission - 1) {
        refuse("Cannot load this campaign mission");
        return 0;
    }
    fresh_controls(g);
    int ok = paused(g, 1, NULL);
    while (ok) {
        uint32_t head[2], w[WORDS];
        const size_t n = fread(head, 1, sizeof head, stdin);
        if (!n && feof(stdin)) return 1;
        if (n != sizeof head) return 0;
        const uint32_t op = SDL_Swap32LE(head[0]), size = SDL_Swap32LE(head[1]);
        if (size > sizeof w || fread(w, 1, size, stdin) != size) return 0;
        for (uint32_t i = 0; i < size / 4; i++) w[i] = SDL_Swap32LE(w[i]);
        if (op == ADVANCE && size == sizeof w) ok = advance(g, w);
        else if (op == PICTURE && size == 20) ok = picture(g, w);
        else if ((op == THINGS || op == GOALS) && !size) ok = list(&a->now->scene->battle, op == GOALS);
        else if (op == CLEARANCE && size && size <= 36 && size % 12 == 0) ok = clearance(a->now, w, size / 12);
        else if (op == NEXT_MISSION && !size) ok = next_mission(g);
        else if (op == RADAR && !size) ok = radar(&a->now->scene->battle);
        else if (op == PICKUPS && !size) ok = pickups(&a->now->scene->battle);
        else if (op == ROUTE && (size == 8 || size == 20)) ok = route(a->now, w, size == 20);
        else if ((op == SAVE || op == RESTORE) && size == 4) ok = checkpoint(g, op == SAVE, w[0]);
        else ok = refuse("Unknown agent request or wrong size");
    }
    return 0;
}
int app_agent(App *a) {
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0) return 1;
#endif
    Agent g = { .app = a };
    const int ok = session(&g);
    for (int i = 0; i < SLOTS; i++) SDL_free(g.saved[i].bytes);
    SDL_free(g.now.bytes);
    if (g.picture.over) ui_sdl_close(), SDL_DestroyRenderer(g.picture.over);
    SDL_DestroySurface(g.picture.page);
    return !ok;
}
