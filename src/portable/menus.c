/*
 * menus.c - see menus.h. The menus themselves are src/engine/ui/menu.c: here
 * is what the window's keys, mouse and controller are to them, what they read
 * from the game's memory and files, and how a choice is carried out by the
 * game's own functions.
 *
 * They open in three places, all of them the game's thread (src/replace's
 * menu hooks):
 *
 *   the title        over the title's loop, which goes on below. A choice is
 *                    noted where that loop looks for one ([app + 0x128])
 *   a flight         between two frames. The game stands still in that hook
 *                    until the menu closes, its clock and its sound with it
 *   a lost ship      in the place of "Retry Mission (Y/N)"
 *
 * F10's settings open everywhere else as well, over whatever goes on: a film,
 * a briefing, a flight against others.
 */
#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "win32hle.h"
#include "campaign.h"
#include "emblem.h"
#include "menu.h"
#include "menu_hooks.h"
#include "menus.h"
#include "pad.h"
#include "settings.h"
#include "ui_sdl.h"

#define APP          0x005042D0u                         /* the application object */
#define APP_FRAME    0x1Cu                               /* its window's object, whose handle is at the same place in it */
#define APP_IDLE     0xC0u                               /* how long nothing was touched, for the demo */
#define APP_DOCUMENT 0xF4u                               /* its saved game's: the file's path is at + 0x50 */
#define APP_COMMAND  0x128u                              /* what the title's loop is to do (0x454B40) */
#define FOLDER       0x00579AC0u                         /* where the game is, as it calls it */
#define LOAD_PATH    0x00579888u
#define SAVE_PATH    0x005799B8u
#define SAVE_NOW     0x005B36FCu                         /* 0x63 in flight: the frame saves, or loads */
#define LOAD_NOW     0x005B36FDu
#define ENDING       0x00512634u                         /* the program is about to end */
#define IN_DEMO      0x00512630u
#define WITH_OTHERS  0x005B3340u                         /* multiplayer */
#define HULL         0x005B39ECu
#define LEVEL        0x00611C18u                         /* the mission, from 0 */
#define DEMO_ON_IDLE 0x00512654u
#define OBJECTIVES   0x00625140u                         /* 0x100 bytes each */
#define OBJECTIVE_COUNT 0x006283ACu
#define OBJECTIVE    0x006283BCu
enum { START_DEMO = 0x2710, START_NEW, START_MULTIPLAYER, START_SAVED };
enum { IDLE_MS = 60000 };                                /* a minute, as the game's own [app + 0xC8] */
enum { SCAN_CTRL = 0x1D };                               /* a player may fly with it: no Ctrl+S then */

static int g_on, g_broken;                               /* broken: they cannot be drawn */
static OhbMenu g_menu;
static OhbCampaign g_campaign;
static int g_shown;                                      /* the layer is there */
static int g_still, g_title, g_flying;                   /* a flight stands still for it; it is over the title's loop; frames come */
static uint32_t g_opened_at, g_touched_at, g_frame_at;   /* frame: a flight's last one */
enum { WANT_NOTHING, WANT_PAUSE, WANT_SAVE, WANT_LOAD, WANT_SETTINGS, WANT_QUIT };
static int g_want, g_want_frames;                        /* of a flight, once it has drawn a whole frame since */
static uint32_t g_want_at;
static int g_quit;                                       /* the window is closed: the game must hear of it */
static int g_end;                                        /* the player quits: the title, once there, ends the program (1), and has (2) */
static uint8_t g_ours[SDL_SCANCODE_COUNT];               /* keys pressed for a menu are not the game's till they are let go */
static int g_ctrl;                                       /* held, as the events tell it: SDL's own state is ahead of them */
/* Nothing but black, between a menu and what comes of it: till the game
 * draws something; or begins a film or a mission first, as it draws its old
 * title once more before those; or till the title's menu is back. */
enum { CURTAIN_UP, TILL_PICTURE, TILL_BEGUN, TILL_TITLE };
static int g_curtain;
static uint32_t g_curtain_at;
static int g_first = -1;                                 /* the mission a new game begins with */
static char g_next[64];                                  /* a save to go on with at the title */

/* ---- the saved games: data\*.hel ---- */
typedef struct { char file[64]; int level; SDL_Time when; } Save;
static Save g_save[OHB_MENU_ROWS];
static int g_saves;

