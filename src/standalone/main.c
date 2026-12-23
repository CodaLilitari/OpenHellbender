/*
 * main.c - OpenHellbender's own program: the player's game files, and no
 * HELLBEND.EXE (docs/standalone.md).
 *
 *   openhellbender [--game FOLDER] [--level NAME]
 *
 * Without --level it begins with the title. For a look at the drawing alone,
 * and for tests, which have no window and no clock:
 *
 *   --shot FILE.png      one picture, and out
 *   --size 1280x720      its size, or the window's
 *   --at X,Y,Z --look PITCH,BANK,HEADING     from there and not from the ship
 *   --tall 0.75          how far the picture's upper edge is from the middle, 1 ahead
 *   --run SECONDS        first fly so long, in steps of a 60th of a second
 *   --hold NAME@MS:MS    with this control held from then on, for so long
 *   --start X,Y,Z,HEADING --objective 5      from there, and as if what comes before it were done
 *   --view cockpit|ship|behind   seen from there; the ship is the same place without the cockpit
 *   --map 32             the map too, so many cells of it
 *   --wav FILE.wav       what one hears of it
 *   --frames FILE        a picture for each 30th of a second of it, BGRA, one after the other
 *   --film morbos1       this one, and no flight
 *   --scene arrives|leaves   how the game flies there or away by itself, and --run so much of it
 *   --sight 4 --antialias 4 --textures hd    for this run, not the settings'; a pack's name or
 *                                            folder, or smooth for the game's own
 */
#include "audio.h"
#include "cinema.h"
#include "cockpit.h"
#include "display.h"
#include "instruments.h"
#include "draw.h"
#include "emblem.h"
#include "films.h"
#include "flight.h"
#include "host.h"
#include "keep.h"
#include "show.h"
#include "ui_sdl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { STEPS = 60, HOLDS = 32 };                         /* the flight's steps in a second */
static const int32_t STEP = 0x10000 / STEPS;
enum { THEN_FLY = -1 };

typedef struct {
    const char *game, *level, *shot, *textures, *wav, *film, *frames;
    int    w, h, elsewhere, antialias, view, instruments, difficulty, display, placed, objective, map, scene;
    float  sight, tall, run, at[3], look[3], start[4];
    struct { int control; float from, to; } hold[HOLDS];
    int    holds;
} Args;

typedef struct {
    Args          args;
    OhbPod        game, startup;
    char          folder[1024];                          /* where they are */
    SDL_GPUDevice *card;
    SDL_Window    *window;
    SDL_Renderer  *renderer;
    SDL_Texture   *seen;                                 /* the last picture, as the renderer knows it */
    OhbDraw       *draw;
    OhbAudio      *audio;                                /* or NULL: there is no sound */
    OhbFilms      films;
    int           then;                                  /* what comes after them: a flight, or an OhbMenuKind */
    int           away;                                  /* somebody else has the keyboard */
    int           armed;                                 /* he came with these arms from the mission before */
    OhbArms       arms;
    char          level[16];                             /* being flown */
    int           unseen;                                /* the mouse's pointer: it is for the menus */
    double        skips;                                 /* the key that goes past a film is shown for so many seconds more */
    OhbHost       host;
    OhbMenuHost   answers;
    OhbMenu       menu;
    OhbInput      input;
    OhbWorld      world;
    OhbFlight     flight;
    OhbCinema     cinema;                                /* the game flies by itself, while there is one */
    OhbScene      scene;                                 /* its battle */
    OhbShown      shown;                                 /* and what is seen of it */
    int           flying, quit;                          /* a world is there */
    int           goal, tells;                           /* what he was to do in the last step; and he wants to read of it all the time */
    int           eve;                                   /* how E.V.E. holds the stick: ohb_eve_holds */
    int           painted;                               /* the cockpit's pictures are there */
    int           mapped, map_cells;                     /* a bit for each of the level's two maps that is; and how much of it is shown */
    double        goal_since;                            /* the flight's seconds when that began */
    int           typing;
    double        late;                                  /* seconds the flight is behind the clock */
    Uint64        last, opened;
} App;

/* ---- the game's files */
static int archive(OhbPod *pod, const char *folder, const char *name) {
    static const char *const in[] = { "", "system/", "SYSTEM/", "data/", "DATA/" };
    char path[1024], other[32];
    for (int k = 0; k < 2; k++) {
        SDL_strlcpy(other, name, sizeof other);
        if (k) SDL_strlwr(other);
        for (size_t i = 0; i < SDL_arraysize(in); i++) {
            SDL_snprintf(path, sizeof path, "%s/%s%s", folder, in[i], other);
            if (ohb_pod_open(pod, path)) return 1;
        }
    }
    return 0;
}
/* The folder that was named, else this one, the program's, and one called game beside either. */
static int find_game(App *a) {
    const char *base = SDL_GetBasePath();
    char beside[1024], mine[1024];
    SDL_snprintf(mine, sizeof mine, "%s", base ? base : ".");
    SDL_snprintf(beside, sizeof beside, "%s/game", mine);
    const char *const all[] = { ".", "game", mine, beside };
    const char *const *folder = a->args.game ? &a->args.game : all;
    for (int i = 0; i < (a->args.game ? 1 : 4); i++)
        if (archive(&a->game, folder[i], "GAME.POD")) return SDL_strlcpy(a->folder, folder[i], sizeof a->folder), archive(&a->startup, folder[i], "STARTUP.POD"), 1;
    return 0;
}

/* ---- the command line */
static int numbers(const char *s, float *out, int n) {
    for (int i = 0; i < n; i++) {
        char *end;
        out[i] = (float)SDL_strtod(s, &end);
        if (end == s || (i + 1 < n && *end != ',')) return 0;
        s = end + 1;
    }
    return 1;
}
static int hold(Args *a, const char *s) {
    char name[32];
    float from, to;
    if (a->holds == HOLDS || SDL_sscanf(s, "%31[a-z_0-9]@%f:%f", name, &from, &to) != 3) return 0;
    a->hold[a->holds].control = ohb_control_named(name);
    a->hold[a->holds].from = from / 1000.0f, a->hold[a->holds].to = (from + to) / 1000.0f;
    return a->hold[a->holds++].control >= 0;
}
static int options(Args *a, int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        const char *k = argv[i], *s = i + 1 < argc ? argv[i + 1] : NULL;
        int ok = 1;
        #define IS(name) (!strcmp(k, name) && s && ++i)
        if (!strcmp(k, "--display")) { a->display = 1; continue; }
        if (IS("--game")) a->game = s;
        else if (IS("--level")) a->level = s;
        else if (IS("--shot")) a->shot = s;
        else if (IS("--wav")) a->wav = s;
        else if (IS("--film")) a->film = s;
        else if (IS("--frames")) a->frames = s;
        else if (IS("--scene")) a->scene = !strcmp(s, "leaves") ? OHB_LEAVES : OHB_ARRIVES;
        else if (IS("--size")) ok = SDL_sscanf(s, "%dx%d", &a->w, &a->h) == 2 && a->w >= 64 && a->h >= 64 && a->w <= 16384 && a->h <= 16384;
        else if (IS("--sight")) a->sight = (float)SDL_atof(s);
        else if (IS("--antialias")) a->antialias = SDL_atoi(s);
        else if (IS("--textures")) a->textures = s;
        else if (IS("--tall")) a->tall = (float)SDL_atof(s);
        else if (IS("--run")) a->run = (float)SDL_atof(s);
        else if (IS("--hold")) ok = hold(a, s);
        else if (IS("--view")) a->view = !strcmp(s, "behind") ? OHB_FROM_BEHIND : OHB_FROM_SHIP, a->instruments = strcmp(s, "cockpit") ? OHB_DISPLAY : OHB_COCKPIT;
        else if (IS("--difficulty")) a->difficulty = SDL_atoi(s), ok = a->difficulty >= 0 && a->difficulty <= 3;
        else if (IS("--start")) ok = a->placed = numbers(s, a->start, 4);
        else if (IS("--map")) a->map = SDL_atoi(s), ok = a->map >= 8 && a->map <= OHB_CELLS;
        else if (IS("--objective")) a->objective = SDL_atoi(s);
        else if (IS("--at")) ok = a->elsewhere = numbers(s, a->at, 3);
        else if (IS("--look")) ok = numbers(s, a->look, 3);
        else ok = 0;
        if (!ok) { SDL_Log("What is %s %s?", k, s ? s : ""); return 0; }
    }
    return 1;
}

