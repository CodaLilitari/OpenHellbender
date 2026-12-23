/* settings.c - see settings.h */
#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "win32hle.h"
#include "controls.h"
#include "pad.h"
#include "settings.h"
#include "textures.h"

enum {
    /* the program's */
    FULLSCREEN = 1, VIEW, LINES, ANTIALIAS, CARD, TEXTURES, SCALE, BARS, WINDOW_SIZE, MENUS,
    MOUSE, MOUSE_LOOK, MOUSE_SPEED, MOUSE_INVERT, PAD, PAD_INVERT, HEADING, KEYS_AGAIN,
    /* the game's */
    DIFFICULTY, FILMS, BRIEFINGS, DEMO, SHADOWS, DEBRIS, SKY, HAND, TEXTURE_SIZE, QUALITY, MODE,
    EFFECTS, MUSIC, MUSIC_FROM, EVE, SPEAKERS, LEVELLING,
    KEY = 100                                            /* and which of the controls */
};
/* Where the game keeps its own. */
#define APP            0x005042D0u
#define KEYS           0x00512758u                       /* 51 scan codes, in the order of controls.h */
#define CONTROL_TYPE   0x00512578u
#define SOUND_ON       0x005125A8u
#define MUSIC_ON       0x005125A4u
#define FROM_DISC      0x005125B4u
#define MUSIC_VOLUME   0x005125BCu                       /* 65536: as loud as they are */
#define SOUND_VOLUME   0x005125C0u
#define IN_MISSION     0x005126ACu