static int newest_first(const void *a, const void *b) {
    const Save *x = a, *y = b;
    return x->when < y->when ? 1 : x->when > y->when ? -1 : strcmp(x->file, y->file);
}
static void saves_look(void) {
    char folder[PATH_MAX], path[PATH_MAX + 80];
    int n = 0;
    g_saves = 0;
    if (!hle_host_path("C:\\data", folder, sizeof folder)) return;
    char **found = SDL_GlobDirectory(folder, "*.hel", SDL_GLOB_CASEINSENSITIVE, &n);
    for (int i = 0; found && i < n && g_saves < OHB_MENU_ROWS; i++) {
        Save *s = &g_save[g_saves];
        SDL_PathInfo info;
        uint8_t head[0x70];
        int plain = strlen(found[i]) < sizeof s->file;
        for (const char *c = found[i]; *c; c++) plain &= *c >= ' ' && *c <= '~';
        snprintf(path, sizeof path, "%s/%s", folder, found[i]);
        FILE *f = plain && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE ? fopen(path, "rb") : NULL;
        if (!f) continue;
        if (fread(head, 1, sizeof head, f) == sizeof head && !memcmp(head + 0x28, "hellbender", 11)) {
            snprintf(s->file, sizeof s->file, "%s", found[i]);
            memcpy(&s->level, head + 0x64, 4);
            s->when = info.modify_time;
            g_saves++;
        }
        fclose(f);
    }
    SDL_free(found);
    qsort(g_save, (size_t)g_saves, sizeof *g_save, newest_first);
}
static void when_text(SDL_Time when, char *out, size_t size) {
    static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September",
                                          "October", "November", "December" };
    SDL_DateTime d, now;
    SDL_Time t;
    out[0] = 0;
    if (!SDL_GetCurrentTime(&t) || !SDL_TimeToDateTime(t, &now, true) || !SDL_TimeToDateTime(when, &d, true)) return;
    int days = d.year == now.year ? SDL_GetDayOfYear(now.year, now.month, now.day) - SDL_GetDayOfYear(d.year, d.month, d.day) : 99;
    if (days == 0 || days == 1) snprintf(out, size, "%s, %02d:%02d", days ? "yesterday" : "today", d.hour, d.minute);
    else if (d.year == now.year) snprintf(out, size, "%d %s, %02d:%02d", d.day, months[(d.month + 11) % 12], d.hour, d.minute);
    else snprintf(out, size, "%d %s %d", d.day, months[(d.month + 11) % 12], d.year);
}
static void stem(const char *file, char *out, size_t size) {   /* without ".hel" */
    size_t n = strlen(file);
    snprintf(out, size, "%.*s", (int)(n > 4 ? n - 4 : n), file);
}
/* A save's path as the game writes it: "%s\data" and the name. */
static int save_path(const char *file, char *out, size_t size) {
    const char *folder = (const char *)hle_ptr(FOLDER);
    size_t n = strlen(folder);
    while (n && (folder[n - 1] == '\\' || folder[n - 1] == '/')) n--;
    return snprintf(out, size, "%.*s\\data\\%s", (int)n, folder, file) < (int)size;
}
static void put_path(uint32_t at, const char *path) {    /* there and in the document, as the game's own commands do */
    strcpy((char *)hle_ptr(at), path);
    strcpy((char *)hle_ptr(MEM32(MEM32(APP) + APP_DOCUMENT) + 0x50u), path);
}