/* ---- a flight */
static void land(App *a) {
    if (a->flying) ohb_scene_end(&a->scene), ohb_world_free(&a->world);
    a->flying = 0, a->host.mission = -1, a->host.battle = NULL, a->cinema.kind = OHB_NO_CINEMA;
}
/* arms: his from the mission before, or NULL. kept: a flight to go on with, or NULL; 0 when that cannot be. */
static int take_off(App *a, const char *level, const OhbArms *arms, const void *kept, size_t size) {
    const char *missing = "";
    const OhbArms has = arms ? *arms : (OhbArms){ 0 };
    land(a);
    if (!ohb_world_load(&a->world, &a->game, &a->startup, level, &missing)) {
        SDL_Log("%s: no .%s", level, missing);
        ohb_world_free(&a->world);
        return 0;
    }
    const OhbViewFrom view = a->flight.view;
    a->flying = 1, a->late = 0;
    if (!ohb_flight_begin(&a->flight, &a->world, &a->scene, a->args.difficulty >= 0 ? a->args.difficulty : a->host.difficulty, arms ? &has : NULL)) {
        SDL_Log("%s: no room in memory", level);
        land(a);
        return 0;
    }
    if (kept && !ohb_keep_back(&a->flight, (const uint8_t *)kept, size)) { land(a); return 0; }
    a->flight.view = view, a->host.battle = &a->scene.battle, a->goal = -1, a->mapped = 0;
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
    ohb_shown_begin(&a->shown, &a->world);
    for (int i = 0; i < OHB_LEVELS; i++) if (!SDL_strcasecmp(a->host.campaign.level[i].level, level)) a->host.mission = i;
    if (!a->painted) ohb_instruments(&a->startup, &a->world.palette), a->painted = 1;
    if (ohb_draw_level(a->draw, &a->world)) return 1;
    SDL_Log("%s: %s", level, SDL_GetError());
    land(a);
    return 0;
}
/* He sits in the cockpit, and it is there. */
static int in_cockpit(const App *a) {
    return a->painted && !a->cinema.kind && a->flight.view == OHB_FROM_SHIP && a->host.instruments == OHB_COCKPIT && !a->args.elsewhere && a->scene.battle.arms.hull > 0;
}
static OhbCamera camera(const App *a, float part) {
    OhbCamera c = { a->cinema.kind ? ohb_cinema_eye(&a->cinema, part) : ohb_flight_eye(&a->flight, part), a->args.tall, { 0 }, in_cockpit(a) ? OHB_COCKPIT_RISE : 0 };
    for (int i = 0; i < 3; i++) c.velocity[i] = a->args.elsewhere || a->cinema.kind ? 0 : (float)a->flight.ship.velocity[i] / 65536.0f;
    if (a->args.elsewhere) {
        const float turn = 65536.0f / 360.0f, *l = a->args.look;
        int32_t at[3];
        for (int i = 0; i < 3; i++) at[i] = (int32_t)(a->args.at[i] * 65536.0f);
        c.from = ohb_frame(at, (uint32_t)(int32_t)(l[0] * turn), (uint32_t)(int32_t)(l[1] * turn), (uint32_t)(int32_t)(l[2] * turn));
    }
    return c;
}
static SDL_GPUTexture *picture(App *a, float part, int w, int h) {
    const OhbCamera c = camera(a, part);
    return ohb_draw_picture(a->draw, &a->world, &c, ohb_shown(&a->shown, &a->flight, &c, part, 1.0f / STEPS), w, h);
}
/* What the weapons' controls ask for, of those that are held and those that have just gone down. */
static OhbTriggers triggers(uint64_t held, uint64_t pressed, int back) {   /* back: Shift, for the objective before */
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
static int looks(uint64_t held) { return held >> OHB_LOOK_LEFT & 1 ? 1 : held >> OHB_LOOK_BACK & 1 ? 2 : held >> OHB_LOOK_RIGHT & 1 ? 3 : 0; }
/* What he is to do is written out for him. */
static void tell(App *a) { a->goal_since = a->world.seconds, ohb_audio_play(a->audio, "text-2.wav", 0); }
/* One of the flight's steps, and whether the mission is over with it. */
static OhbEnd step(App *a, const OhbControls *c, const OhbTriggers *t) {
    int32_t turn, down, roll;
    ohb_controls_ask(c, &turn, &down, &roll);
    a->eve = ohb_eve_holds((turn > OHB_FULL / 4) - (turn < -OHB_FULL / 4), (down > OHB_FULL / 4) - (down < -OHB_FULL / 4), t->fire, t->turbo);
    ohb_flight_step(&a->flight, c, t, STEP);
    if (a->goal != a->scene.battle.now) a->goal = a->scene.battle.now, tell(a);
    ohb_audio_step(a->audio, &a->flight);
    return ohb_flight_end(&a->flight);
}

/* ---- without a window: a flight by the options, and a picture */
/* What he reads while he flies. */
static int in_picture(const OhbCamera *c, const int32_t at[3], float width, float height, float out[2], float *scale) {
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
static OhbChart chart(App *a) {
    const OhbBattle *b = &a->scene.battle;
    const OhbShip *s = &a->flight.ship;
    OhbChart m = { .shown = a->host.map && a->flight.view != OHB_VIEWS, .caves = s->at[1] < 0, .cells = a->map_cells };
    if (!m.shown) return m;
    if (!(a->mapped >> m.caves & 1)) ohb_map_picture(&a->world, m.caves), a->mapped |= 1 << m.caves;
    #define UNITS(v) ((float)((uint32_t)(v) & 0x3FFFFFF) / 65536.0f)
    m.at[0] = UNITS(s->at[0]), m.at[1] = UNITS(s->at[2]), m.heading = (float)(int16_t)s->angle[2] * 9.587379924e-05f;
    for (int i = 0; i < b->goals && m.marks < OHB_MAP_MARKS - 1; i++) {
        const OhbGoal *g = &b->goal[i];
        if (i == b->now || g->done || (g->aim != OHB_CHECKPOINT && g->aim != OHB_BEACON && g->aim != OHB_WAY_DOWN && g->aim != OHB_WAY_UP && g->aim != OHB_JUMP)) continue;
        m.mark[m.marks].at[0] = UNITS(g->at[0]), m.mark[m.marks++].at[1] = UNITS(g->at[2]);
    }
    if (b->goals) m.mark[m.marks].at[0] = UNITS(b->there[0]), m.mark[m.marks].at[1] = UNITS(b->there[2]), m.mark[m.marks++].now = 1;   /* over the others */
    return m;
}
static OhbDisplay display(App *a, float part, float width, float height) {
    static const struct { int arm, control; } name[] = { { OHB_ARM_VALKYRIE, OHB_VALKYRIE }, { OHB_ARM_DISPERSION, OHB_DISPERSION }, { OHB_ARM_SERVO_KINETIC, OHB_SERVO_KINETIC },
        { OHB_ARM_RAPID_FIRE, OHB_RAPID_FIRE }, { OHB_ARM_DEAD_ON, OHB_SLEDGEHAMMER }, { OHB_ARM_CRUISE, OHB_SCORCHER }, { OHB_ARM_VIPER, OHB_VIPER }, { OHB_ARM_CLUSTER, OHB_LEGION },
        { OHB_ARM_MIRV, OHB_INDEPENDENCE }, { OHB_ARM_GUIDED_MIRV, OHB_HELLION }, { OHB_ARM_MINE, OHB_MINE }, { OHB_ARM_TURBO, OHB_AFTERBURNER } };
    const OhbBattle *b = &a->scene.battle;
    const OhbArms *arms = &b->arms;
    OhbDisplay d = { .hull = (float)arms->hull / 65536.0f, .shield = (float)arms->shield / 65536.0f, .energy = (float)arms->energy / 65536.0f,
                     .weapons = (float)arms->weapon_energy / 65536.0f, .turbo = (float)arms->ammunition[OHB_ARM_TURBO][0] / 65536.0f,
                     .weapon = "Super weapon", .left = arms->ammunition[arms->weapon][0], .line = a->scene.shown_for ? a->scene.shown : NULL,
                     .said = a->host.words ? ohb_audio_words(a->audio) : NULL, .lost = arms->hull <= 0, .hit = (float)a->scene.shaken / 8192.0f };
    for (size_t i = 0; i < SDL_arraysize(name); i++) if (name[i].arm == arms->weapon) d.weapon = ohb_controls[name[i].control].label;
    if (arms->weapon == OHB_ARM_TURBO) d.left = -1;
    if (in_cockpit(a)) {                                 /* the turbo has a gauge there, and the screen goes on showing the weapon */
        const OhbShip *s = &a->flight.ship;
        const int is = arms->weapon == OHB_ARM_TURBO ? arms->weapon_before : arms->weapon;
        for (size_t i = 0; i < SDL_arraysize(name); i++) if (name[i].arm == is) d.weapon = ohb_controls[name[i].control].label;
        d.left = arms->ammunition[is][0], d.weapon_number = is, d.eve = a->eve, d.cockpit = 1, d.look = a->flight.look & 3;
        d.throttle = (float)s->throttle / 65536.0f, d.pitch = (float)(int16_t)s->angle[0] * -9.587379924e-05f, d.bank = (float)(int16_t)s->angle[1] * -9.587379924e-05f;
        d.flash = ohb_weather_flash(&a->world.weather);
    }
    if (b->hit && b->hit->toughness > 0) d.target = ohb_actor_type(&b->actors, b->hit)->said, d.target_left = (float)b->hit->toughness / (float)SDL_max(b->hit->whole, 1);
    const OhbCamera c = camera(a, part);
    static char words[48];
    const OhbGoal *g = &b->goal[b->now];
    if (ohb_goal_words(b, b->now, words) || strcpy(words, g->aim == OHB_BEACON_HERE ? "Drop a Beacon" : "Fly to Beacon")) {
        const float since = (float)(a->world.seconds - a->goal_since);
        float scale;
        d.goal = words, d.goal_far = b->distance, d.goal_way = (float)(int16_t)(b->bearing - 0x8000) * 9.587379924e-05f, d.goal_time = g->time > 0 ? g->time / 65536 : -1;
        d.goal_text = g->text, d.goal_text_typed = since / 2, d.goal_text_seen = a->tells ? 1.0f : SDL_clamp(9.0f - since, 0.0f, 1.0f);
        d.goal_in_view = in_picture(&c, b->there, width, height, d.goal_at, &scale);
    }
    d.map = chart(a);
    if (arms->target >= 0) {
        const OhbActor *t = &b->actors.actor[arms->target];
        const OhbActorType *k = ohb_actor_type(&b->actors, t);
        const int32_t at[3] = { t->at[0] + k->middle[0], t->at[1] + k->middle[1], t->at[2] + k->middle[2] };
        float scale;
        in_picture(&c, at, width, height, d.locked, &scale), d.locked[2] = (float)k->size / 65536.0f * 0.7f * scale;
    }
    return d;
}
static void say_where(const OhbFlight *f, int steps) {
    const OhbShip *s = &f->ship;
    SDL_Log("step %d: at %.3f %.3f %.3f, pitch %.1f bank %.1f heading %.1f, %.2f units a second", steps,
            s->at[0] / 65536.0, s->at[1] / 65536.0, s->at[2] / 65536.0, s->angle[0] * 360.0 / 65536, s->angle[1] * 360.0 / 65536,
            s->angle[2] * 360.0 / 65536, s->speed[2] / 65536.0);
}
/* One of its pictures, as the film has it but for its size, and what is heard of it till then, or of all of it. */
static int film_alone(App *a) {
    const Args *g = &a->args;
    SDL_Surface *s = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer *r = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    int n = 0;
    while (r && ohb_films_step(&a->films, n ? 1.0 / STEPS : 0) && (g->run <= 0.0f || n < g->run * STEPS)) ohb_audio_write(a->audio), n++;
    SDL_Log("%s: %.2f seconds", g->film, (double)n / STEPS);
    if (r && g->shot) SDL_RenderClear(r), ohb_films_draw(&a->films, r, g->w, g->h), SDL_RenderPresent(r);
    const int ok = r && (!g->shot || SDL_SavePNG(s, g->shot));
    ohb_films_end(&a->films), SDL_DestroyRenderer(r), SDL_DestroySurface(s);
    return !ok;
}
/* What there is to see now, with the display if that was asked for. */
typedef struct { SDL_Surface *page; SDL_Renderer *over; SDL_IOStream *frames; } Sheet;
static int still(App *a, Sheet *p) {
    const Args *g = &a->args;
    if (!p->page && (p->page = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_ARGB8888)) && g->display) p->over = SDL_CreateSoftwareRenderer(p->page);
    SDL_Surface *s = p->page && picture(a, 1.0f, g->w, g->h) ? ohb_draw_read(a->draw) : NULL;
    const int ok = s && SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE) && SDL_SetSurfaceClipRect(p->page, NULL) /* the display's last one */ &&
                   SDL_BlitSurface(s, NULL, p->page, NULL);
    const OhbCanvas *canvas = ok && p->over && !a->cinema.kind ? ui_sdl_begin(p->over, g->w, g->h) : NULL;
    if (canvas) {
        const OhbDisplay d = display(a, 1.0f, (float)g->w, (float)g->h);
        ohb_display_draw(&d, canvas), ui_sdl_end(), SDL_RenderPresent(p->over);
    }
    SDL_DestroySurface(s);
    return ok;
}
static void frame_now(App *a, Sheet *p, int step) {
    if (p->frames && step % 2 == 0 && still(a, p)) SDL_WriteIO(p->frames, p->page->pixels, (size_t)p->page->pitch * (size_t)p->page->h);
}
static int without_window(App *a) {
    const Args *g = &a->args;
    Sheet page = { NULL, NULL, g->frames ? SDL_IOFromFile(g->frames, "wb") : NULL };
    static const uint8_t turns[OHB_TURN_KEYS] = { OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT };
    if (g->film) return film_alone(a);
    if (!take_off(a, g->level ? g->level : a->host.campaign.level[0].level, NULL, NULL, 0)) return 1;
    ohb_audio_level(a->audio, &a->world);
    OhbControls c = { { 0 }, 0, 0, 0, 0, 0, a->input.level, 1 };
    uint64_t was = 0;
    const char *said = NULL;
    int n = 0;
    if (g->scene) {
        int on = ohb_cinema_begin(&a->cinema, &a->flight, (OhbCinemaKind)g->scene);
        for (; on && (float)n < g->run * STEPS; n++) {
            on = ohb_cinema_step(&a->cinema, &a->flight, STEP);
            if (g->scene == OHB_LEAVES) ohb_audio_step(a->audio, &a->flight); else ohb_audio_write(a->audio);
            frame_now(a, &page, n);
        }
        SDL_Log("scene: %s after %.2f seconds", on ? "still on" : "over", (double)n / STEPS);
    } else for (; (float)n < g->run * STEPS; n++) {
        uint64_t held = 0;
        for (int i = 0; i < g->holds; i++) if ((float)n / STEPS >= g->hold[i].from && (float)n / STEPS < g->hold[i].to) held |= (uint64_t)1 << g->hold[i].control;
        for (int i = 0; i < OHB_TURN_KEYS; i++) c.held[i] = ohb_key_way(c.held[i], (int)(held >> turns[i] & 1), STEP);
        c.faster = (int)(held >> OHB_FASTER & 1), c.slower = (int)(held >> OHB_SLOWER & 1);
        const OhbTriggers t = triggers(held, held & ~was, 0);
        was = held, a->flight.look = looks(held);
        const OhbEnd end = step(a, &c, &t);
        frame_now(a, &page, n);
        if (ohb_audio_words(a->audio) != said && (said = ohb_audio_words(a->audio))) SDL_Log("step %d: E.V.E.: %s", n, said);
        if (end == OHB_FLIES_ON) continue;
        SDL_Log("step %d: %s", n, end == OHB_HAS_WON ? "won" : end == OHB_HAS_EJECTED ? "ejected" : end == OHB_HAS_FAILED ? "failed" : "lost");
        break;
    }
    if (n) say_where(&a->flight, n);
    int ok = 1;
    if (g->shot) {
        ohb_draw_settle(a->draw);
        const Uint64 t = SDL_GetTicksNS();
        ok = still(a, &page) && SDL_SavePNG(page.page, g->shot);
        SDL_Log(ok ? "picture: %.1f ms" : "no picture", (double)(SDL_GetTicksNS() - t) / 1e6);
    }
    if (page.frames) SDL_CloseIO(page.frames);
    if (page.over) ui_sdl_close(), SDL_DestroyRenderer(page.over);
    SDL_DestroySurface(page.page);
    return !ok;
}