typedef struct {
    int8_t page, kind;                                   /* page -1: only in the popup */
    uint8_t id;
    const char *label, *help, *choices;
    uint32_t at;                                         /* the game's: where it is, 0 and up in the choices' order */
} Row;
static const Row k_rows[] = {
    { PAGE_GAME, OHB_SET_CHOICE, DIFFICULTY, "Difficulty", "Easy halves what hits you. The harder, the more of them come at you at once, and the more it takes to bring them down.", "Easy|Normal|Hard|Hellbent", 0x00512628u },
    { PAGE_GAME, OHB_SET_CHOICE, FILMS, "Films", "The films before the campaign and between its worlds.", "Off|On", 0x00512650u },
    { PAGE_GAME, OHB_SET_CHOICE, BRIEFINGS, "Briefings", "What the Coalition has to say before a mission.", "Off|On", 0x0051264Cu },
    { PAGE_GAME, OHB_SET_CHOICE, DEMO, "Demo when idle", "A flight begins by itself when nobody touches the title for a minute.", "Off|On", 0x00512654u },
    { PAGE_GAME, OHB_SET_CHOICE, MENUS, "Menus", "These, or the game's own windows of 1996, from the next start on.", "New|Original", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, FULLSCREEN, "Full screen", "The whole screen, or a window. F11 does the same at any time.", "Off|On", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, VIEW, "View", "How the worlds are drawn, from the next start on.", "Original, in software|Direct3D, 4:3|Direct3D, widescreen", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, LINES, "Detail", "How many lines the view is drawn in.", "As the window has|480 lines|720 lines|1080 lines|1440 lines|2160 lines", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, ANTIALIAS, "Antialiasing", "Smooths the edges of what is drawn.", "Off|2 samples|4 samples|8 samples", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, CARD, "Drawn by", "The graphics card, or the processor if the card gives trouble.", "The processor|The graphics card", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, TEXTURES, "Textures", "The game's own, the same smoothed, or a pack from the textures folder.", NULL, 0 },
    { PAGE_PICTURE, OHB_SET_HEADING, HEADING, "In the worlds", NULL, NULL, 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, SHADOWS, "Shadows", "The shadows of ships, on the ground below them.", "None|Normal|High", 0x00512668u },
    { PAGE_PICTURE, OHB_SET_CHOICE, DEBRIS, "Debris", "How much flies about when something blows up.", "None|Normal|Hellacious", 0x005126C8u },
    { PAGE_PICTURE, OHB_SET_CHOICE, SKY, "Sky", "Clouds and stars, or a plain sky.", "Plain|Textured", 0x005125D0u },
    { PAGE_PICTURE, OHB_SET_CHOICE, HAND, "Pilot's hand", "The hand on the stick, in the cockpit.", "Hidden|Shown", 0x0051265Cu },
    { PAGE_PICTURE, OHB_SET_CHOICE, TEXTURE_SIZE, "Texture detail", "How large the game's own textures are.", "Low|High", 0x00512614u },
    { PAGE_PICTURE, OHB_SET_CHOICE, QUALITY, "Straight lines", "How often the software view corrects a texture that is seen at a slant.", "Low|Normal|High", 0x005125ECu },
    { PAGE_PICTURE, OHB_SET_CHOICE, MODE, "Picture size", "Of the software view, in the game's own screen modes.", "320 \xC3\x97 200|320 \xC3\x97 400|640 \xC3\x97 480", 0x0050D774u },
    { PAGE_PICTURE, OHB_SET_HEADING, HEADING, "In the window", NULL, NULL, 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, SCALE, "Scaling", "How a picture is made as large as the window. F12 does the same.", "Sharp|Smooth|CRT lines|Nearest|Whole multiples", 0 },
    { PAGE_PICTURE, OHB_SET_CHOICE, BARS, "Beside the picture", "What is seen where the picture does not reach.", "Black|A blur of it", 0 },
    { -1, OHB_SET_CHOICE, WINDOW_SIZE, "Resolution (next run)", NULL, "640 \xC3\x97 480|960 \xC3\x97 720|1280 \xC3\x97 960|1600 \xC3\x97 1200", 0 },
    { PAGE_SOUND, OHB_SET_LEVEL, EFFECTS, "Effects", "Engines, weapons, explosions, E.V.E.", NULL, 0 },
    { PAGE_SOUND, OHB_SET_LEVEL, MUSIC, "Music", "In flight and at the title.", NULL, 0 },
    { PAGE_SOUND, OHB_SET_CHOICE, MUSIC_FROM, "Music in flight", "The game's synthesizer, or the disc's own tracks.", "The synthesizer|The disc", FROM_DISC },
    { PAGE_SOUND, OHB_SET_CHOICE, EVE, "E.V.E.'s voice", "Her warnings and advice, spoken as well as written.", "Off|On", 0x00512658u },
    { PAGE_SOUND, OHB_SET_CHOICE, SPEAKERS, "Speakers", "The same from both, or each sound from its side.", "Mono|Stereo", 0x005125B0u },
    { PAGE_CONTROLS, OHB_SET_HEADING, HEADING, "Mouse", NULL, NULL, 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, MOUSE, "Fly with the mouse", "It steers. The left button fires, the right one takes the next weapon, and the wheel is the throttle.", "Off|On", 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, MOUSE_LOOK, "The ship turns", "Toward the pointer, the faster the farther away it is; or as the mouse moves, and stops when it stops.", "Toward the pointer|As the mouse moves", 0 },
    { PAGE_CONTROLS, OHB_SET_LEVEL, MOUSE_SPEED, "Mouse speed", "How little of a movement it takes.", NULL, 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, MOUSE_INVERT, "Mouse forward", "Where the ship's nose goes when you push the mouse away from you.", "Nose up|Nose down", 0 },
    { PAGE_CONTROLS, OHB_SET_HEADING, HEADING, "Controller", NULL, NULL, 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, PAD, "Fly with a controller", "The left stick steers and the right one rolls. What its buttons do is on the next page.", "Off|On", 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, PAD_INVERT, "Stick forward", "Where the ship's nose goes when you push the stick away from you.", "Nose down|Nose up", 0 },
    { PAGE_CONTROLS, OHB_SET_HEADING, HEADING, "Ship", NULL, NULL, 0 },
    { PAGE_CONTROLS, OHB_SET_CHOICE, LEVELLING, "Auto level", "The ship rights itself when you let go.", "Off|On", 0x005126C0u },
};
enum { ROWS = sizeof k_rows / sizeof *k_rows };

static const char *const k_views[] = { "classic", "direct3d", "wide" };
static const int k_lines[] = { 0, 480, 720, 1080, 1440, 2160 };
static const char *const k_scales[] = { "sharp", "smooth", "crt", "nearest", "integer" };
static const int k_sizes[][2] = { { 640, 480 }, { 960, 720 }, { 1280, 960 }, { 1600, 1200 } };
static const int k_speeds[] = { 25, 50, 75, 100, 125, 150, 200, 250, 300, 400 };
enum { LEVELS = 20, SPEEDS = sizeof k_speeds / sizeof *k_speeds };