/* ---- what the menus ask (OhbMenuHost) ---- */
static const char *h_page(void *ctx, int page) { (void)ctx; return settings_page(page); }
static int  h_setting(void *ctx, int page, int index, OhbSetting *out) { (void)ctx; return settings_get(page, index, out); }
static void h_set(void *ctx, int id, int v) { (void)ctx; settings_set(id, v); }
static void h_bind(void *ctx, int id, int key, int button) { (void)ctx; settings_bind(id, key, button); }
static int  h_difficulty(void *ctx, int set, const char **shown) { (void)ctx; return settings_difficulty(set, shown); }
static int h_mission(void *ctx, int index, OhbMission *out) {
    (void)ctx;
    if (index < 0 || index >= OHB_LEVELS) return 0;
    const OhbLevel *l = &g_campaign.level[index];
    const OhbPlace *p = &g_campaign.place[l->place];
    snprintf(out->planet, sizeof out->planet, "%s", p->planet);
    snprintf(out->name, sizeof out->name, "%s", p->name);
    out->part = l->part, out->parts = l->parts, out->briefing = p->briefing;
    return 1;
}
static int h_now(void *ctx) { (void)ctx; return g_title ? -1 : (int)MEM32(LEVEL); }
static int h_save(void *ctx, int index, OhbSave *out) {
    OhbMission m;
    if (index < 0 || index >= g_saves) return 0;
    stem(g_save[index].file, out->name, sizeof out->name);
    out->place[0] = 0;
    if (h_mission(ctx, g_save[index].level, &m))
        snprintf(out->place, sizeof out->place, m.parts > 1 ? "%s, mission %d of %d" : "%s", m.planet, m.part, m.parts);
    when_text(g_save[index].when, out->when, sizeof out->when);
    return 1;
}
/* A flight's objectives are in parts, a "Sync Point" (7) between each and the
 * next: what is to be done now is the first part that is not done yet. The
 * start (6), the end (9) and the player's own beacons (11) are none. */
static int h_objective(void *ctx, int index, OhbObjective *out) {
    int count = (int)MEM32(OBJECTIVE_COUNT), from = 0, open = 0;
    (void)ctx;
    if (count < 0 || count > 48) return 0;
    for (int i = 0; i < count && !open; i++) {
        uint32_t at = OBJECTIVES + 0x100u * (uint32_t)i, kind = MEM32(at + 0xCu);
        if (kind == 7 && i + 1 < count && MEM32(at + 0x10Cu) != 9) from = i + 1;
        else open = kind != 6 && kind != 7 && kind != 9 && kind != 11 && !MEM32(at + 0x68u);
    }
    for (int i = from; i < count; i++) {
        uint32_t at = OBJECTIVES + 0x100u * (uint32_t)i, kind = MEM32(at + 0xCu);
        if (kind == 7) break;
        if (kind == 6 || kind == 9 || kind == 11 || index--) continue;
        snprintf(out->text, sizeof out->text, "%.80s", (const char *)hle_ptr(at + 0x10u));
        out->done = MEM32(at + 0x68u) != 0, out->current = i == (int)MEM32(OBJECTIVE);
        return 1;
    }
    return 0;
}
static void h_suggest(void *ctx, char *name, size_t size) {   /* "kresh 2", then "kresh 2 b" */
    OhbMission m;
    char base[48], file[64];
    int now = h_now(ctx);
    snprintf(base, sizeof base, "saved");
    if (h_mission(ctx, now, &m)) {
        for (char *c = m.planet; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);
        snprintf(base, sizeof base, m.parts > 1 ? "%.40s %d" : "%.40s", m.planet, m.part);
    }
    for (int k = 0; k < 26; k++) {
        if (k) snprintf(name, size, "%s %c", base, 'a' + k);
        else snprintf(name, size, "%s", base);
        snprintf(file, sizeof file, "%s.hel", name);
        int there = 0;
        for (int i = 0; i < g_saves; i++) there |= !SDL_strcasecmp(g_save[i].file, file);
        if (!there) return;
    }
}
static const OhbMenuHost g_host = { NULL, "OpenHellbender", h_page, h_setting, h_save, h_mission, h_objective, h_now, h_set, h_bind,
                                    h_suggest, h_difficulty };

/* ---- the layer over the window ---- */
static int alone(void) {                                 /* a flight that may stand still */
    return g_flying && hle_ticks_ms() - g_frame_at < 400 && !MEM32(IN_DEMO) && !MEM32(WITH_OTHERS) && (int32_t)MEM32(HULL) > 0;
}
int menus_open(void) { return g_on && ohb_menu_is_open(&g_menu); }
static int on_pointer(void) { return menus_open() && ohb_menu_pointer(&g_menu); }

