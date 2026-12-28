/* view.c - see app.h: where one looks from, the picture, and what is read in it */
#include "app.h"
#include "instruments.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- the picture */
/* He sits in the cockpit, and it is there. */
int app_in_cockpit(const App *a) {
    return a->painted && !a->cinema.kind && a->now->view == OHB_FROM_SHIP && a->host.instruments == OHB_COCKPIT && !a->args.elsewhere && a->now->scene->battle.arms.hull > 0;
}
/* From a little way off, while he has no ship and the others have. */
static OhbFrame from_afar(const App *a, OhbFrame eye) {
    const OhbBattle *b = &a->now->scene->battle;
    const float gone = (float)b->player.gone / 65536.0f, back = 14.0f * gone / (gone + 0.5f);
    int32_t to[3];
    OhbHit hit = { .when = 0x10000 };
    const OhbSolids all = ohb_scene_solids(a->now->scene);
    for (int part = 0; part < 3 && !hit.hit; part++) {   /* a way goes no farther than a cell at once */
        for (int i = 0; i < 3; i++) to[i] = eye.at[i] + (int32_t)((-eye.ahead[i] + (i == 1 ? 0.35f : 0.0f)) * back / 3 * 65536.0f);
        ohb_trace(&all, eye.at, to, OHB_SOLID_ALL, &hit);
        if (!hit.hit) memcpy(eye.at, to, sizeof to);
    }
    return eye;
}
/* Where each ship is seen in a picture that comes so much of the way from the last step to this one. */
static void ships(App *a, float part) {
    for (int i = 0; i < OHB_PILOTS && a->now->scene->battle.pilot; i++) a->ship[i] = ohb_session_ship(&a->party.session, i, part);
    if (!a->now->scene->battle.pilot) a->ship[0] = ohb_flight_ship(a->now, part);
}
static const OhbFrame *his_ship(const App *a) { return &a->ship[a->now->scene->battle.pilot ? SDL_max(a->now->scene->local, 0) : 0]; }
OhbFrame app_eye(const App *a, float part) {
    if (a->cinema.kind) return ohb_cinema_eye(&a->cinema, part);
    if (a->now->scene->battle.pilot && a->now->scene->battle.arms.hull <= 0) return from_afar(a, *his_ship(a));
    return ohb_flight_eye_from(a->now, *his_ship(a));
}
OhbCamera app_camera(const App *a, float part) {
    OhbCamera c = { app_eye(a, part), a->args.tall, { 0 }, app_in_cockpit(a) ? OHB_COCKPIT_RISE : 0 };
    for (int i = 0; i < 3; i++) c.velocity[i] = a->args.elsewhere || a->cinema.kind ? 0 : (float)a->now->ship.velocity[i] / 65536.0f;
    if (a->args.elsewhere) {
        const float turn = 65536.0f / 360.0f, *l = a->args.look;
        int32_t at[3];
        for (int i = 0; i < 3; i++) at[i] = (int32_t)(a->args.at[i] * 65536.0f);
        c.from = ohb_frame(at, (uint32_t)(int32_t)(l[0] * turn), (uint32_t)(int32_t)(l[1] * turn), (uint32_t)(int32_t)(l[2] * turn));
    }
    return c;
}
SDL_GPUTexture *app_picture(App *a, float part, int w, int h) {
    ships(a, part);
    const OhbCamera c = app_camera(a, part);
    return ohb_draw_picture(a->draw, a->now->world, &c, ohb_shown(&a->shown, a->now, a->ship, &c, part, 1.0f / STEPS), w, h);
}