/* What a change still needs of the game's own functions. */
enum { WRITE = 1, SHOW = 2, TEXTURES_AGAIN = 4, MODE_AGAIN = 8, SOUND_AGAIN = 16, STICK_AGAIN = 32 };
static int g_todo;

/* ---- the texture packs ---- */
enum { PACKS = 14 };
static char g_pack[2 + PACKS][TEXTURES_NAME] = { "game", "smooth" };
static int g_packs;
static void packs_look(void) {                           /* once a second, at the most */
    static uint64_t at;
    uint64_t now = SDL_GetTicks();
    if (at && now - at < 1000) return;
    at = now;
    g_packs = 2 + textures_packs(g_pack + 2, PACKS);
}

/* ---- the keys ---- */
enum { FREE_KEY = 0x60 };                                /* from here to 0x7F: codes no key has, for a control without one */
static uint32_t key_of(int control) { return MEM32(KEYS + 4u * (uint32_t)control); }
static void set_key(int control, uint32_t key) { MEM32(KEYS + 4u * (uint32_t)control) = key; }
static uint32_t free_key(void) {
    for (uint32_t k = FREE_KEY; k < 0x80u; k++) {
        int used = 0;
        for (int i = 0; i < OHB_CONTROLS; i++) used |= key_of(i) == k;
        if (!used) return k;
    }
    return 0;
}
int settings_key_usable(int key) {                       /* not Esc, F1 to F4, F10 to F12: menus, help, full screen */
    return key > 1 && key < FREE_KEY && !(key >= 0x3B && key <= 0x3E) && key != 0x44 && key != 0x57 && key != 0x58;
}
int settings_key_used(int key) {
    for (int i = 0; i < OHB_CONTROLS; i++) if (key_of(i) == (uint32_t)key) return 1;
    return 0;
}
/* A key by what is written on it, on the player's own keyboard. */
static void key_name(uint32_t key, char *out, size_t size) {
    static uint16_t from[128];
    out[0] = 0;
    if (!key || key >= FREE_KEY) return;
    if (!from[1])
        for (int s = SDL_SCANCODE_COUNT - 1; s > 0; s--) {
            int k = hle_screen_scan_code(s);
            if (k > 0 && k < 128) from[k] = (uint16_t)s;   /* the first there is: the arrows before the number pad */
        }
    if (!from[key]) { snprintf(out, size, "Key %u", key); return; }
    const char *name = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)from[key], SDL_KMOD_NONE, false));
    if (!name || !*name) name = SDL_GetScancodeName((SDL_Scancode)from[key]);
    snprintf(out, size, "%s", !strcmp(name, "PageUp") ? "Page Up" : !strcmp(name, "PageDown") ? "Page Down" : !strcmp(name, "Return") ? "Enter" : name);
}
static void button_names(int control, char *out, size_t size) {
    out[0] = 0;
    for (int b = 0; b < PAD_BUTTONS; b++)
        if (g_pad_does[b] == control) snprintf(out + strlen(out), size - strlen(out), "%s%s", out[0] ? ", " : "", pad_button_name(b));
}