/* A choice is made that ends what is seen, and the game has yet to come to it. */
static int leaving(void) {
    OhbDo d = g_menu.todo;
    return g_title || (g_still && (d == OHB_DO_LOAD || d == OHB_DO_LEAVE || d == OHB_DO_RETRY || d == OHB_DO_QUIT));
}
static void on_draw(SDL_Renderer *r, SDL_Texture *picture, const SDL_Rect *at, int w, int h) {
    if (hle_ui_paint_has_dialog()) return;               /* the game asks something: a message, multiplayer's windows */
    if (!ohb_menu_is_open(&g_menu)) {
        if (!g_curtain && !leaving()) return;
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, NULL);
        return;
    }
    const OhbCanvas *c = ui_sdl_begin(r, w, h);
    if (!c) { g_broken = 1; return; }
    if (picture && at && g_menu.kind != OHB_MENU_TITLE) {
        SDL_FRect where = { (float)at->x, (float)at->y, (float)at->w, (float)at->h };
        float amount = (float)(hle_ticks_ms() - g_opened_at) / 140.0f;
        ui_sdl_backdrop(picture, &where, amount < 1 ? amount : 1);
    }
    ohb_menu_draw(&g_menu, c, (double)SDL_GetTicksNS() / 1e9);
    ui_sdl_end();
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
static void key_down(const SDL_KeyboardEvent *k) {
    int key = menu_key(k->scancode, k->mod);
    if (ohb_menu_binding(&g_menu)) {
        int scan = hle_screen_scan_code(k->scancode);
        if (k->repeat) return;
        if (key == OHB_KEY_BACK) ohb_menu_key(&g_menu, OHB_KEY_BACK, OHB_WITH_KEYS);
        else if (settings_key_usable(scan)) ohb_menu_bind(&g_menu, scan, -1);
        return;
    }
    if (k->scancode == SDL_SCANCODE_F4) {                /* as in flight, where it is the game's own key for this */
        int full;
        hle_screen_settings(NULL, &full);
        if (!k->repeat) hle_screen_fullscreen(!full);
        return;
    }
    if (k->scancode == SDL_SCANCODE_F10) {
        if (k->repeat) return;
        if (g_menu.kind == OHB_MENU_SETTINGS) ohb_menu_key(&g_menu, OHB_KEY_LEAVE, OHB_WITH_KEYS);
        else if (ohb_menu_page(&g_menu) < 0) ohb_menu_go(&g_menu, OHB_DO_NOTHING);
        return;
    }
    if (!ohb_menu_typing(&g_menu) && g_menu.kind != OHB_MENU_SETTINGS) {   /* the game's own keys for these */
        int ctrl = (k->mod & SDL_KMOD_CTRL) != 0;
        if (g_title && k->scancode == SDL_SCANCODE_F2) { ohb_menu_go(&g_menu, OHB_DO_NEW); return; }
        if (ctrl && k->scancode == SDL_SCANCODE_R) { ohb_menu_go(&g_menu, OHB_DO_LOAD); return; }
        if (ctrl && k->scancode == SDL_SCANCODE_S && g_menu.kind == OHB_MENU_PAUSE) { ohb_menu_go(&g_menu, OHB_DO_SAVE); return; }
    }
    if (key < 0 || (k->repeat && (key == OHB_KEY_CHOOSE || key == OHB_KEY_BACK))) return;
    if (ohb_menu_typing(&g_menu) && key == OHB_KEY_CHOOSE && k->scancode == SDL_SCANCODE_SPACE) return;   /* a letter of the name */
    ohb_menu_key(&g_menu, (OhbKey)key, OHB_WITH_KEYS);
}
/* And not the window under it, which SDL tells the same way: full screen, say. */
static int mouse_moved(void) {
    static float was_x, was_y;
    float x, y;
    SDL_GetGlobalMouseState(&x, &y);
    int moved = x != was_x || y != was_y;
    was_x = x, was_y = y;
    return moved;
}
static void note_ctrl(int s, int down) { if (s == SDL_SCANCODE_LCTRL || s == SDL_SCANCODE_RCTRL) g_ctrl = down; }
/* The window's events, before the game's: what is taken here never reaches it. */
static int on_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_QUIT) {
        if (g_still) { ohb_menu_go(&g_menu, OHB_DO_QUIT); return 1; }
        g_quit = 1;
        return 0;
    }
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) note_ctrl(e->key.scancode, e->type == SDL_EVENT_KEY_DOWN);
    if (e->type == SDL_EVENT_KEY_UP && g_ours[e->key.scancode]) { g_ours[e->key.scancode] = 0; return 1; }
    if (!ohb_menu_is_open(&g_menu) || hle_ui_paint_has_dialog()) return 0;
    SDL_Window *win = hle_screen_sdl_window();
    float scale = win ? SDL_GetWindowPixelDensity(win) : 1;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (e->key.scancode == SDL_SCANCODE_F11 || e->key.scancode == SDL_SCANCODE_F12 ||
            (e->key.scancode == SDL_SCANCODE_RETURN && (e->key.mod & SDL_KMOD_ALT))) return 0;   /* the window's (screen.c) */
        g_ours[e->key.scancode] = 1;
        key_down(&e->key);
        break;
    case SDL_EVENT_TEXT_INPUT:        ohb_menu_type(&g_menu, e->text.text); break;
    case SDL_EVENT_MOUSE_MOTION:
        if (!mouse_moved()) return 1;
        if (e->motion.state & SDL_BUTTON_LMASK) ohb_menu_drag(&g_menu, e->motion.x * scale, e->motion.y * scale);
        else ohb_menu_mouse(&g_menu, e->motion.x * scale, e->motion.y * scale);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT) ohb_menu_press(&g_menu, e->button.x * scale, e->button.y * scale);
        if (e->button.button == SDL_BUTTON_RIGHT) ohb_menu_key(&g_menu, OHB_KEY_BACK, OHB_WITH_KEYS);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:   ohb_menu_release(&g_menu); return 0;   /* one pressed in flight is let go there too */
    case SDL_EVENT_MOUSE_WHEEL:       ohb_menu_wheel(&g_menu, e->wheel.y); break;
    default: return 0;                                   /* the window's own: its size, its place, a key let go */
    }
    g_touched_at = hle_ticks_ms();
    return 1;
}
static const hle_screen_layer_t k_layer = { on_event, on_draw, on_pointer };

