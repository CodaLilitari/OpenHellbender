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
#include "app.h"
#include "emblem.h"
#include "keep.h"
#include "ui_sdl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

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
    ohb_audio_level(a->audio, a->now->world);
    if (a->host.films) ohb_cinema_begin(&a->cinema, a->now, OHB_ARRIVES);
    fly_on(a);
}
/* ---- saved games */
static void tells_him(App *a, const char *text, int seconds) { SDL_strlcpy(a->now->scene->shown, text, sizeof a->now->scene->shown), a->now->scene->shown_for = seconds << 16; }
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
    OhbSaved s = { .difficulty = a->flying ? a->now->scene->difficulty : a->host.difficulty, .armed = arms != NULL };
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
    tells_him(a, save(a, name, a->level, a->armed ? &a->arms : NULL, a->now) ? "Game saved" : "The game could not be saved", 3);
}
static void after_films(App *a);
static void load(App *a, int i) {
    size_t size = 0;
    if (i < 0 || i >= a->host.saves.saves) return;
    const OhbSaved s = a->host.saves.save[i];
    void *kept = ohb_saves_flight(&a->host.saves, i, &size);
    const int flies = kept && app_take_off(a, s.level, s.armed ? &s.arms : NULL, kept, size);
    SDL_free(kept);
    if (!flies && !app_take_off(a, s.level, s.armed ? &s.arms : NULL, NULL, 0)) { open_menu(a, OHB_MENU_TITLE); return; }
    a->host.difficulty = s.difficulty;
    if (flies) { ohb_audio_level(a->audio, a->now->world), fly_on(a); return; }
    a->then = THEN_FLY, after_films(a);
    if (s.flight) tells_him(a, "That flight cannot go on: the mission begins again", 8);
}

static void film(App *a, const char *name) { if (a->host.films) ohb_films_add(&a->films, name); }
/* The films before a mission (0x4834C0, 0x4813E0): the campaign's beginning, the way to this world, and what is to be done there. */
static void set_out(App *a, int begins) {
    static const char *const opening[] = { "mslogo.smk", "tri.smk", "hell.smk", "intro.smk" };
    const OhbLevelFile *l = &a->now->world->file;
    for (size_t i = 0; begins && i < SDL_arraysize(opening); i++) film(a, opening[i]);
    film(a, l->film[2]), film(a, l->film[0]), film(a, l->film[3]), film(a, l->briefing_film);
    a->then = THEN_FLY;
    if (films(a)) fly_on(a); else after_films(a);
}
/* And those after one (0x482468, 0x4824DC, 0x45BAD0, 0x49A490). */
static void come_back(App *a, OhbEnd end) {
    static const char *const ours[] = { "eyrdie.smk", "iowahdie.smk", "kreshdie.smk" };   /* where one sees what became of the others, and not of him */
    const OhbLevelFile *l = &a->now->world->file;
    const int next = a->host.mission + 1;
    if ((end == OHB_HAS_WON || end == OHB_HAS_EJECTED) && next > 0 && next < OHB_LEVELS)   /* he goes on from here another day, if he likes */
        save(a, OHB_AUTOMATIC, a->host.campaign.level[next].level, &a->now->scene->battle.arms, NULL);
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
    a->now->view = (OhbViewFrom)a->host.view;
    fly_on(a);
}
/* The flight is over; from a jump zone he leaves for space first. */
static void flight_over(App *a, OhbEnd end) {
    ohb_input_fly(&a->input, 0);
    a->late = 0;
    if (end != OHB_HAS_WON || !a->now->scene->battle.won || !a->host.films || !ohb_cinema_begin(&a->cinema, a->now, OHB_LEAVES)) come_back(a, end);
}
static void do_as_chosen(App *a) {
    int index = -1;
    const char *name = NULL;
    const OhbDo what = ohb_menu_take(&a->menu, &index, &name);
    switch (what) {
    case OHB_DO_RESUME: fly_on(a); break;
    case OHB_DO_NEW:
        if (index >= 0 && index < OHB_LEVELS && app_take_off(a, a->host.campaign.level[index].level, NULL, NULL, 0)) {
            app_picture(a, 1.0f, 960, 540), save(a, OHB_AUTOMATIC, a->level, NULL, NULL);
            set_out(a, !index);
        }
        else open_menu(a, OHB_MENU_TITLE);
        break;
    case OHB_DO_RETRY: case OHB_DO_NEXT: {               /* again with what a new pilot has, as in 1996; and on with what is left */
        const int next = a->host.mission + (what == OHB_DO_NEXT);
        const OhbBattle *b = &a->now->scene->battle;
        const int32_t parts = b->goal[b->now].aim == OHB_DESTROY_ONE ? b->arms.parts : 0;   /* the super weapon's stay then (0x426F60) */
        if (a->host.mission >= 0 && next < OHB_LEVELS && app_take_off(a, a->host.campaign.level[next].level, what == OHB_DO_NEXT ? &b->arms : NULL, NULL, 0)) {
            if (what == OHB_DO_NEXT) set_out(a, 0);
            else a->now->scene->battle.arms.parts = parts, a->then = THEN_FLY, after_films(a);   /* he has seen them */
        }
        else app_land(a), open_menu(a, OHB_MENU_TITLE);
        break;
    }
    case OHB_DO_SAVE: save_flight(a, name), fly_on(a); break;
    case OHB_DO_LOAD: load(a, index); break;
    case OHB_DO_LEAVE: app_land(a), open_menu(a, OHB_MENU_TITLE); break;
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
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat || a->now->scene->battle.arms.hull <= 0) return;
    if (e->key.scancode == SDL_SCANCODE_F5 || (e->key.scancode == SDL_SCANCODE_S && e->key.mod & SDL_KMOD_CTRL)) save_flight(a, OHB_QUICK), a->last = 0;
    if (e->key.scancode == SDL_SCANCODE_F9) load(a, ohb_saves_named(&a->host.saves, OHB_QUICK));
}