/* ---- what a setting is now, and why it may not be changed ---- */
static int volume(uint32_t on, uint32_t at) {
    int v = (int)((MEM32(at) * (uint64_t)LEVELS + 32768u) >> 16);
    return !MEM32(on) || v < 0 ? 0 : v > LEVELS ? LEVELS : v;
}
static int value(const Row *r, int count) {
    int bars, full, v = 0;
    const char *scale = hle_screen_settings(&bars, &full);
    switch (r->id) {
    case FULLSCREEN:   return full != 0;
    case VIEW:
        if (!strcmp(g_cfg_saved.view, "auto")) return !g_direct3d ? 0 : g_wide_active ? 2 : 1;
        while (v < 2 && strcmp(g_cfg_saved.view, k_views[v])) v++;
        return v;
    case LINES:        for (v = count - 1; v >= 0 && k_lines[v] != g_cfg_saved.lines; v--) {} return v;
    case ANTIALIAS:    return g_cfg_saved.antialias >= 8 ? 3 : g_cfg_saved.antialias >= 4 ? 2 : g_cfg_saved.antialias >= 2;
    case CARD:         return g_card_on != 0;
    case TEXTURES:     for (v = count - 1; v > 0 && strcmp(g_textures ? g_textures : g_cfg.textures, g_pack[v]); v--) {} return v;
    case SCALE:        while (v < count - 1 && scale && strcmp(scale, k_scales[v])) v++; return v;
    case BARS:         return bars != 0;
    case WINDOW_SIZE:  for (v = count - 1; v >= 0 && k_sizes[v][0] != g_cfg_saved.width; v--) {} return v;
    case MENUS:        return g_cfg_saved.old_menus != 0;
    case MOUSE:        return g_mouse_on != 0;
    case MOUSE_LOOK:   return g_mouse_look != 0;
    case MOUSE_SPEED:  while (v < SPEEDS - 1 && k_speeds[v] < g_mouse_speed) v++; return v;
    case MOUSE_INVERT: return g_mouse_invert != 0;
    case PAD:          return pad_enabled();
    case PAD_INVERT:   return g_pad_invert != 0;
    case EFFECTS:      return volume(SOUND_ON, SOUND_VOLUME);
    case MUSIC:        return volume(MUSIC_ON, MUSIC_VOLUME);
    case MUSIC_FROM:   return g_cdda_on && MEM32(FROM_DISC);   /* without a disc it is the synthesizer, whatever is set */
    default:
        v = r->at ? (int)MEM32(r->at) : 0;
        return v < 0 ? 0 : v >= count ? count - 1 : v;
    }
}
static const char *why_not(int id) {
    switch (id) {
    case LINES:        return g_direct3d ? NULL : "The software view has the size below. The Direct3D views can be drawn in more lines.";
    case CARD:         return g_card ? NULL : !g_direct3d ? "The software view is the processor's work." : "There is no graphics card here that can draw it.";
    case ANTIALIAS:    return g_card_on ? NULL : "This is for a Direct3D view that the graphics card draws.";
    case TEXTURES:     return g_card_on ? NULL : "Other textures than the game's are for a Direct3D view that the graphics card draws.";
    case QUALITY:      return g_direct3d ? "This is for the software view. Direct3D is always right." : NULL;
    case MODE:         return g_direct3d ? "This is for the software view." : NULL;
    case MUSIC_FROM:   return g_cdda_on ? NULL : "The disc's tracks are not in the game's folder (the README says how to put them there).";
    case MOUSE_LOOK: case MOUSE_SPEED: case MOUSE_INVERT: return g_mouse_on ? NULL : "This is for flying with the mouse.";
    case PAD_INVERT:   return pad_enabled() ? NULL : "This is for flying with a controller.";
    default:           return NULL;
    }
}
static const char *nth(const char *choices, int i, int *n) {   /* a|b|c */
    while (i-- > 0 && choices) choices = strchr(choices, '|') ? strchr(choices, '|') + 1 : NULL;
    *n = choices ? (int)strcspn(choices, "|") : 0;
    return choices ? choices : "";
}
static void words(const Row *r, int v, char *out, size_t size) {
    int n;
    const char *s = nth(r->choices, v, &n);
    if (r->id == TEXTURES) snprintf(out, size, "%s", v == 0 ? "The game's own" : v == 1 ? "Smoothed" : g_pack[v]);
    else if (r->id == MOUSE_SPEED) snprintf(out, size, "%d%%", k_speeds[v]);
    else if (r->kind == OHB_SET_LEVEL) snprintf(out, size, v ? "%d%%" : "Off", v * 100 / LEVELS);
    else if (r->id == LINES && v < 0) snprintf(out, size, "%d lines", g_cfg_saved.lines);
    else if (r->id == WINDOW_SIZE && v < 0) snprintf(out, size, "%d \xC3\x97 %d", g_cfg_saved.width, g_cfg_saved.height);
    else snprintf(out, size, "%.*s", n, s);
}
static void look(const Row *r, OhbSetting *out) {
    out->kind = (OhbSetKind)r->kind, out->id = r->id, out->label = r->label, out->help = r->help;
    out->off = why_not(r->id);
    if (r->kind == OHB_SET_HEADING) return;
    if (r->id == TEXTURES) packs_look(), out->count = g_packs;
    else if (r->id == MOUSE_SPEED) out->count = SPEEDS - 1;
    else if (r->kind == OHB_SET_LEVEL) out->count = LEVELS;
    else for (const char *c = r->choices; c; c = strchr(c, '|'), c += c != NULL) out->count++;
    out->value = value(r, out->count);
    words(r, out->value, out->shown, sizeof out->shown);
}