static void layer(int on) {
    if (on != g_shown) hle_screen_layer(on ? &k_layer : NULL);
    g_shown = on;
}
static void curtain(int till) {
    g_curtain = till, g_curtain_at = hle_ticks_ms();
    layer(1);
}
void menus_picture(void) { if (g_curtain == TILL_PICTURE) g_curtain = CURTAIN_UP; }
void menus_begun(void)   { if (g_curtain) g_curtain = TILL_PICTURE; }

static void want(int what) { g_want = what, g_want_frames = 0, g_want_at = hle_ticks_ms(); }

static void open_menu(OhbMenuKind kind) {
    saves_look();
    ohb_menu_open(&g_menu, &g_host, kind);
    g_curtain = CURTAIN_UP, g_quit = 0;
    g_opened_at = g_touched_at = hle_ticks_ms();
    (void)mouse_moved();                                 /* from where it is now */
    layer(1);
}

/* ---- the controller ---- */
static void pad_in_menu(void) {
    static uint32_t was = ~0u, again;
    static int way_was = -1;
    uint32_t held, now = hle_ticks_ms();
    float x, y;
    if (!menus_open() || hle_ui_paint_has_dialog()) { was = ~0u, way_was = -1; return; }   /* what is held as it opens is not for it */
    if (!pad_look(&held, &x, &y)) { was = 0; return; }
    uint32_t pressed = held & ~was;
    OhbWith with = (OhbWith)(OHB_WITH_PAD + pad_kind());
    was = held;
    if (pressed) g_touched_at = now;
#define PRESSED(b) (pressed >> (b) & 1)
#define HELD(b) (held >> (b) & 1)
    if (ohb_menu_binding(&g_menu)) {
        for (int b = 0; b < PAD_BUTTONS && ohb_menu_binding(&g_menu); b++) if (PRESSED(b)) ohb_menu_bind(&g_menu, 0, b);
        if (PRESSED(PAD_START)) ohb_menu_key(&g_menu, OHB_KEY_BACK, with);
        return;
    }
    static const struct { int button; OhbKey key; } does[] = {
        { PAD_A, OHB_KEY_CHOOSE }, { PAD_B, OHB_KEY_BACK }, { PAD_X, OHB_KEY_ERASE }, { PAD_LB, OHB_KEY_TAB_BACK }, { PAD_RB, OHB_KEY_TAB },
        { PAD_START, OHB_KEY_LEAVE } };
    for (unsigned i = 0; i < sizeof does / sizeof *does; i++) if (PRESSED(does[i].button)) ohb_menu_key(&g_menu, does[i].key, with);
    int way = HELD(PAD_UP) || y > 0.6f ? OHB_KEY_UP : HELD(PAD_DOWN) || y < -0.6f ? OHB_KEY_DOWN
            : HELD(PAD_LEFT) || x < -0.6f ? OHB_KEY_LEFT : HELD(PAD_RIGHT) || x > 0.6f ? OHB_KEY_RIGHT : -1;
    if (way >= 0 && (way != way_was || (int32_t)(now - again) >= 0)) {
        again = now + (way != way_was ? 380 : 85);
        ohb_menu_key(&g_menu, (OhbKey)way, with);
        g_touched_at = now;
    }
    way_was = way;
}

