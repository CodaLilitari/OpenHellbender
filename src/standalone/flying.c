/* flying.c - see app.h: a flight's beginning, and its steps */
#include "app.h"
#include "instruments.h"
#include "keep.h"
#include "original.h"

#include <string.h>

void app_land(App *a) {
    if (a->alone) ohb_scene_end(&a->scene), ohb_world_free(&a->world);
    a->alone = a->flying = 0, a->now = &a->flight, a->host.mission = -1, a->host.battle = NULL, a->cinema.kind = OHB_NO_CINEMA;
}
/* The world that is flown in now, to the card. */
int app_lay_out(App *a) {
    a->goal = -1, a->mapped = 0, a->late = 0, a->now->view = (OhbViewFrom)a->host.view, a->host.battle = &a->now->scene->battle;
    if (a->args.state_only) return a->flying = 1;
    ohb_shown_begin(&a->shown, a->now->world, a->now->scene->battle.pilot != NULL);
    if (!a->painted) ohb_instruments(&a->startup, &a->now->world->palette), a->painted = 1;
    return a->flying = ohb_draw_level(a->draw, a->now->world);
}
/* arms: his from the mission before, or NULL. kept: a flight to go on with, or NULL; 0 when that cannot be. */
int app_take_off(App *a, const char *level, const OhbArms *arms, const void *kept, size_t size) {
    const char *missing = "";
    const OhbArms has = arms ? *arms : (OhbArms){ 0 };
    app_land(a);
    if (!ohb_world_load(&a->world, &a->game, &a->startup, level, &missing)) {
        SDL_Log("%s: no .%s", level, missing);
        ohb_world_free(&a->world);
        return 0;
    }
    a->alone = 1;
    if (!ohb_flight_begin(&a->flight, &a->world, &a->scene, a->args.difficulty >= 0 ? a->args.difficulty : a->host.difficulty, arms ? &has : NULL)) {
        SDL_Log("%s: no room in memory", level);
        app_land(a);
        return 0;
    }
    OhbHel its;
    const int original = kept && size == OHB_HEL_SIZE && ohb_hel_read(&its, (const uint8_t *)kept);
    if (kept && !(original ? ohb_original_back : ohb_keep_back)(&a->flight, (const uint8_t *)kept, size)) { app_land(a); return 0; }
    a->armed = arms != NULL, a->arms = has, SDL_strlcpy(a->level, level, sizeof a->level);
    if (a->args.placed) {                                /* the ship begins somewhere else */
        const int32_t at[3] = { (int32_t)(a->args.start[0] * 65536.0f), (int32_t)(a->args.start[1] * 65536.0f), (int32_t)(a->args.start[2] * 65536.0f) };
        const int32_t angle[3] = { 0, 0, (int32_t)(a->args.start[3] * 65536.0f / 360.0f) & 0xFFFF };
        ohb_ship_place(&a->flight.ship, at, angle);
        a->flight.last = a->flight.ship, a->args.placed = 0;
    }
    OhbBattle *b = &a->scene.battle;                     /* as if he had done all that comes before it */
    for (int i = 0; i < b->goals && b->now < a->args.objective; i++) b->host.begins(b->host.who, b->now), ohb_goal_done(b);
    a->args.objective = 0;
    for (int i = 0; i < OHB_LEVELS; i++) if (!SDL_strcasecmp(a->host.campaign.level[i].level, level)) a->host.mission = i;
    if (app_lay_out(a)) return 1;
    SDL_Log("%s: %s", level, SDL_GetError());
    app_land(a);
    return 0;
}

AppLoaded app_load(App *a, const OhbSaves *from, int i) {
    size_t size;
    void *kept;
    if (!ohb_saves_read(from, i, &kept, &size)) return APP_DAMAGED;
    OhbSaved s = from->save[i];
    if (s.by != OHB_SAVED_HERE) {                        /* it does not say what he had as the mission began: should that begin again, he has what he has now */
        OhbOriginal its;
        if (!ohb_original_read(&its, (const uint8_t *)kept, size)) { SDL_free(kept); return APP_DAMAGED; }
        s.difficulty = its.difficulty, s.arms = its.arms, s.armed = 1;
    }
    a->host.difficulty = s.difficulty, a->args.difficulty = -1;   /* the save's own rules, for a checkpoint too, which has no scene to restore later */
    const int flies = kept && app_take_off(a, s.level, s.armed ? &s.arms : NULL, kept, size);
    SDL_free(kept);
    return flies ? APP_FLIES_ON : app_take_off(a, s.level, s.armed ? &s.arms : NULL, NULL, 0) ? APP_BEGINS : APP_GROUNDED;
}
AppLoaded app_load_file(App *a, const char *path) {
    static OhbSaves one;
    one.campaign = &a->host.campaign;
    const AppLoaded is = ohb_saves_take(&one, path) ? app_load(a, &one, 0) : APP_DAMAGED;
    if (is == APP_DAMAGED) SDL_Log("%s is no save, or a damaged one", path);
    return is;
}