/* ---- the pages ---- */
const char *settings_page(int page) {
    static const char *const names[PAGES] = { "Game", "Picture", "Sound", "Controls", "Keys" };
    return page >= 0 && page < PAGES ? names[page] : NULL;
}
static int keys_page(int index, OhbSetting *out) {
    for (int g = 0; g < OHB_CONTROL_GROUPS; g++) {
        const OhbControlGroup *group = &ohb_control_groups[g];
        if (!index--) { out->kind = OHB_SET_HEADING, out->label = group->heading; return 1; }
        for (int i = 0; group->control[i] >= 0; i++) {
            int c = group->control[i];
            if (index--) continue;
            out->kind = OHB_SET_KEY, out->id = KEY + c, out->label = ohb_controls[c].label, out->help = ohb_controls[c].help;
            key_name(key_of(c), out->shown, sizeof out->shown);
            button_names(c, out->button, sizeof out->button);
            return 1;
        }
    }
    if (index) return 0;
    out->kind = OHB_SET_BUTTON, out->id = KEYS_AGAIN, out->label = "All as they were";
    out->help = "Every key as the game came with it, and the controller's buttons as OpenHellbender did.";
    return 1;
}
int settings_get(int page, int index, OhbSetting *out) {
    if (page == PAGE_KEYS) return keys_page(index, out);
    for (int i = 0; i < ROWS; i++) if (k_rows[i].page == page && !index--) { look(&k_rows[i], out); return 1; }
    return 0;
}

/* ---- changing them ---- */
static void save(void) { hb_config_save(&g_cfg_saved); }
static void set_word(char *now, char *saved, size_t size, const char *to) { snprintf(now, size, "%s", to), snprintf(saved, size, "%s", to); }