/* ---- the menus */
static int films(const App *a) { return a->films.film || a->films.nexts; }
static int looks_on(const App *a) { return films(a) || a->cinema.kind; }   /* he has nothing to do but to see it */
static void open_menu(App *a, OhbMenuKind kind) {        /* once a mission is over the title's tune is heard, as in 1996 */
    const int waits = kind == OHB_MENU_PAUSE || kind == OHB_MENU_SETTINGS;
    ohb_host_look(&a->host);
    ohb_menu_open(&a->menu, &a->answers, kind);
    ohb_audio_pause(a->audio, waits);
    if (!waits) ohb_audio_title(a->audio);
    a->opened = SDL_GetTicksNS();
    ohb_input_fly(&a->input, 0);
}
static void fly_on(App *a) {                             /* or the film goes on */
    ohb_menu_close(&a->menu);
    ohb_audio_pause(a->audio, 0);
    ohb_input_fly(&a->input, !looks_on(a));
    a->last = 0;
}
/* The last film is over, or there was none. */
static void after_films(App *a) {
    if (a->then != THEN_FLY) { open_menu(a, (OhbMenuKind)a->then); return; }
    ohb_audio_level(a->audio, &a->world);
    if (a->host.films) ohb_cinema_begin(&a->cinema, &a->flight, OHB_ARRIVES);
    fly_on(a);
}
/* ---- saved games */
static void tells_him(App *a, const char *text, int seconds) { SDL_strlcpy(a->scene.shown, text, sizeof a->scene.shown), a->scene.shown_for = seconds << 16; }
/* What one sees now, small; 16 of it to 9. */
static SDL_Surface *small_picture(App *a) {
    SDL_Surface *all = ohb_draw_read(a->draw), *s = all ? SDL_CreateSurface(480, 270, SDL_PIXELFORMAT_RGB24) : NULL;
    if (s) {
        const int w = SDL_min(all->w, all->h * 16 / 9), h = SDL_min(all->h, all->w * 9 / 16);
        SDL_SetSurfaceBlendMode(all, SDL_BLENDMODE_NONE);
        SDL_BlitSurfaceScaled(all, &(SDL_Rect){ (all->w - w) / 2, (all->h - h) / 2, w, h }, s, NULL, SDL_SCALEMODE_LINEAR);
    }
    SDL_DestroySurface(all);
    return s;
}
/* The flight, or, without one, a mission that is yet to begin. */
static int save(App *a, const char *name, const char *level, const OhbArms *arms, const OhbFlight *flight) {
    OhbSaved s = { .difficulty = a->flying ? a->scene.difficulty : a->host.difficulty, .armed = arms != NULL };
    const size_t size = flight ? ohb_keep(flight, NULL, 0) : 0;
    uint8_t *bytes = size ? (uint8_t *)SDL_malloc(size) : NULL;
    if (!a->host.home[0] || (size && !bytes)) return 0;
    if (arms) s.arms = *arms;
    if (bytes) ohb_keep(flight, bytes, size);
    SDL_strlcpy(s.name, name, sizeof s.name), SDL_strlcpy(s.level, level, sizeof s.level), SDL_GetCurrentTime(&s.when);
    SDL_Surface *picture = small_picture(a);
    const int ok = ohb_saves_write(&a->host.saves, &s, picture, bytes, size);
    if (!ok) SDL_Log("%s cannot be saved: %s", name, SDL_GetError());
    SDL_DestroySurface(picture), SDL_free(bytes);
    SDL_zeroa(a->host.pictured);
    return ok;
}
static void save_flight(App *a, const char *name) {
    tells_him(a, save(a, name, a->level, a->armed ? &a->arms : NULL, &a->flight) ? "Game saved" : "The game could not be saved", 3);
}
static void after_films(App *a);
static void load(App *a, int i) {
    size_t size = 0;
    if (i < 0 || i >= a->host.saves.saves) return;
    const OhbSaved s = a->host.saves.save[i];
    void *kept = ohb_saves_flight(&a->host.saves, i, &size);
    const int flies = kept && take_off(a, s.level, s.armed ? &s.arms : NULL, kept, size);
    SDL_free(kept);
    if (!flies && !take_off(a, s.level, s.armed ? &s.arms : NULL, NULL, 0)) { open_menu(a, OHB_MENU_TITLE); return; }
    a->host.difficulty = s.difficulty;
    if (flies) { ohb_audio_level(a->audio, &a->world), fly_on(a); return; }
    a->then = THEN_FLY, after_films(a);
    if (s.flight) tells_him(a, "That flight cannot go on: the mission begins again", 8);
}