/* What the weapons' controls ask for, of those that are held and those that have just gone down. */
OhbTriggers app_triggers(uint64_t held, uint64_t pressed, int back) {   /* back: Shift, for the objective before */
    static const uint8_t arm[][2] = { { OHB_VALKYRIE, OHB_ARM_VALKYRIE }, { OHB_DISPERSION, OHB_ARM_DISPERSION }, { OHB_SERVO_KINETIC, OHB_ARM_SERVO_KINETIC },
        { OHB_RAPID_FIRE, OHB_ARM_RAPID_FIRE }, { OHB_SLEDGEHAMMER, OHB_ARM_DEAD_ON }, { OHB_SCORCHER, OHB_ARM_CRUISE }, { OHB_VIPER, OHB_ARM_VIPER },
        { OHB_LEGION, OHB_ARM_CLUSTER }, { OHB_INDEPENDENCE, OHB_ARM_MIRV }, { OHB_HELLION, OHB_ARM_GUIDED_MIRV }, { OHB_MINE, OHB_ARM_MINE } };
    OhbTriggers t = { .fire = (int)(held >> OHB_FIRE & 1), .turbo = (int)(held >> OHB_AFTERBURNER & 1), .cloak = (int)(held >> OHB_CLOAK & 1),
                      .next = (int)(pressed >> OHB_NEXT_WEAPON & 1), .previous = (int)(pressed >> OHB_PREVIOUS_WEAPON & 1),
                      .target = (int)(pressed >> OHB_MISSILE_TARGET & 1), .to_weapons = (int)(pressed >> OHB_TO_WEAPONS & 1),
                      .to_shield = (int)(pressed >> OHB_TO_SHIELDS & 1),
                      .next_goal = !back && (pressed >> OHB_NEXT_OBJECTIVE & 1), .previous_goal = back && (pressed >> OHB_NEXT_OBJECTIVE & 1), .beacon = (int)(pressed >> OHB_DROP_BEACON & 1),
                      .headlight = (int)(pressed >> OHB_HEADLIGHT & 1) };
    for (size_t i = 0; i < SDL_arraysize(arm); i++) if (pressed >> arm[i][0] & 1) t.chosen |= 1u << arm[i][1];
    return t;
}

/* Where he looks from the ship while he holds one of these: quarter turns to the left. */
int app_looks(uint64_t held) { return held >> OHB_LOOK_LEFT & 1 ? 1 : held >> OHB_LOOK_BACK & 1 ? 2 : held >> OHB_LOOK_RIGHT & 1 ? 3 : 0; }
/* What he is to do is written out for him. */
void app_tell(App *a) { a->goal_since = a->now->world->seconds, ohb_audio_play(a->audio, "text-2.wav", 0); }
OhbTriggers app_hands(App *a, OhbControls *c, uint64_t *asked) {
    uint64_t held = 0, pressed = 0;
    ohb_input_step(&a->input, STEP, c);
    for (int i = 0; i < OHB_CONTROLS; i++) held |= (uint64_t)ohb_input_held(&a->input, i) << i, pressed |= (uint64_t)ohb_input_pressed(&a->input, i) << i;
    *asked |= pressed, a->now->look = app_looks(held);
    return app_triggers(held, pressed, (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);
}
OhbTriggers app_held(App *a, OhbControls *c, float seconds) {
    const Args *g = &a->args;
    uint64_t held = 0;
    for (int i = 0; i < g->holds; i++) if (seconds >= g->hold[i].from && seconds < g->hold[i].to) held |= (uint64_t)1 << g->hold[i].control;
    return app_buttons(a, c, held, 0);
}
OhbTriggers app_buttons(App *a, OhbControls *c, uint64_t held, int back) {
    static const uint8_t turns[OHB_TURN_KEYS] = { OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT };
    for (int i = 0; i < OHB_TURN_KEYS; i++) c->held[i] = ohb_key_way(c->held[i], (int)(held >> turns[i] & 1), STEP);
    c->faster = (int)(held >> OHB_FASTER & 1), c->slower = (int)(held >> OHB_SLOWER & 1);
    const OhbTriggers t = app_triggers(held, held & ~a->was, back);
    a->was = held, a->now->look = app_looks(held);
    return t;
}
void app_eve(App *a, const OhbControls *c, const OhbTriggers *t) {
    int32_t turn, down, roll;
    ohb_controls_ask(c, &turn, &down, &roll);
    a->eve = ohb_eve_holds((turn > OHB_FULL / 4) - (turn < -OHB_FULL / 4), (down > OHB_FULL / 4) - (down < -OHB_FULL / 4), t->fire, t->turbo);
}
void app_switches(App *a, uint64_t asked) {
    #define ASKED(control) (asked >> (control) & 1)
    if (a->alone && ASKED(OHB_NAV_COMPUTER)) {
        a->tells = !a->tells, ohb_audio_play(a->audio, a->tells ? "scrn2u.wav" : "scrn2d.wav", 0);
        if (a->tells) app_tell(a);
    }
    if (ASKED(OHB_CHANGE_VIEW)) a->host.view = a->now->view = (OhbViewFrom)((a->now->view + 1) % OHB_VIEWS);
    if (ASKED(OHB_INSTRUMENTS)) a->host.instruments = (a->host.instruments + 1) % OHB_INSTRUMENT_WAYS;
    if (ASKED(OHB_CROSSHAIR)) a->host.crosshair = !a->host.crosshair;
    if (ASKED(OHB_MAP)) a->host.map = !a->host.map;
    if (ASKED(OHB_MAP_CLOSER)) a->map_cells = SDL_max(a->map_cells / 2, 16);
    if (ASKED(OHB_MAP_FARTHER)) a->map_cells = SDL_min(a->map_cells * 2, OHB_CELLS);
}
/* One of the flight's steps, and whether the mission is over with it. */
OhbEnd app_step(App *a, const OhbControls *c, const OhbTriggers *t) {
    app_eve(a, c, t);
    ohb_flight_step(a->now, c, t, STEP);
    if (a->goal != a->now->scene->battle.now) a->goal = a->now->scene->battle.now, app_tell(a);
    ohb_audio_step(a->audio, a->now);
    return ohb_flight_end(a->now);
}