static void set_volume(uint32_t on, uint32_t at, int level) {
    MEM32(at) = (uint32_t)level * 65536u / LEVELS;
    if (level && !MEM32(on)) MEM32(on) = 1, g_todo |= SOUND_AGAIN;
    if (at == MUSIC_VOLUME) hle_cdda_gain((float)level / LEVELS);
    g_todo |= WRITE;
}
static void set_mouse(void) {
    g_cfg_saved.mouse = g_cfg.mouse = g_mouse_on;
    g_cfg_saved.mouse_look = g_cfg.mouse_look = g_mouse_look;
    g_cfg_saved.mouse_invert = g_cfg.mouse_invert = g_mouse_invert;
    g_cfg_saved.mouse_speed = g_cfg.mouse_speed = g_mouse_speed;
}
void settings_set(int id, int v) {
    const Row *r = NULL;
    int full;
    for (int i = 0; i < ROWS && !r; i++) if (k_rows[i].id == id && id != HEADING) r = &k_rows[i];
    if (id == KEYS_AGAIN) {
        for (int i = 0; i < OHB_CONTROLS; i++) set_key(i, ohb_controls[i].key);
        memcpy(g_pad_does, k_pad_usual, sizeof g_pad_does);
        memcpy(g_cfg_saved.pad_does, g_pad_does, sizeof g_cfg_saved.pad_does);
        g_todo |= WRITE;
        save();
        return;
    }
    if (!r || v < 0) return;
    if (r->at) {
        MEM32(r->at) = (uint32_t)v;
        g_todo |= WRITE;
        if (r->page == PAGE_PICTURE) g_todo |= SHOW;
        if (id == TEXTURE_SIZE || id == SHADOWS) g_todo |= TEXTURES_AGAIN;
        if (id == MODE) g_todo |= MODE_AGAIN;
        if (id == SPEAKERS || id == MUSIC_FROM) g_todo |= SOUND_AGAIN;
        return;
    }
    if (id >= MOUSE && id <= PAD_INVERT) pad_mouse_free();   /* taken again, the new way, at the game's next look at the stick */
    switch (id) {
    case FULLSCREEN:
        hle_screen_settings(NULL, &full);
        if (full != v) hle_screen_fullscreen(v);         /* main.c hears of it, and saves it */
        return;
    case SCALE:
        hle_screen_scale(k_scales[v]);
        set_word(g_cfg.scale, g_cfg_saved.scale, sizeof g_cfg.scale, k_scales[v]);
        break;
    case BARS:         hle_screen_bars(v); g_cfg.bars_blur = g_cfg_saved.bars_blur = v; break;
    case VIEW:         snprintf(g_cfg_saved.view, sizeof g_cfg_saved.view, "%s", k_views[v]); break;
    case WINDOW_SIZE:  g_cfg_saved.width = k_sizes[v][0], g_cfg_saved.height = k_sizes[v][1]; break;
    case MENUS:        g_cfg_saved.old_menus = v; break;
    case LINES:        g_cfg_saved.lines = g_cfg.lines = k_lines[v], g_follow = g_direct3d; break;   /* these at the next frame */
    case CARD:         g_cfg_saved.gpu = g_card_on = v; hle_d3d_enhanced_gpu(g_card_on ? g_antialias : 0); break;
    case ANTIALIAS:    g_cfg_saved.antialias = g_antialias = 1 << v; hle_d3d_enhanced_gpu(g_card_on ? g_antialias : 0); break;
    case TEXTURES:
        textures_use(g_pack[v]);
        set_word(g_cfg.textures, g_cfg_saved.textures, sizeof g_cfg.textures, g_pack[v]);
        g_textures = NULL;
        break;
    case MOUSE:        g_mouse_on = v, g_todo |= STICK_AGAIN, set_mouse(); break;
    case MOUSE_LOOK:   g_mouse_look = v, set_mouse(); break;
    case MOUSE_SPEED:  g_mouse_speed = k_speeds[v], set_mouse(); break;
    case MOUSE_INVERT: g_mouse_invert = v, set_mouse(); break;
    case PAD:          pad_set_enabled(v), g_cfg.pad_enabled = g_cfg_saved.pad_enabled = v, g_todo |= STICK_AGAIN; break;
    case PAD_INVERT:   g_pad_invert = g_cfg.pad_invert = g_cfg_saved.pad_invert = v; break;
    case EFFECTS:      set_volume(SOUND_ON, SOUND_VOLUME, v); return;
    case MUSIC:        set_volume(MUSIC_ON, MUSIC_VOLUME, v); return;
    default:           return;
    }
    save();
}
/* A key or a button that another control has changes places with this one's. */
void settings_bind(int id, int key, int button) {
    int c = id - KEY;
    if (c < 0 || c >= OHB_CONTROLS) return;
    if (key) {
        for (int i = 0; i < OHB_CONTROLS; i++) if (i != c && key_of(i) == (uint32_t)key) set_key(i, key_of(c));
        set_key(c, (uint32_t)key);
    } else if (button >= 0 && button < PAD_BUTTONS) {
        int was = g_pad_does[button];
        for (int b = 0; b < PAD_BUTTONS; b++) if (g_pad_does[b] == c) g_pad_does[b] = (int8_t)was, was = -1;
        g_pad_does[button] = (int8_t)c;
    } else {
        set_key(c, free_key());
        for (int b = 0; b < PAD_BUTTONS; b++) if (g_pad_does[b] == c) g_pad_does[b] = -1;
    }
    memcpy(g_cfg_saved.pad_does, g_pad_does, sizeof g_cfg_saved.pad_does);
    g_todo |= WRITE;
    save();
}
int settings_difficulty(int set, const char **shown) {
    static char now[sizeof ((OhbSetting *)0)->shown];
    OhbSetting s = { 0 };
    if (set >= 0) settings_set(DIFFICULTY, set);
    look(&k_rows[0], &s);
    snprintf(now, sizeof now, "%s", s.shown);
    if (shown) *shown = now;
    return s.value;
}