static void film(App *a, const char *name) { if (a->host.films) ohb_films_add(&a->films, name); }
/* The films before a mission (0x4834C0, 0x4813E0): the campaign's beginning, the way to this world, and what is to be done there. */
static void set_out(App *a, int begins) {
    static const char *const opening[] = { "mslogo.smk", "tri.smk", "hell.smk", "intro.smk" };
    const OhbLevelFile *l = &a->world.file;
    for (size_t i = 0; begins && i < SDL_arraysize(opening); i++) film(a, opening[i]);
    film(a, l->film[2]), film(a, l->film[0]), film(a, l->film[3]), film(a, l->briefing_film);
    a->then = THEN_FLY;
    if (films(a)) fly_on(a); else after_films(a);
}
/* And those after one (0x482468, 0x4824DC, 0x45BAD0, 0x49A490). */
static void come_back(App *a, OhbEnd end) {
    static const char *const ours[] = { "eyrdie.smk", "iowahdie.smk", "kreshdie.smk" };   /* where one sees what became of the others, and not of him */
    const OhbLevelFile *l = &a->world.file;
    const int next = a->host.mission + 1;
    if ((end == OHB_HAS_WON || end == OHB_HAS_EJECTED) && next > 0 && next < OHB_LEVELS)   /* he goes on from here another day, if he likes */
        save(a, OHB_AUTOMATIC, a->host.campaign.level[next].level, &a->scene.battle.arms, NULL);
    if (end == OHB_HAS_WON) {
        film(a, l->film[1]), film(a, l->film[4]);
        if (a->host.mission == OHB_LEVELS - 1) film(a, "ending.smk"), film(a, "credits.smk");
    } else {
        int him = end == OHB_HAS_LOST;
        if (!him) film(a, l->lost_film);
        for (size_t i = 0; !him && i < SDL_arraysize(ours); i++) him = !SDL_strcasecmp(l->lost_film, ours[i]);
        if (him) film(a, "youdie.smk");
    }
    a->then = end == OHB_HAS_WON ? OHB_MENU_WON : end == OHB_HAS_EJECTED ? OHB_MENU_EJECTED : end == OHB_HAS_FAILED ? OHB_MENU_FAILED : OHB_MENU_LOST;
    if (!films(a)) after_films(a);
}
/* A scene is over, or he has seen enough of it. */
static void after_scene(App *a, OhbCinemaKind was) {
    a->cinema.kind = OHB_NO_CINEMA, a->late = 0;
    if (was == OHB_LEAVES) { come_back(a, OHB_HAS_WON); return; }
    a->flight.view = (OhbViewFrom)a->host.view;
    fly_on(a);
}
/* The flight is over; from a jump zone he leaves for space first. */
static void flight_over(App *a, OhbEnd end) {
    ohb_input_fly(&a->input, 0);
    a->late = 0;
    if (end != OHB_HAS_WON || !a->scene.battle.won || !a->host.films || !ohb_cinema_begin(&a->cinema, &a->flight, OHB_LEAVES)) come_back(a, end);
}
static void do_as_chosen(App *a) {
    int index = -1;
    const char *name = NULL;
    const OhbDo what = ohb_menu_take(&a->menu, &index, &name);
    switch (what) {
    case OHB_DO_RESUME: fly_on(a); break;
    case OHB_DO_NEW:
        if (index >= 0 && index < OHB_LEVELS && take_off(a, a->host.campaign.level[index].level, NULL, NULL, 0)) {
            picture(a, 1.0f, 960, 540), save(a, OHB_AUTOMATIC, a->level, NULL, NULL);
            set_out(a, !index);
        }
        else open_menu(a, OHB_MENU_TITLE);
        break;
    case OHB_DO_RETRY: case OHB_DO_NEXT: {               /* again with what a new pilot has, as in 1996; and on with what is left */
        const int next = a->host.mission + (what == OHB_DO_NEXT);
        const OhbBattle *b = &a->scene.battle;
        const int32_t parts = b->goal[b->now].aim == OHB_DESTROY_ONE ? b->arms.parts : 0;   /* the super weapon's stay then (0x426F60) */
        if (a->host.mission >= 0 && next < OHB_LEVELS && take_off(a, a->host.campaign.level[next].level, what == OHB_DO_NEXT ? &b->arms : NULL, NULL, 0)) {
            if (what == OHB_DO_NEXT) set_out(a, 0);
            else a->scene.battle.arms.parts = parts, a->then = THEN_FLY, after_films(a);   /* he has seen them */
        }
        else land(a), open_menu(a, OHB_MENU_TITLE);
        break;
    }
    case OHB_DO_SAVE: save_flight(a, name), fly_on(a); break;
    case OHB_DO_LOAD: load(a, index); break;
    case OHB_DO_LEAVE: land(a), open_menu(a, OHB_MENU_TITLE); break;
    case OHB_DO_QUIT: a->quit = 1; break;
    default: break;
    }
}
static int menu_key(SDL_Scancode s, SDL_Keymod mod) {    /* an OhbKey, or -1 */
    switch (s) {
    case SDL_SCANCODE_UP:       case SDL_SCANCODE_KP_8: return OHB_KEY_UP;
    case SDL_SCANCODE_DOWN:     case SDL_SCANCODE_KP_2: return OHB_KEY_DOWN;
    case SDL_SCANCODE_LEFT:     case SDL_SCANCODE_KP_4: return OHB_KEY_LEFT;
    case SDL_SCANCODE_RIGHT:    case SDL_SCANCODE_KP_6: return OHB_KEY_RIGHT;
    case SDL_SCANCODE_PAGEUP:   case SDL_SCANCODE_KP_9: return OHB_KEY_PAGE_UP;
    case SDL_SCANCODE_PAGEDOWN: case SDL_SCANCODE_KP_3: return OHB_KEY_PAGE_DOWN;
    case SDL_SCANCODE_HOME:     case SDL_SCANCODE_KP_7: return OHB_KEY_FIRST;
    case SDL_SCANCODE_END:      case SDL_SCANCODE_KP_1: return OHB_KEY_LAST;
    case SDL_SCANCODE_TAB:      return mod & SDL_KMOD_SHIFT ? OHB_KEY_TAB_BACK : OHB_KEY_TAB;
    case SDL_SCANCODE_RETURN:   case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: return OHB_KEY_CHOOSE;
    case SDL_SCANCODE_ESCAPE:   return OHB_KEY_BACK;
    case SDL_SCANCODE_DELETE:   case SDL_SCANCODE_BACKSPACE: return OHB_KEY_ERASE;
    default: return -1;
    }
}
static void menu_event(App *a, const SDL_Event *e) {
    OhbMenu *m = &a->menu;
    const float scale = SDL_GetWindowPixelDensity(a->window);
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: {
        const int key = menu_key(e->key.scancode, e->key.mod);
        if (ohb_menu_binding(m)) {
            if (key == OHB_KEY_BACK) ohb_menu_key(m, OHB_KEY_BACK, OHB_WITH_KEYS);
            else if (ohb_scan_code(e->key.scancode)) ohb_menu_bind(m, ohb_scan_code(e->key.scancode), -1);
        } else if (key >= 0 && !(ohb_menu_typing(m) && e->key.scancode == SDL_SCANCODE_SPACE)) ohb_menu_key(m, (OhbKey)key, OHB_WITH_KEYS);
        break;
    }
    case SDL_EVENT_TEXT_INPUT: ohb_menu_type(m, e->text.text); break;
    case SDL_EVENT_MOUSE_MOTION:
        if (e->motion.state & SDL_BUTTON_LMASK) ohb_menu_drag(m, e->motion.x * scale, e->motion.y * scale);
        else ohb_menu_mouse(m, e->motion.x * scale, e->motion.y * scale);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT) ohb_menu_press(m, e->button.x * scale, e->button.y * scale);
        if (e->button.button == SDL_BUTTON_RIGHT) ohb_menu_key(m, OHB_KEY_BACK, OHB_WITH_KEYS);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP: ohb_menu_release(m); break;
    case SDL_EVENT_MOUSE_WHEEL: ohb_menu_wheel(m, e->wheel.y); break;
    default: break;
    }
}
/* A controller in the menus: its buttons, and the stick as one way at a time, again and again while it is held. */
static void menu_pad(App *a) {
    static const struct { SDL_GamepadButton button; OhbKey key; } does[] = {
        { SDL_GAMEPAD_BUTTON_SOUTH, OHB_KEY_CHOOSE }, { SDL_GAMEPAD_BUTTON_EAST, OHB_KEY_BACK }, { SDL_GAMEPAD_BUTTON_WEST, OHB_KEY_ERASE },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, OHB_KEY_TAB_BACK }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, OHB_KEY_TAB }, { SDL_GAMEPAD_BUTTON_START, OHB_KEY_LEAVE } };
    static uint32_t was = ~0u;
    static int way_was = -1;
    static Uint64 again;
    SDL_Gamepad *pad = a->input.pad;
    if (!pad || !ohb_menu_is_open(&a->menu)) { was = ~0u, way_was = -1; return; }   /* what is held as it opens is not for it */
    uint32_t held = 0;
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++) held |= (uint32_t)SDL_GetGamepadButton(pad, (SDL_GamepadButton)b) << b;
    const uint32_t pressed = held & ~was;
    const SDL_GamepadType kind = SDL_GetGamepadType(pad);
    const OhbWith with = kind == SDL_GAMEPAD_TYPE_PS3 || kind == SDL_GAMEPAD_TYPE_PS4 || kind == SDL_GAMEPAD_TYPE_PS5 ? OHB_WITH_PLAYSTATION
                       : kind == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ? OHB_WITH_SWITCH : OHB_WITH_PAD;
    was = held;
    for (size_t i = 0; i < SDL_arraysize(does); i++) if (pressed >> does[i].button & 1) ohb_menu_key(&a->menu, does[i].key, with);
    const float x = (float)SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f, y = (float)SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
    #define HELD(b) (held >> SDL_GAMEPAD_BUTTON_DPAD_##b & 1)
    const int way = HELD(UP) || y < -0.6f ? OHB_KEY_UP : HELD(DOWN) || y > 0.6f ? OHB_KEY_DOWN : HELD(LEFT) || x < -0.6f ? OHB_KEY_LEFT
                  : HELD(RIGHT) || x > 0.6f ? OHB_KEY_RIGHT : -1;
    const Uint64 now = SDL_GetTicks();
    if (way >= 0 && (way != way_was || now >= again)) again = now + (way != way_was ? 380 : 85), ohb_menu_key(&a->menu, (OhbKey)way, with);
    way_was = way;
}