/* ---- in flight ---- */
/* No text can be written: the game's own windows, then. */
static void give_up(void) {
    ohb_menu_close(&g_menu);
    layer(0);
    g_on = g_title = 0;
    ohb_menu_hooks = (ohb_menu_hooks_t){ .still = ohb_menu_hooks.still };
}
static void rest(void) {                                 /* the game's loops never do */
    hle_block_begin();
    SDL_Delay(4);
    hle_block_end();
}
/* The game waits here, on its own thread, till the menu closes. */
static OhbDo stand_still(OhbMenuKind kind, int want, int *index, const char **name) {
    uint32_t from = hle_ticks_ms();
    if (!menus_open()) open_menu(kind);                       /* F10's may be there already, from a briefing */
    if (want >= WANT_SAVE && want != WANT_SETTINGS) ohb_menu_go(&g_menu, want == WANT_SAVE ? OHB_DO_SAVE : want == WANT_LOAD ? OHB_DO_LOAD : OHB_DO_QUIT);
    g_still = 1;
    while (menus_open() && !g_quit && !g_broken && !MEM32(ENDING)) {
        if (kind != OHB_MENU_LOST) hle_sound_hold(ohb_menu_page(&g_menu) != PAGE_SOUND);   /* there one hears what one sets */
        settings_work(0);
        hle_screen_pump();
        rest();
    }
    ohb_menu_close(&g_menu);
    g_still = 0;
    settings_work(1);
    hle_sound_hold(0);
    ohb_menu_hooks.still += (uint32_t)((uint64_t)(hle_ticks_ms() - from) * OHB_CLOCK_SECOND / 1000u);
    layer(0);
    if (g_broken) give_up();
    return ohb_menu_take(&g_menu, index, name);
}
static int on_frame(void) {
    int index = -1, wanted = WANT_NOTHING;
    const char *name = "";
    char file[64], path[256], folder[PATH_MAX];
    g_title = 0, g_flying = 1;
    g_frame_at = hle_ticks_ms();
    if (g_end) return 1;
    /* Not on the frame that is just over: what came with the key may have made
     * the game paint its window anew, with a picture it had only begun. */
    if (g_want && g_want_frames++) {
        if (g_frame_at - g_want_at < 1000) wanted = g_want;   /* or it was of a flight that is over */
        g_want = WANT_NOTHING;
    }
    if (!alone()) {                                      /* a demo, others: it does not stop for a menu */
        if (!menus_open()) settings_work(1);
        return 0;
    }
    if (!wanted && !menus_open()) { settings_work(1); return 0; }
    switch (stand_still(wanted == WANT_SETTINGS ? OHB_MENU_SETTINGS : OHB_MENU_PAUSE, wanted, &index, &name)) {
    case OHB_DO_SAVE:
        if (index >= 0) snprintf(file, sizeof file, "%s", g_save[index].file);
        else snprintf(file, sizeof file, "%s.hel", name);
        if (!save_path(file, path, sizeof path)) return 0;
        if (!hle_host_path("C:\\data", folder, sizeof folder) && folder[0]) mkdir(folder, 0755), hle_path_changed();
        put_path(SAVE_PATH, path);
        MEM8(SAVE_NOW) = 0x63;                           /* the frame that comes takes it up */
        fprintf(stderr, "[menu] save %s\n", path);
        return 0;
    case OHB_DO_LOAD:
        if (index < 0 || index >= g_saves || !save_path(g_save[index].file, path, sizeof path)) return 0;
        put_path(LOAD_PATH, path);
        MEM8(LOAD_NOW) = 0x63;
        fprintf(stderr, "[menu] load %s\n", path);
        curtain(TILL_PICTURE);
        return 0;
    case OHB_DO_QUIT:
        g_end = 1;
        /* fall through */
    case OHB_DO_LEAVE:
        fprintf(stderr, "[menu] %s\n", g_end ? "quit" : "leave the mission");
        curtain(TILL_TITLE);
        return 1;
    default:
        return 0;
    }
}
static int on_lost(void) {
    int index = -1;
    OhbDo what = stand_still(OHB_MENU_LOST, WANT_NOTHING, &index, NULL);
    if (what == OHB_DO_LOAD && index >= 0 && index < g_saves) snprintf(g_next, sizeof g_next, "%s", g_save[index].file);
    if (what == OHB_DO_QUIT) g_end = 1;
    curtain(what == OHB_DO_RETRY ? TILL_PICTURE : TILL_TITLE);
    return what == OHB_DO_RETRY;
}
static int on_first(void) {
    int first = g_first;
    g_first = -1;
    menus_begun();
    return first;
}
static void on_over(void) { curtain(TILL_TITLE); }