/* ---- the game's part of it ---- */
static void app_call(uint32_t method) {                  /* of the application object */
    uint32_t app = MEM32(APP);
    g_ecx = app;
    hle_call_guest(MEM32(MEM32(app) + method), 0, NULL);
}
/* What the game's Sound page does when it is confirmed (0x48FCB1). */
static void sound_again(void) {
    hle_call_guest(0x004891F0u, 0, NULL);
    if (!MEM32(SOUND_ON) && !MEM32(MUSIC_ON) && !MEM32(0x00512658u) && !MEM32(FROM_DISC)) return;
    if (MEM32(IN_MISSION)) {
        uint32_t track = MEM32(0x00667078u), tune = 0x00666E1Cu;   /* the level's */
        if (!MEM32(FROM_DISC) || !hle_call_guest(0x0044B4F0u, 1, &track)) hle_call_guest(0x00451840u, 1, &tune);
    }
    app_call(0xE4u);                                     /* and it plays */
}
/* The game asks for its kind of controls once, as it starts (hb_GetPrivateProfileIntA). */
static void stick_again(void) {
    pad_ask_again();
    uint32_t kind = pad_active() ? JOYSTICK : 0;
    if (MEM32(CONTROL_TYPE) == kind) return;
    MEM32(CONTROL_TYPE) = kind;
    if (kind) hle_call_guest(0x0045BDE0u, 0, NULL);      /* joystick_init */
}
void settings_work(int done) {
    int todo = done ? g_todo : g_todo & (SOUND_AGAIN | STICK_AGAIN);
    g_todo &= ~todo;
    if (todo & STICK_AGAIN) stick_again();
    if (todo & SOUND_AGAIN) sound_again();
    if (todo & WRITE) hle_call_guest(0x0042DE90u, 0, NULL);
    if (todo & MODE_AGAIN) {
        uint32_t size[2];
        g_ecx = MEM32(APP);
        hle_call_guest(0x0043C570u, 0, NULL);
        size[0] = MEM32(0x00512640u), size[1] = MEM32(0x00512644u);
        hle_call_guest(0x0046FF50u, 2, size);
    }
    if (todo & TEXTURES_AGAIN) {
        const uint32_t level[3] = { 0x00666D7Cu, 0x00666DA4u, MEM32(0x00667020u) };
        hle_call_guest(0x00489810u, 0, NULL);
        hle_call_guest(0x00489650u, 0, NULL);
        if (MEM32(IN_MISSION)) hle_call_guest(0x0044F770u, 3, level);
    }
    if (todo & SHOW) hle_call_guest(0x0047FEF0u, 0, NULL);   /* view_size_apply, and the cockpit is drawn anew */
}
void settings_started(void) { hle_cdda_gain((float)volume(MUSIC_ON, MUSIC_VOLUME) / LEVELS); }

/* ---- F10 over the game's own windows ----
 * The program's settings alone: the game's are in its own. */
enum { POPUP_EACH = 20 };                                /* values a row has at the most, for an id of each */
static void on_popup(int id) {
    if (id > 0) settings_set(k_rows[(id - 1) / POPUP_EACH].id, (id - 1) % POPUP_EACH);
    settings_work(0);
}
void settings_popup(void) {
    static hle_menu_item_t top[ROWS + 2], sub[ROWS][POPUP_EACH];
    static char text[ROWS][POPUP_EACH][64], next[2][32];
    int n = 0;
    for (int i = 0; i < ROWS; i++) {
        const Row *r = &k_rows[i];
        OhbSetting s = { 0 };
        if (r->at || r->kind == OHB_SET_HEADING || r->id == EFFECTS || r->id == MUSIC) continue;
        look(r, &s);
        int most = r->kind == OHB_SET_LEVEL ? s.count + 1 : s.count, id = 1 + i * POPUP_EACH;
        if (r->choices && !strcmp(r->choices, "Off|On")) {
            top[n++] = (hle_menu_item_t){ r->label, r->id == FULLSCREEN ? "F11 / F4" : NULL, s.off ? 0 : id + !s.value, s.value, NULL, 0 };
            continue;
        }
        for (int v = 0; v < most; v++) {
            words(r, v, text[i][v], sizeof text[i][v]);
            sub[i][v] = (hle_menu_item_t){ text[i][v], NULL, s.off ? 0 : id + v, v == s.value, NULL, 0 };
        }
        const char *label = r->label;
        if (r->id == VIEW || r->id == MENUS)
            snprintf(next[r->id == VIEW], sizeof *next, "%s (next run)", label), label = next[r->id == VIEW];
        top[n++] = (hle_menu_item_t){ label, r->id == SCALE ? "F12" : NULL, 0, 0, sub[i], most };
    }
    top[n++] = (hle_menu_item_t){ NULL, NULL, 0, 0, NULL, 0 };
    top[n++] = (hle_menu_item_t){ "Resume", "Esc", -1, 0, NULL, 0 };
    hle_screen_menu(top, n, on_popup);
}