/* ---- the window */
static void skip(App *a) {
    a->skips = 0;
    if (!films(a)) { after_scene(a, a->cinema.kind); return; }
    ohb_films_skip(&a->films);
    if (!films(a)) after_films(a);                       /* it was the last */
}
static void looking_event(App *a, const SDL_Event *e) {
    const int key = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat ? (int)e->key.scancode : 0, button = e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e->gbutton.button : -1;
    if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_SPACE || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        button == SDL_GAMEPAD_BUTTON_SOUTH || button == SDL_GAMEPAD_BUTTON_EAST || button == SDL_GAMEPAD_BUTTON_START) skip(a);
    else if (key == SDL_SCANCODE_F10) open_menu(a, OHB_MENU_SETTINGS);
    else if (key || button >= 0 || (e->type == SDL_EVENT_MOUSE_MOTION && SDL_fabsf(e->motion.xrel) + SDL_fabsf(e->motion.yrel) > 2)) a->skips = 2.5;
}
static void full_screen(App *a) { SDL_SetWindowFullscreen(a->window, a->host.full_screen); }
static void event(App *a, const SDL_Event *e) {
    const int menu = ohb_menu_is_open(&a->menu);
    ohb_input_event(&a->input, e);
    if (e->type == SDL_EVENT_QUIT) {
        if (!a->flying || looks_on(a)) a->quit = 1;
        else { if (!menu) open_menu(a, OHB_MENU_PAUSE); ohb_menu_go(&a->menu, OHB_DO_QUIT); }
        return;
    }
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST || e->type == SDL_EVENT_WINDOW_FOCUS_GAINED) ohb_audio_away(a->audio, a->away = e->type == SDL_EVENT_WINDOW_FOCUS_LOST);
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST && !menu && !looks_on(a)) { open_menu(a, OHB_MENU_PAUSE); return; }   /* the ship does not fly on alone */
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat &&
        (e->key.scancode == SDL_SCANCODE_F11 || (e->key.scancode == SDL_SCANCODE_RETURN && (e->key.mod & SDL_KMOD_ALT)))) {
        a->host.full_screen = !a->host.full_screen, full_screen(a);
        return;
    }
    if (menu) { menu_event(a, e); return; }
    if (looks_on(a)) { looking_event(a, e); return; }
    if ((e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && (e->key.scancode == SDL_SCANCODE_ESCAPE || e->key.scancode == SDL_SCANCODE_PAUSE)) ||
        (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e->gbutton.button == SDL_GAMEPAD_BUTTON_START)) open_menu(a, OHB_MENU_PAUSE);
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && e->key.scancode == SDL_SCANCODE_F10) open_menu(a, OHB_MENU_SETTINGS);
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat || a->scene.battle.arms.hull <= 0) return;
    if (e->key.scancode == SDL_SCANCODE_F5 || (e->key.scancode == SDL_SCANCODE_S && e->key.mod & SDL_KMOD_CTRL)) save_flight(a, OHB_QUICK), a->last = 0;
    if (e->key.scancode == SDL_SCANCODE_F9) load(a, ohb_saves_named(&a->host.saves, OHB_QUICK));
}