/* ---- what he reads while he flies */
int app_in_picture(const OhbCamera *c, const int32_t at[3], float width, float height, float out[2], float *scale) {
    float to[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) {
        const uint32_t from = (uint32_t)at[i] - (uint32_t)c->from.at[i];
        const float way = (float)(i == 1 ? (int32_t)from : (int32_t)(from << 6) >> 6) / 65536.0f;
        to[0] += way * c->from.right[i], to[1] += way * c->from.up[i], to[2] += way * c->from.ahead[i];
    }
    *scale = to[2] > 0.1f ? height / 2 / c->tall / to[2] : 0;
    out[0] = width / 2 + to[0] * *scale, out[1] = height / 2 * (1 - c->rise) - to[1] * *scale;
    return *scale > 0 && out[0] > 0 && out[0] < width && out[1] > 0 && out[1] < height;
}
/* The map: where he is, and all the places that he has yet to go to. */
static OhbChart chart(App *a, const int32_t there[3]) {
    const OhbBattle *b = &a->now->scene->battle;
    const OhbShip *s = &a->now->ship;
    const int32_t shown = ohb_goal_shown(b);
    OhbChart m = { .shown = a->host.map && a->now->view != OHB_VIEWS, .caves = s->at[1] < 0, .cells = a->map_cells };
    if (!m.shown) return m;
    if (!(a->mapped >> m.caves & 1)) ohb_map_picture(a->now->world, m.caves), a->mapped |= 1 << m.caves;
    #define UNITS(v) ((float)((uint32_t)(v) & 0x3FFFFFF) / 65536.0f)
    m.at[0] = UNITS(s->at[0]), m.at[1] = UNITS(s->at[2]), m.heading = (float)(int16_t)s->angle[2] * 9.587379924e-05f;
    for (int i = 0; i < b->goals && m.marks < OHB_MAP_MARKS - 1; i++) {
        const OhbGoal *g = &b->goal[i];
        if (i == shown || g->done || (g->aim != OHB_CHECKPOINT && g->aim != OHB_BEACON && g->aim != OHB_WAY_DOWN && g->aim != OHB_WAY_UP && g->aim != OHB_JUMP)) continue;
        m.mark[m.marks].at[0] = UNITS(g->at[0]), m.mark[m.marks++].at[1] = UNITS(g->at[2]);
    }
    if (b->goals) m.mark[m.marks].at[0] = UNITS(there[0]), m.mark[m.marks].at[1] = UNITS(there[2]), m.mark[m.marks++].now = 1;   /* over the others */
    /* With others: his side, and the one that the arrow points to. */
    const int me = a->now->scene->local, who = b->pilot ? app_tracked(a) : -1, together = a->now->several.rules.sides == OHB_TOGETHER;
    for (int i = 0; b->pilot && me >= 0 && i < OHB_PILOTS; i++) {
        const int mate = together || (a->now->several.rules.sides == OHB_BY_TEAMS && b->pilot[i].team == b->pilot[me].team);
        if (i == me || !ohb_flies(b, i) || (i != who && !mate)) continue;
        const int32_t *at = a->now->several.ship[i].at;
        m.mark[m.marks].at[0] = UNITS(at[0]), m.mark[m.marks].at[1] = UNITS(at[2]), m.mark[m.marks].now = i == who;
        m.mark[m.marks++].color = together ? OHB_PHOSPHOR : ohb_team_color(a->now->several.rules.sides == OHB_BY_TEAMS ? b->pilot[i].team : -1);
    }
    return m;
}
static OhbDisplay display(App *a, const OhbCamera *from, float width, float height) {
    static const struct { int arm, control; } name[] = { { OHB_ARM_VALKYRIE, OHB_VALKYRIE }, { OHB_ARM_DISPERSION, OHB_DISPERSION }, { OHB_ARM_SERVO_KINETIC, OHB_SERVO_KINETIC },
        { OHB_ARM_RAPID_FIRE, OHB_RAPID_FIRE }, { OHB_ARM_DEAD_ON, OHB_SLEDGEHAMMER }, { OHB_ARM_CRUISE, OHB_SCORCHER }, { OHB_ARM_VIPER, OHB_VIPER }, { OHB_ARM_CLUSTER, OHB_LEGION },
        { OHB_ARM_MIRV, OHB_INDEPENDENCE }, { OHB_ARM_GUIDED_MIRV, OHB_HELLION }, { OHB_ARM_MINE, OHB_MINE }, { OHB_ARM_TURBO, OHB_AFTERBURNER } };
    const OhbBattle *b = &a->now->scene->battle;
    const OhbArms *arms = &b->arms;
    OhbDisplay d = { .hull = (float)arms->hull / 65536.0f, .shield = (float)arms->shield / 65536.0f, .energy = (float)arms->energy / 65536.0f,
                     .weapons = (float)arms->weapon_energy / 65536.0f, .turbo = (float)arms->ammunition[OHB_ARM_TURBO][0] / 65536.0f,
                     .weapon = "Super weapon", .left = arms->ammunition[arms->weapon][0], .line = a->now->scene->shown_for ? a->now->scene->shown : NULL,
                     .said = a->host.words ? ohb_audio_words(a->audio) : NULL, .lost = arms->hull <= 0, .hit = (float)a->now->scene->shaken / 8192.0f };
    for (size_t i = 0; i < SDL_arraysize(name); i++) if (name[i].arm == arms->weapon) d.weapon = ohb_controls[name[i].control].label;
    if (arms->weapon == OHB_ARM_TURBO) d.left = -1;
    if (app_in_cockpit(a)) {                                 /* the turbo has a gauge there, and the screen goes on showing the weapon */
        const OhbShip *s = &a->now->ship;
        const int is = arms->weapon == OHB_ARM_TURBO ? arms->weapon_before : arms->weapon;
        for (size_t i = 0; i < SDL_arraysize(name); i++) if (name[i].arm == is) d.weapon = ohb_controls[name[i].control].label;
        d.left = arms->ammunition[is][0], d.weapon_number = is, d.eve = a->eve, d.cockpit = 1, d.look = a->now->look & 3;
        d.throttle = (float)s->throttle / 65536.0f, d.pitch = (float)(int16_t)s->angle[0] * -9.587379924e-05f, d.bank = (float)(int16_t)s->angle[1] * -9.587379924e-05f;
        d.flash = ohb_weather_flash(&a->now->world->weather);
    }
    if (b->hit && b->hit->toughness > 0) d.target = ohb_actor_type(&b->actors, b->hit)->said, d.target_left = (float)b->hit->toughness / (float)SDL_max(b->hit->whole, 1);
    static char words[48];
    const OhbGoal *g = &b->goal[b->now];
    const int32_t *there = b->there;
    int32_t bearing = b->bearing, distance = b->distance;
    if (!b->pilot && b->now >= 0 && b->now < b->goals) {
        there = ohb_goal_place(b, b->now);
        ohb_goal_direction(b, there, &bearing, &distance);
    }
    if (ohb_goal_words(b, ohb_goal_shown(b), words) || strcpy(words, g->aim == OHB_BEACON_HERE ? "Drop a Beacon" : "Fly to Beacon")) {
        const float since = (float)(a->now->world->seconds - a->goal_since);
        float scale;
        d.goal = words, d.goal_far = distance, d.goal_way = (float)(int16_t)(bearing - 0x8000) * 9.587379924e-05f, d.goal_time = g->time > 0 ? g->time / 65536 : -1;
        d.goal_text = g->text, d.goal_text_typed = since / 2, d.goal_text_seen = a->tells ? 1.0f : SDL_clamp(9.0f - since, 0.0f, 1.0f);
        d.goal_in_view = app_in_picture(from, there, width, height, d.goal_at, &scale);
    }
    d.map = chart(a, there);
    if (arms->target >= 0 && arms->target < b->actors.actors) {
        const OhbActor *t = &b->actors.actor[arms->target];
        const OhbActorType *k = ohb_actor_type(&b->actors, t);
        const int32_t at[3] = { t->at[0] + k->middle[0], t->at[1] + k->middle[1], t->at[2] + k->middle[2] };
        float scale;
        app_in_picture(from, at, width, height, d.locked, &scale), d.locked[2] = (float)k->size / 65536.0f * 0.7f * scale;
    }
    return d;
}
void app_readings(App *a, const OhbCanvas *c, float part) {
    const OhbCamera from = app_camera(a, part);
    OhbDisplay d = display(a, &from, c->w, c->h);
    OhbOthers others;
    const int several = a->now->scene->battle.pilot != NULL;
    if (several) others = app_read_others(a, &d, &from, c->w, c->h);
    if (a->host.instruments != OHB_NO_INSTRUMENTS) ohb_display_draw(&d, c);
    if (several) ohb_others_draw(&others, c);
    if ((a->window || a->args.agent) && a->now->scene->battle.arms.hull > 0 && a->host.crosshair && !a->now->look)
        app_crosshair(c, &a->input, a->window ? SDL_GetWindowPixelDensity(a->window) : 1.0f, app_in_cockpit(a) ? OHB_COCKPIT_RISE : 0);
}
/* What the ship flies at; and with the mouse, where the pointer is that it turns to. */
void app_crosshair(const OhbCanvas *c, const OhbInput *in, float density, float rise) {
    const float u = SDL_max(c->h / 720.0f, 0.75f), x = c->w / 2, y = c->h / 2 * (1 - rise), line = SDL_max(SDL_floorf(1.5f * u), 1.0f);
    const OhbColor green = ohb_fade(OHB_PHOSPHOR, 0.75f);
    for (int i = 0; i < 4; i++) {
        const float dx = i < 2 ? (i ? 1.0f : -1.0f) : 0, dy = i < 2 ? 0 : i == 2 ? -1.0f : 1.0f, length = 7 * u, from = 6 * u;
        const float cx = x + dx * (from + length / 2), cy = y + dy * (from + length / 2), w = dx != 0 ? length : line, h = dx != 0 ? line : length;
        ohb_rect(c, cx - w / 2, cy - h / 2, w, h, green);
    }
    if (!in->flying || in->mouse != OHB_MOUSE_TOWARD) return;
    const float px = x + in->mx * density, py = y + in->my * density, r = 4 * u;
    const float diamond[8] = { px - r, py, px, py - r, px + r, py, px, py + r };
    c->poly(c->ctx, diamond, 4, ohb_fade(OHB_PHOSPHOR, 0.9f));
}