/* ---- at the title ---- */
static void on_title(uint32_t app) {
    static int started;
    int index = -1;
    char path[256];
    if (!started) started = 1, settings_started();
    if (g_broken) { give_up(); return; }
    g_flying = 0, g_want = WANT_NOTHING;
    MEM32(app + APP_IDLE) = 0;                           /* the demo's turn is counted here */
    if (g_end) {
        if (g_end == 1) g_end = 2, hle_post_message(MEM32(MEM32(app + APP_FRAME) + APP_FRAME), 0x0010u /* WM_CLOSE */, 0, 0);
        return;
    }
    if (MEM32(app + APP_COMMAND) || MEM32(ENDING)) {     /* the game's own: --start, or its window is closed */
        ohb_menu_close(&g_menu), layer(0);
        g_title = 0;
        return;
    }
    if (!g_title && menus_open()) return;                /* F10's, from before: the title's comes when it closes */
    if (!menus_open() && !g_menu.todo && !g_next[0]) g_title = 1, open_menu(OHB_MENU_TITLE);
    OhbDo what = ohb_menu_take(&g_menu, &index, NULL);
    if (what == OHB_DO_LOAD && index >= 0 && index < g_saves) snprintf(g_next, sizeof g_next, "%s", g_save[index].file);
    if (!what && !g_next[0]) {
        settings_work(ohb_menu_page(&g_menu) < 0);
        if (MEM32(DEMO_ON_IDLE) && ohb_menu_first(&g_menu) && hle_ticks_ms() - g_touched_at > IDLE_MS) what = OHB_DO_DEMO;
        else { rest(); return; }
    }
    ohb_menu_close(&g_menu);
    g_title = 0;
    settings_work(1);
    curtain(what == OHB_DO_NEW || g_next[0] ? TILL_BEGUN : TILL_PICTURE);
    if (g_next[0]) {
        if (save_path(g_next, path, sizeof path)) put_path(LOAD_PATH, path), MEM32(app + APP_COMMAND) = START_SAVED;
        fprintf(stderr, "[menu] go on from %s\n", g_next);
        g_next[0] = 0;
        return;
    }
    switch (what) {
    case OHB_DO_NEW:
        g_first = index;
        MEM32(app + APP_COMMAND) = START_NEW;
        fprintf(stderr, "[menu] a new game, from mission %d\n", index + 1);
        break;
    case OHB_DO_MULTIPLAYER: MEM32(app + APP_COMMAND) = START_MULTIPLAYER; break;
    case OHB_DO_DEMO:        MEM32(app + APP_COMMAND) = START_DEMO; break;
    case OHB_DO_QUIT:        g_end = 1; break;
    default: break;
    }
}

/* ---- main.c's side ---- */
void menus_use(int on) { g_on = on; }
int  menus_on(void) { return g_on; }