static int open_draw(App *a) {
    if (a->seen) SDL_DestroyTexture(a->seen), a->seen = NULL;
    ohb_draw_close(a->draw);
    a->draw = ohb_draw_open(a->card, &a->host.draw);
    if (!a->draw) { SDL_Log("The graphics card cannot: %s", SDL_GetError()); return 0; }
    return !a->flying || ohb_draw_level(a->draw, &a->world);
}
static int settings_changed(App *a) {
    a->host.changed = 0;
    full_screen(a);
    SDL_SetRenderVSync(a->renderer, a->host.sync ? 1 : 0);
    return ohb_draw_options(a->draw, &a->host.draw, a->flying ? &a->world : NULL) || open_draw(a);
}

/* The picture as a texture of the renderer's, for the window and behind the menus. */
static SDL_Texture *for_renderer(App *a, SDL_GPUTexture *t, int w, int h) {
    static SDL_GPUTexture *of;
    if (a->seen && of == t && a->seen->w == w && a->seen->h == h) return a->seen;
    if (a->seen) SDL_DestroyTexture(a->seen);
    const SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
    SDL_SetPointerProperty(p, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, t);
    a->seen = SDL_CreateTextureWithProperties(a->renderer, p), of = t;
    SDL_DestroyProperties(p);
    if (a->seen) SDL_SetTextureBlendMode(a->seen, SDL_BLENDMODE_NONE);
    return a->seen;
}
/* What the ship flies at; and with the mouse, where the pointer is that it turns to. */
static void crosshair(const OhbCanvas *c, const OhbInput *in, float density, float rise) {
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
static void show(App *a, float part) {
    int w = 0, h = 0;
    SDL_Texture *t = NULL;
    SDL_GetRenderOutputSize(a->renderer, &w, &h);
    if (w < 1 || h < 1) { SDL_Delay(20); return; }       /* the window is put away */
    const int film = films(a), looks = looks_on(a), menu = ohb_menu_is_open(&a->menu);
    if (a->flying && !film) {
        const OhbFrame ear = a->cinema.kind ? ohb_cinema_eye(&a->cinema, part) : ohb_flight_eye(&a->flight, part);
        SDL_GPUTexture *p = picture(a, part, w, h);
        ohb_audio_hear(a->audio, &ear);
        t = p ? for_renderer(a, p, w, h) : NULL;
    }
    SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 255);
    SDL_RenderClear(a->renderer);
    const SDL_FRect all = { 0, 0, (float)w, (float)h };
    if (t) SDL_RenderTexture(a->renderer, t, NULL, &all);
    if (film) ohb_films_draw(&a->films, a->renderer, w, h);
    if (menu || t || (film && a->skips > 0)) {
        const OhbCanvas *c = ui_sdl_begin(a->renderer, w, h);
        if (c && looks && !menu && a->skips > 0) ohb_menu_skip(c, a->menu.with, (float)SDL_min(a->skips * 2, 1.0));
        if (c && !looks && !menu) {
            const OhbDisplay d = display(a, part, (float)w, (float)h);
            if (a->host.instruments != OHB_NO_INSTRUMENTS) ohb_display_draw(&d, c);
            if (a->scene.battle.arms.hull > 0 && a->host.crosshair && !a->flight.look) crosshair(c, &a->input, SDL_GetWindowPixelDensity(a->window), in_cockpit(a) ? OHB_COCKPIT_RISE : 0);
        }
        if (c && menu) {
            const float amount = (float)((double)(SDL_GetTicksNS() - a->opened) / 1.4e8);
            if (t) ui_sdl_backdrop(t, &all, SDL_min(amount, 1.0f));
            else if (film) ohb_rect(c, 0, 0, c->w, c->h, ohb_fade(0xFF000000u, 0.55f * SDL_min(amount, 1.0f)));
            ohb_menu_draw(&a->menu, c, (double)SDL_GetTicksNS() / 1e9);
        }
        if (c) ui_sdl_end();
    }
    SDL_RenderPresent(a->renderer);
}