static int open_draw(App *a) {
    if (a->seen) SDL_DestroyTexture(a->seen), a->seen = NULL;
    ohb_draw_close(a->draw);
    a->draw = ohb_draw_open(a->card, &a->host.draw);
    if (!a->draw) { SDL_Log("The graphics card cannot: %s", SDL_GetError()); return 0; }
    return !a->flying || ohb_draw_level(a->draw, a->now->world);
}
static int settings_changed(App *a) {
    a->host.changed = 0;
    full_screen(a);
    SDL_SetRenderVSync(a->renderer, a->host.sync ? 1 : 0);
    return ohb_draw_options(a->draw, &a->host.draw, a->flying ? a->now->world : NULL) || open_draw(a);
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
static void show(App *a, float part) {
    int w = 0, h = 0;
    SDL_Texture *t = NULL;
    SDL_GetRenderOutputSize(a->renderer, &w, &h);
    if (w < 1 || h < 1) { SDL_Delay(20); return; }       /* the window is put away */
    const int film = films(a), looks = looks_on(a), menu = ohb_menu_is_open(&a->menu);
    if (a->flying && !film) {
        SDL_GPUTexture *p = app_picture(a, part, w, h);
        const OhbFrame ear = app_eye(a, part);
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
            const OhbDisplay d = app_display(a, part, (float)w, (float)h);
            if (a->host.instruments != OHB_NO_INSTRUMENTS) ohb_display_draw(&d, c);
            if (a->now->scene->battle.arms.hull > 0 && a->host.crosshair && !a->now->look) app_crosshair(c, &a->input, SDL_GetWindowPixelDensity(a->window), app_in_cockpit(a) ? OHB_COCKPIT_RISE : 0);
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
        if (a->args.level && app_take_off(a, a->args.level, NULL, NULL, 0)) a->then = THEN_FLY;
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
                if (ohb_cinema_step(&a->cinema, a->now, STEP) && is == OHB_LEAVES) ohb_audio_step(a->audio, a->now);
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
                const OhbTriggers t = app_triggers(held, pressed, (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);
                a->now->look = app_looks(held);
                const OhbEnd end = app_step(a, &c, &t);
                if (end == OHB_FLIES_ON) continue;
                flight_over(a, end);
                break;
            }
            #define ASKED(control) (asked >> (control) & 1)
            if (ASKED(OHB_NAV_COMPUTER)) {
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
        a->last = now;
        show(a, (float)(a->late * STEPS));
        if (!a->host.sync) SDL_DelayNS(500000);
    }
    return 0;
}

int main(int argc, char **argv) {
    static App a;
    a.map_cells = 64, a.now = &a.flight;
    a.args = (Args){ .w = 1280, .h = 720, .tall = 1.0f, .view = -1, .difficulty = -1 };
    if (!app_options(&a.args, argc, argv)) return 2;
    const int window = !a.args.shot && a.args.run <= 0.0f && !(a.args.film && a.args.wav);
    if (!SDL_Init(SDL_INIT_VIDEO | (window ? SDL_INIT_GAMEPAD : 0))) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    int failed = 1;
    if (!app_find_game(&a)) {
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
    else if (open_draw(&a)) failed = window ? with_window(&a) : app_without_window(&a);
    ohb_films_end(&a.films);
    ohb_audio_close(a.audio);
    if (a.seen) SDL_DestroyTexture(a.seen);
    ohb_draw_close(a.draw);
    ui_sdl_close();
    SDL_DestroyRenderer(a.renderer);
    ohb_input_end(&a.input);
    SDL_DestroyWindow(a.window);
    if (a.card) SDL_DestroyGPUDevice(a.card);
    app_land(&a);
    ohb_host_end(&a.host);
    ohb_pod_close(&a.game), ohb_pod_close(&a.startup);
    SDL_Quit();
    return failed;
}