static int pod(OhbPod *p, const char *name) {
    static const char *const folders[] = { "C:\\SYSTEM\\", "C:\\" };
    char guest[64], host[PATH_MAX];
    for (int i = 0; i < 2; i++) {
        snprintf(guest, sizeof guest, "%s%s", folders[i], name);
        if (hle_host_path(guest, host, sizeof host) && ohb_pod_open(p, host)) return 1;
    }
    return 0;
}
void menus_start(void) {
    OhbPod p;
    if (!g_on) return;
    ohb_menu_hooks.title = on_title, ohb_menu_hooks.frame = on_frame, ohb_menu_hooks.first = on_first;
    ohb_menu_hooks.over = on_over, ohb_menu_hooks.lost = on_lost;
    int have = pod(&p, "GAME.POD");
    ohb_campaign_load(&g_campaign, have ? &p : NULL);
    if (have) ohb_pod_close(&p);
    if (pod(&p, "STARTUP.POD")) {                        /* the game's emblem, at the three sizes windows need */
        size_t n;
        int w, h, cw, ch;
        uint8_t *file = ohb_pod_read(&p, "ui/splash.bmp", &n);
        uint32_t *all = file ? ohb_bmp(file, n, &w, &h) : NULL, *e = all ? ohb_cut_out(all, w, h, &cw, &ch) : NULL;
        for (int k = 0; e && k < 3; k++) {
            ui_sdl_picture(OHB_PICTURE_EMBLEM, e, cw << k, ch << k);
            uint32_t *next = k < 2 ? ohb_double(e, cw << k, ch << k) : NULL;
            free(e), e = next;
        }
        free(all), free(file);
        ohb_pod_close(&p);
    }
    curtain(TILL_TITLE);
}

int menus_pause(void) {
    if (!g_on || !alone()) return 0;
    if (!g_want) want(WANT_PAUSE);
    return 1;
}
/* The window is closed: a flight asks in the menus and not in a dialog of the
 * game's; a demo is just over. */
int menus_closing(void) {
    if (!g_on || g_end) return 0;
    if (alone()) { want(WANT_QUIT); return 1; }
    if (!g_flying || !MEM32(IN_DEMO)) return 0;
    g_end = 1;                                           /* its next frame is its last */
    curtain(TILL_TITLE);
    return 1;
}
/* A key that no menu has taken: those that open one. */
int menus_key(int s, int down) {
    int what = WANT_NOTHING;
    if (!g_on || s < 0 || s >= SDL_SCANCODE_COUNT) return 0;
    note_ctrl(s, down);
    if (g_ours[s]) { g_ours[s] = (uint8_t)down; return 1; }   /* still held from a menu */
    if (!down || menus_open()) return 0;
    if (s == SDL_SCANCODE_F10) {
        g_ours[s] = 1;
        if (alone()) want(WANT_SETTINGS);
        else if (!hle_ui_paint_has_dialog() && !g_curtain) open_menu(OHB_MENU_SETTINGS);
        return 1;
    }
    if (!alone()) return 0;
    if (s == SDL_SCANCODE_ESCAPE || s == SDL_SCANCODE_F3 || s == SDL_SCANCODE_PAUSE) what = WANT_PAUSE;
    if (g_ctrl && !settings_key_used(SCAN_CTRL) && (s == SDL_SCANCODE_S || s == SDL_SCANCODE_R)) what = s == SDL_SCANCODE_S ? WANT_SAVE : WANT_LOAD;
    if (!what) return 0;
    want(what);
    g_ours[s] = 1;
    return 1;
}
void menus_poll(void) {
    static int typing, focus;
    SDL_Window *win = hle_screen_sdl_window();
    if (!g_on || !win) return;
    int now = (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (focus && !now) menus_pause();                    /* another window: the ship does not fly on alone */
    focus = now;
    pad_in_menu();
    if (typing != ohb_menu_typing(&g_menu)) {
        typing = !typing;
        if (typing) SDL_StartTextInput(win); else SDL_StopTextInput(win);
    }
    if (g_curtain && hle_ticks_ms() - g_curtain_at > 6000) g_curtain = CURTAIN_UP;   /* the game shows whatever it has */
    if (g_still || g_title || menus_open()) return;
    g_menu.todo = OHB_DO_NOTHING;                        /* F10's settings are closed */
    if (!g_curtain) layer(0);
}