static void emblem(const OhbPod *startup) {              /* the game's, at the three sizes windows need */
    size_t n;
    int w, h, cw, ch;
    uint8_t *file = ohb_pod_read(startup, "ui/splash.bmp", &n);
    uint32_t *all = file ? ohb_bmp(file, n, &w, &h) : NULL, *e = all ? ohb_cut_out(all, w, h, &cw, &ch) : NULL;
    for (int k = 0; e && k < 3; k++) {
        ui_sdl_picture(OHB_PICTURE_EMBLEM, e, cw << k, ch << k);
        uint32_t *next = k < 2 ? ohb_double(e, cw << k, ch << k) : NULL;
        free(e), e = next;
    }
    free(all), free(file);
}

static int with_window(App *a) {
    a->window = SDL_CreateWindow("OpenHellbender", a->args.w, a->args.h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    a->renderer = a->window ? SDL_CreateGPURenderer(a->card, a->window) : NULL;
    if (!a->renderer) { SDL_Log("No window: %s", SDL_GetError()); return 1; }
    a->input.window = a->window;
    settings_changed(a);
    SDL_ShowWindow(a->window);
    emblem(&a->startup);
    a->then = OHB_MENU_TITLE;
    if (!a->args.film) {
        if (a->args.level && take_off(a, a->args.level, NULL, NULL, 0)) a->then = THEN_FLY;
        after_films(a);
    }
    while (!a->quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) event(a, &e);
        menu_pad(a);
        const int unseen = !ohb_menu_is_open(&a->menu);
        if (unseen != a->unseen) (a->unseen = unseen) ? SDL_HideCursor() : SDL_ShowCursor();
        const int typing = ohb_menu_typing(&a->menu);
        if (typing != a->typing) (a->typing = typing) ? SDL_StartTextInput(a->window) : SDL_StopTextInput(a->window);
        if (a->host.changed && !settings_changed(a)) return 1;
        if (a->host.heard) {
            ohb_audio_set(a->audio, (float)a->host.sounds / 10.0f, (float)a->host.music / 10.0f, a->host.speaks);
            if (a->host.heard > 1) ohb_audio_play(a->audio, "laser3.wav", 1);   /* so loud */
            a->host.heard = 0;
        }
        do_as_chosen(a);
        Uint64 now = SDL_GetTicksNS();
        const double since = a->last ? (double)(now - a->last) / 1e9 : 0;
        a->skips = SDL_max(a->skips - since, 0);
        if (looks_on(a) && (ohb_menu_is_open(&a->menu) || a->away)) {}   /* it waits for him */
        else if (films(a)) {
            const int seen = ohb_films_step(&a->films, since);
            if (!seen) after_films(a);
            if (seen == 2) now = SDL_GetTicksNS();       /* a new one, and its time begins now */
        } else if (a->cinema.kind) {
            const OhbCinemaKind is = a->cinema.kind;
            for (a->late = SDL_min(a->late + since, 0.25); a->cinema.kind && a->late >= 1.0 / STEPS; a->late -= 1.0 / STEPS)
                if (ohb_cinema_step(&a->cinema, &a->flight, STEP) && is == OHB_LEAVES) ohb_audio_step(a->audio, &a->flight);
            if (!a->cinema.kind) after_scene(a, is);
        } else if (a->flying && !ohb_menu_is_open(&a->menu)) {
            a->late = SDL_min(a->late + since, 0.25);
            uint64_t asked = 0;                          /* what has gone down in these steps */
            for (; a->late >= 1.0 / STEPS; a->late -= 1.0 / STEPS) {
                OhbControls c;
                uint64_t held = 0, pressed = 0;
                ohb_input_step(&a->input, STEP, &c);
                for (int i = 0; i < OHB_CONTROLS; i++) held |= (uint64_t)ohb_input_held(&a->input, i) << i, pressed |= (uint64_t)ohb_input_pressed(&a->input, i) << i;
                asked |= pressed;
                const OhbTriggers t = triggers(held, pressed, (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);
                a->flight.look = looks(held);
                const OhbEnd end = step(a, &c, &t);
                if (end == OHB_FLIES_ON) continue;
                flight_over(a, end);
                break;
            }
            #define ASKED(control) (asked >> (control) & 1)
            if (ASKED(OHB_NAV_COMPUTER)) {
                a->tells = !a->tells, ohb_audio_play(a->audio, a->tells ? "scrn2u.wav" : "scrn2d.wav", 0);
                if (a->tells) tell(a);
            }
            if (ASKED(OHB_CHANGE_VIEW)) a->host.view = a->flight.view = (OhbViewFrom)((a->flight.view + 1) % OHB_VIEWS);
            if (ASKED(OHB_INSTRUMENTS)) a->host.instruments = (a->host.instruments + 1) % OHB_INSTRUMENT_WAYS;
            if (ASKED(OHB_CROSSHAIR)) a->host.crosshair = !a->host.crosshair;
            if (ASKED(OHB_MAP)) a->host.map = !a->host.map;
            if (ASKED(OHB_MAP_CLOSER)) a->map_cells = SDL_max(a->map_cells / 2, 16);
            if (ASKED(OHB_MAP_FARTHER)) a->map_cells = SDL_min(a->map_cells * 2, OHB_CELLS);
        }
        a->last = now;
        show(a, (float)(a->late * STEPS));
        if (!a->host.sync) SDL_DelayNS(500000);
    }
    return 0;
}

int main(int argc, char **argv) {
    static App a;
    a.map_cells = 64;
    a.args = (Args){ .w = 1280, .h = 720, .tall = 1.0f, .view = -1, .difficulty = -1 };
    if (!options(&a.args, argc, argv)) return 2;
    const int window = !a.args.shot && a.args.run <= 0.0f && !(a.args.film && a.args.wav);
    if (!SDL_Init(SDL_INIT_VIDEO | (window ? SDL_INIT_GAMEPAD : 0))) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    int failed = 1;
    if (!find_game(&a)) {
        const char *why = "OpenHellbender needs the game's own files: GAME.POD and STARTUP.POD, from the system folder of an installed Hellbender or "
                          "of its disc. Put the program beside them, or name their folder with --game.";
        SDL_Log("%s", why);
        if (window) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenHellbender", why, NULL);
        return 1;
    }
    ohb_input_begin(&a.input, NULL);
    ohb_host_begin(&a.host, &a.answers, &a.input, &a.game, a.folder, window);
    if (a.args.sight > 0) a.host.draw.sight = a.args.sight;
    if (a.args.antialias > 0) a.host.draw.antialias = a.args.antialias;
    if (a.args.textures && !ohb_host_textures(&a.host, a.args.textures)) SDL_Log("no texture pack %s in %s", a.args.textures, a.host.packs_in);
    if (a.args.view >= 0) a.host.view = a.args.view, a.host.instruments = a.args.instruments;
    else if (!window) a.host.view = OHB_FROM_BEHIND, a.host.instruments = OHB_DISPLAY;
    if (a.args.map) a.host.map = 1, a.map_cells = a.args.map;
    a.flight.view = (OhbViewFrom)a.host.view;
    if (window || a.args.wav) a.audio = ohb_audio_open(&a.game, &a.startup, a.folder, window ? NULL : a.args.wav);
    ohb_audio_set(a.audio, (float)a.host.sounds / 10.0f, (float)a.host.music / 10.0f, a.host.speaks);
    ohb_films_find(&a.films, a.folder, a.audio);
    if (a.args.film) {
        char name[32];
        SDL_snprintf(name, sizeof name, "%s%s", a.args.film, SDL_strrchr(a.args.film, '.') ? "" : ".smk");
        if (!ohb_films_add(&a.films, name)) SDL_Log("no film %s", name);
    }
    a.card = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!a.card) SDL_Log("No graphics card: %s", SDL_GetError());
    else if (open_draw(&a)) failed = window ? with_window(&a) : without_window(&a);
    ohb_films_end(&a.films);
    ohb_audio_close(a.audio);
    if (a.seen) SDL_DestroyTexture(a.seen);
    ohb_draw_close(a.draw);
    ui_sdl_close();
    SDL_DestroyRenderer(a.renderer);
    ohb_input_end(&a.input);
    SDL_DestroyWindow(a.window);
    if (a.card) SDL_DestroyGPUDevice(a.card);
    land(&a);
    ohb_host_end(&a.host);
    ohb_pod_close(&a.game), ohb_pod_close(&a.startup);
    SDL_Quit();
    return failed;
}
