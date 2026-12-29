/* host.c - see host.h */
#include "host.h"
#include "movie_pack.h"
#include "replace.h"
#include "ui_sdl.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE_PICTURE, PAGE_SOUND, PAGE_CONTROLS, PAGE_KEYS, PAGES };
enum { FULL_SCREEN = 1, SYNC, SIGHT, EDGES, TEXTURES, COLOURS, MOUSE, MOUSE_SPEED, MOUSE_INVERT, PAD_INVERT, LEVEL, KEYS_AS_USUAL, SOUNDS, MUSIC, SPEAKS, WORDS, INSTRUMENTS, FILMS, FINAL_PICTURE, HD_AUDIO, CINEMATICS, KEYS = 100 };

static const struct { float times; const char *name; } k_sight[] = {
    { 1.0f, "As in 1996" }, { 2.0f, "Twice as far" }, { 4.0f, "Four times as far" }, { 7.0f, "All the way" }
};
#ifdef OHB_HAVE_WEBP
static const char *const k_films[] = { "Original", "Enhanced", "Remastered" };
static const char *const film_help = "Enhanced smooths palette steps. Remastered uses a local 4x pack where available, Enhanced elsewhere.";
#else
static const char *const k_films[] = { "Original", "Enhanced" };
static const char *const film_help = "Enhanced smooths palette steps and follows the edges in each film.";
#endif
static const char *const k_picture[OHB_PICTURE_MODES] = { "Original", "Clear", "Lifted" };
static const char *const k_mouse[] = { "Off", "Toward the pointer", "As it moves" };
static const char *const k_yes[] = { "Off", "On" };

static const char *key_name(int code) {
    static char name[32];
    for (int k = 1; code && k < SDL_SCANCODE_COUNT; k++)
        if (ohb_scan_code((SDL_Scancode)k) == code) {
            const char *s = SDL_GetScancodeName((SDL_Scancode)k);
            if (!s[0]) continue;
            SDL_strlcpy(name, s, sizeof name);
            return name;
        }
    return "none";
}

/* What nothing here answers to: the gauges have their names on them always, he looks ahead when he does not look elsewhere, and Esc is the menus'. */
static int idle(int control) { return control == OHB_LABELS || control == OHB_LOOK_AHEAD || control == OHB_END_GAME; }

/* ---- what the menus ask */
static const char *page(void *ctx, int i) {
    static const char *const names[PAGES] = { "Picture", "Sound", "Controls", "Keys" };
    (void)ctx;
    return i >= 0 && i < PAGES ? names[i] : NULL;
}
static void choice(OhbSetting *s, int id, const char *label, const char *help, int value, int count, const char *shown) {
    s->kind = OHB_SET_CHOICE, s->id = id, s->label = label, s->help = help, s->value = value, s->count = count;
    SDL_strlcpy(s->shown, shown, sizeof s->shown);
}
static void loudness(OhbSetting *s, int id, const char *label, const char *help, int value) {
    s->kind = OHB_SET_LEVEL, s->id = id, s->label = label, s->help = help, s->value = value, s->count = 10;
    if (value) SDL_snprintf(s->shown, sizeof s->shown, "%d%%", value * 10); else SDL_strlcpy(s->shown, "Off", sizeof s->shown);
}
static int setting(void *ctx, int which, int i, OhbSetting *s) {
    OhbHost *h = (OhbHost *)ctx;
    const OhbInput *in = h->input;
    if (which >= OHB_OWN) return ohb_lobby_row(&h->lobby, which, i, s);
    if (which == PAGE_PICTURE) switch (i) {
        case 0: choice(s, FULL_SCREEN, "Full screen", "Alt+Enter does the same.", h->full_screen, 2, k_yes[h->full_screen]); return 1;
        case 1: {
            int k = 0;
            while (k < 3 && k_sight[k].times < h->draw.sight - 0.01f) k++;
            choice(s, SIGHT, "Sight", "How far you see before the fog takes everything. The original drew 64 units, a sixteenth of the world.", k, 4, k_sight[k].name);
            return 1;
        }
        case 2: {
            const int k = h->draw.antialias >= 8 ? 3 : h->draw.antialias >= 4 ? 2 : h->draw.antialias >= 2 ? 1 : 0;
            static const char *const n[] = { "Off", "2 samples", "4 samples", "8 samples" };
            choice(s, EDGES, "Smooth edges", "More samples for each pixel along the edges.", k, 4, n[k]);
            return 1;
        }
        case 3: {
            int k = h->packs;
            while (k && SDL_strcmp(h->pack[k - 1], h->textures)) k--;
            choice(s, TEXTURES, "Textures", "Packs of larger ones go into the folder \"textures\" beside the program, each in a folder of its own.",
                   k, h->packs + 1, k ? h->textures : "The game's own");
            return 1;
        }
        case 4: choice(s, COLOURS, "Colors", "192 textures were drawn in more colors than the original could show. It fitted them into the level's 256.",
                       h->draw.artists_colours, 2, h->draw.artists_colours ? "As they were drawn" : "As in 1996"); return 1;
        case 5: {
            static const char *const n[] = { "The cockpit", "The display", "Nothing" };
            choice(s, INSTRUMENTS, "Instruments", "What is about the view from the ship. In flight a key does the same.", h->instruments, OHB_INSTRUMENT_WAYS, n[h->instruments]);
            return 1;
        }
        case 6: choice(s, FILMS, "Films", "Before the campaign, on the way from world to world, and when you are lost.", h->films, 2, k_yes[h->films]); return 1;
        case 7: choice(s, SYNC, "Wait for the screen", "Pictures only when the screen is ready for one, so that none is torn.", h->sync, 2, k_yes[h->sync]); return 1;
        case 8: choice(s, FINAL_PICTURE, "Final picture", "Clear reduces shimmer in flight. Lifted adds detail in the shadows. Both leave the instruments and text alone.",
                       h->draw.picture, OHB_PICTURE_MODES, k_picture[h->draw.picture]); return 1;
        case 9: {
            const char *help = film_help;
            if (h->cinematics == OHB_FILM_REMASTERED) {
                if (h->film_pack == 2) help = "Showing this frame with the live filter while the movie pack catches up.";
                if (h->film_pack == 1) help = "Playing this film from its 1280 x 960 pack. The original still supplies the sound.";
                if (h->film_pack < 0) help = "No usable pack for this film. Using the original movie with the live filter where supported.";
            }
            choice(s, CINEMATICS, "Cinematics", help, h->cinematics, SDL_arraysize(k_films), k_films[h->cinematics]);
            return 1;
        }
        default: return 0;
    }
    if (which == PAGE_SOUND) switch (i) {
        case 0: loudness(s, SOUNDS, "Sounds", "Weapons, explosions, doors, the weather, and E.V.E.", h->sounds); return 1;
        case 1: loudness(s, MUSIC, "Music", "Each world has its tune, and each guardian.", h->music); return 1;
        case 2: choice(s, SPEAKS, "E.V.E. speaks", "The ship's voice.", h->speaks, 2, k_yes[h->speaks]); return 1;
        case 3: choice(s, WORDS, "E.V.E. in words", "What she says, to read.", h->words, 2, k_yes[h->words]); return 1;
        case 4: choice(s, HD_AUDIO, "HD audio", "Higher quality at 48 kHz for sounds, voices, music and films. Uses sounds/hd.pod if present.",
                       h->hd_audio, 2, !h->hd_audio ? "Off" : h->has_pack ? "On + pack" : "On"); return 1;
        default: return 0;
    }
    if (which == PAGE_CONTROLS) switch (i) {
        case 0: choice(s, MOUSE, "Mouse flight", "Toward the pointer: the ship turns to it, faster the farther it is. As it moves: the ship turns while the mouse does.",
                       in->mouse, OHB_MOUSE_WAYS, k_mouse[in->mouse]); return 1;
        case 1:
            s->kind = OHB_SET_LEVEL, s->id = MOUSE_SPEED, s->label = "Mouse speed", s->help = "How little it takes for the ship to turn as fast as it can.";
            s->value = (in->mouse_speed - 25) / 25, s->count = 11;
            SDL_snprintf(s->shown, sizeof s->shown, "%d%%", in->mouse_speed);
            return 1;
        case 2: choice(s, MOUSE_INVERT, "Mouse upside down", "Down is nose up.", in->mouse_invert, 2, k_yes[in->mouse_invert]); return 1;
        case 3: choice(s, PAD_INVERT, "Controller upside down", "Forward is nose up.", in->pad_invert, 2, k_yes[in->pad_invert]); return 1;
        case 4: choice(s, LEVEL, "Level by itself", "The ship rolls back to level when you let it be.", in->level, 2, k_yes[in->level]); return 1;
        default: return 0;
    }
    if (which == PAGE_KEYS) {
        for (int g = 0; g < OHB_CONTROL_GROUPS; g++) {
            const OhbControlGroup *k = &ohb_control_groups[g];
            int any = 0;
            for (int n = 0; k->control[n] >= 0; n++) any |= !idle(k->control[n]);
            if (!any) continue;
            if (!i--) { s->kind = OHB_SET_HEADING, s->id = 0, s->label = k->heading; return 1; }
            for (int n = 0; k->control[n] >= 0; n++) {
                if (idle(k->control[n]) || i--) continue;
                const OhbControl *c = &ohb_controls[k->control[n]];
                s->kind = OHB_SET_KEY, s->id = KEYS + k->control[n], s->label = c->label, s->help = c->help;
                if (k->control[n] == OHB_NAV_COMPUTER) s->help = "What you are to do now, in full. With others: who is how far.";
                if (k->control[n] == OHB_NEXT_OBJECTIVE) s->help = "The arrow points to another objective, or with others to the next of them. With Shift, back.";
                if (k->control[n] >= OHB_TAUNT_1 && k->control[n] <= OHB_TAUNT_7) s->help = ohb_taunt(1 + k->control[n] - OHB_TAUNT_1);
                SDL_strlcpy(s->shown, key_name(in->key[k->control[n]]), sizeof s->shown);
                return 1;
            }
        }
        if (!i) {
            s->kind = OHB_SET_BUTTON, s->id = KEYS_AS_USUAL, s->label = "The game's own keys", s->help = "Puts every key back to what the game came with.";
            return 1;
        }
    }
    return 0;
}
static void set(void *ctx, int id, int v) {
    OhbHost *h = (OhbHost *)ctx;
    OhbInput *in = h->input;
    if (id >= OHB_LOBBY_IDS || id == OHB_OWN_BACK) { ohb_lobby_set(&h->lobby, id, v); return; }
    switch (id) {
    case FULL_SCREEN: h->full_screen = v != 0; break;
    case SYNC: h->sync = v != 0; break;
    case SIGHT: h->draw.sight = k_sight[SDL_clamp(v, 0, 3)].times, h->set.sight = (int)(h->draw.sight * 100.0f); break;
    case EDGES: h->set.antialias = h->draw.antialias = 1 << SDL_clamp(v, 0, 3); break;
    case TEXTURES:
        ohb_host_textures(h, v > 0 && v <= h->packs ? h->pack[v - 1] : "smooth");
        SDL_strlcpy(h->set.textures, h->textures, sizeof h->set.textures);
        break;
    case COLOURS: h->set.artists_colours = h->draw.artists_colours = v != 0; break;
    case FINAL_PICTURE: h->set.picture = h->draw.picture = SDL_clamp(v, 0, OHB_PICTURE_MODES - 1); break;
    case INSTRUMENTS: h->instruments = SDL_clamp(v, 0, OHB_INSTRUMENT_WAYS - 1); return;
    case CINEMATICS: h->set.cinematics = h->cinematics = SDL_clamp(v, 0, (int)SDL_arraysize(k_films)-1); return;
    case FILMS: h->films = v != 0; return;
    case HD_AUDIO: h->set.hd_audio = h->hd_audio = v != 0, h->heard = 2; return;
    case SOUNDS: h->sounds = SDL_clamp(v, 0, 10), h->heard = 2; return;
    case MUSIC: h->music = SDL_clamp(v, 0, 10), h->heard = 1; return;
    case SPEAKS: h->speaks = v != 0, h->heard = 1; return;
    case WORDS: h->words = v != 0; return;
    case MOUSE: in->mouse = SDL_clamp(v, 0, OHB_MOUSE_WAYS - 1); return;
    case MOUSE_SPEED: in->mouse_speed = 25 + 25 * SDL_clamp(v, 0, 11); return;
    case MOUSE_INVERT: in->mouse_invert = v != 0; return;
    case PAD_INVERT: in->pad_invert = v != 0; return;
    case LEVEL: in->level = v != 0; return;
    case KEYS_AS_USUAL: for (int i = 0; i < OHB_CONTROLS; i++) in->key[i] = ohb_controls[i].key; return;
    default: return;
    }
    h->changed = 1;
}
static void bind(void *ctx, int id, int key, int button) {
    OhbInput *in = ((OhbHost *)ctx)->input;
    (void)button;
    if (id < KEYS || id >= KEYS + OHB_CONTROLS) return;
    for (int i = 0; key && i < OHB_CONTROLS; i++) if (in->key[i] == key) in->key[i] = 0;   /* a key does one thing */
    in->key[id - KEYS] = (uint8_t)key;
}
static int mission(void *ctx, int i, OhbMission *out) {
    const OhbCampaign *c = &((OhbHost *)ctx)->campaign;
    if (i < 0 || i >= OHB_LEVELS) return 0;
    const OhbLevel *l = &c->level[i];
    const OhbPlace *p = &c->place[l->place];
    SDL_strlcpy(out->planet, p->planet, sizeof out->planet), SDL_strlcpy(out->name, p->name, sizeof out->name);
    out->part = l->part, out->parts = l->parts, out->briefing = p->briefing;
    return 1;
}
static void show_picture(OhbHost *h, int i) {            /* only of those that are asked about, and once */
    if (h->pictured[i] || OHB_PICTURE_SAVE + i >= OHB_PICTURE_COCKPIT) return;   /* the numbers after that are others' */
    h->pictured[i] = 1, ui_sdl_picture(OHB_PICTURE_SAVE + i, NULL, 0, 0);
    SDL_Surface *png = ohb_saves_picture(&h->saves, i), *s = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_ARGB8888) : NULL;
    if (s && s->pitch == s->w * 4) ui_sdl_picture(OHB_PICTURE_SAVE + i, (const uint32_t *)s->pixels, s->w, s->h);
    SDL_DestroySurface(png), SDL_DestroySurface(s);
}
static int save(void *ctx, int i, OhbSave *out) {
    OhbHost *h = (OhbHost *)ctx;
    OhbMission m;
    if (i < 0 || i >= h->saves.saves) return 0;
    const OhbSaved *s = &h->saves.save[i];
    SDL_strlcpy(out->name, s->name, sizeof out->name), SDL_strlcpy(out->place, s->level, sizeof out->place);
    for (int k = 0; k < OHB_LEVELS; k++) if (!SDL_strcasecmp(h->campaign.level[k].level, s->level) && mission(h, k, &m))
        SDL_snprintf(out->place, sizeof out->place, m.parts > 1 ? "%s, mission %d of %d" : "%s", m.planet, m.part, m.parts);
    out->theirs = s->by != OHB_SAVED_HERE;
    if (out->theirs) SDL_strlcat(out->place, " (original game)", sizeof out->place);
    ui_sdl_when(s->when, out->when, sizeof out->when);
    show_picture(h, i);
    return 1;
}
void ohb_host_look(OhbHost *h) {
    if (h->home[0]) ohb_saves_find(&h->saves, h->saves.folder);
    SDL_zeroa(h->pictured);
}
static void forget(void *ctx, int i) {
    OhbHost *h = (OhbHost *)ctx;
    if (!ohb_saves_forget(&h->saves, i)) SDL_Log("a save that cannot be deleted: %s", SDL_GetError());
    ohb_host_look(h);
}
/* What there is to do, without the points between where nothing is done. */
static int objective(void *ctx, int n, OhbObjective *out) {
    const OhbBattle *b = ((const OhbHost *)ctx)->battle;
    for (int i = 0; b && i < b->goals; i++) {
        const OhbGoal *g = &b->goal[i];
        if (g->aim == OHB_START || g->aim == OHB_SYNC || g->aim == OHB_LAST || g->aim == OHB_BEACON || (g->optional && g->done) || n--) continue;
        SDL_strlcpy(out->text, g->text, sizeof out->text), out->done = g->done || (b->won && i == b->now), out->current = i == b->now;
        return 1;
    }
    return 0;
}
static void counted(void *ctx, char *out, size_t n) {
    const OhbBattle *b = ((const OhbHost *)ctx)->battle;
    if (b) SDL_snprintf(out, n, "Destroyed: %d on the ground, %d in the air.", (int)(b->destroyed[0] + b->destroyed[2]), (int)b->destroyed[1]);
}
static int now(void *ctx) { return ((OhbHost *)ctx)->mission; }
static int difficulty(void *ctx, int set, const char **shown) {
    OhbHost *h = (OhbHost *)ctx;
    if (set >= 0) h->difficulty = SDL_clamp(set, 0, 3);
    if (shown) *shown = ohb_difficulty_name(h->difficulty);
    return h->difficulty;
}
/* What the program has not got is not in the menus: the demo. */
static int has(void *ctx, OhbMenuPart part) { return part == OHB_PART_DIFFICULTY || part == OHB_PART_MULTIPLAYER || (part == OHB_PART_SAVES && ((OhbHost *)ctx)->home[0]); }
static const char *title(void *ctx, int page, const char **under, int *alarm) { return ohb_lobby_title(&((OhbHost *)ctx)->lobby, page, under, alarm); }
static int beside(void *ctx, int page, int on, int i, OhbBeside *out) { return ohb_lobby_beside(&((OhbHost *)ctx)->lobby, page, on, i, out); }
static void draws(void *ctx, int page, const OhbCanvas *c, OhbBox b, double seconds) { (void)page, ohb_lobby_draws(&((OhbHost *)ctx)->lobby, c, b, seconds); }
static void typed(void *ctx, int id, const char *text) { ohb_lobby_typed(&((OhbHost *)ctx)->lobby, id, text); }
static int where(void *ctx) { return ((OhbHost *)ctx)->lobby.where; }

/* ---- texture packs */
int ohb_host_textures(OhbHost *h, const char *name) {
    SDL_PathInfo info;
    char folder[OHB_PACK_PATH] = "";
    const int path = SDL_strchr(name, '/') || SDL_strchr(name, '\\');
    if (!SDL_strcmp(name, "auto")) {
        SDL_snprintf(folder, sizeof folder, "%s/hd", h->packs_in);
        name = h->packs_in[0] && SDL_GetPathInfo(folder, &info) ? "hd" : "smooth";
    }
    if (path) SDL_strlcpy(folder, name, sizeof folder);
    else if (SDL_strcmp(name, "smooth")) SDL_snprintf(folder, sizeof folder, "%s/%s", h->packs_in, name);
    else folder[0] = 0;
    if (folder[0] && (!SDL_GetPathInfo(folder, &info) || info.type != SDL_PATHTYPE_DIRECTORY)) return 0;
    if (!path) SDL_strlcpy(h->textures, name, sizeof h->textures);
    SDL_strlcpy(h->draw.pack, folder, sizeof h->draw.pack);
    return 1;
}
/* A folder called textures: here, beside the program, beside the folder it was built in, or beside the game's files. */
static void find_packs(OhbHost *h, const char *game) {
    const char *base = SDL_GetBasePath();
    const char *const in[][2] = { { base ? base : "", "textures" }, { base ? base : "", "../textures" }, { "", "textures" }, { game, "/textures" } };
    for (size_t i = 0; i < SDL_arraysize(in) && !h->packs; i++) {
        SDL_snprintf(h->packs_in, sizeof h->packs_in, "%s%s", in[i][0], in[i][1]);
        h->packs = ohb_packs(h->packs_in, h->pack, OHB_HOST_PACKS);
    }
}

/* ---- openhellbender.ini: a name, =, and a number on each line, or some words */
typedef struct { const char *name; int *value; } Kept;
typedef struct { const char *name; char *text; size_t size; } Words;
enum { KEPT = 40, WORDS_KEPT = 5 };
static int kept(OhbHost *h, Kept out[KEPT]) {
    int n = 0;
    out[n++] = (Kept){ "full_screen", &h->full_screen }, out[n++] = (Kept){ "sync", &h->sync };
    out[n++] = (Kept){ "sight_percent", &h->set.sight }, out[n++] = (Kept){ "antialias", &h->set.antialias };
    out[n++] = (Kept){ "artists_colors", &h->set.artists_colours };
    out[n++] = (Kept){ "cinematics", &h->set.cinematics };
    out[n++] = (Kept){ "final_picture", &h->set.picture }, out[n++] = (Kept){ "hd_audio", &h->set.hd_audio };
    out[n++] = (Kept){ "mouse", &h->input->mouse }, out[n++] = (Kept){ "mouse_speed", &h->input->mouse_speed };
    out[n++] = (Kept){ "mouse_invert", &h->input->mouse_invert }, out[n++] = (Kept){ "pad_invert", &h->input->pad_invert };
    out[n++] = (Kept){ "level", &h->input->level }, out[n++] = (Kept){ "difficulty", &h->difficulty };
    out[n++] = (Kept){ "sounds", &h->sounds }, out[n++] = (Kept){ "music", &h->music }, out[n++] = (Kept){ "eve_speaks", &h->speaks }, out[n++] = (Kept){ "eve_words", &h->words };
    out[n++] = (Kept){ "view", &h->view }, out[n++] = (Kept){ "instruments", &h->instruments }, out[n++] = (Kept){ "crosshair", &h->crosshair };
    out[n++] = (Kept){ "map", &h->map }, out[n++] = (Kept){ "films", &h->films };
    out[n++] = (Kept){ "pilot_ship", &h->lobby.looks };
    out[n++] = (Kept){ "host_sides", &h->lobby.sides }, out[n++] = (Kept){ "host_mission", &h->lobby.mission }, out[n++] = (Kept){ "host_difficulty", &h->lobby.difficulty };
    out[n++] = (Kept){ "host_kills", &h->lobby.kills }, out[n++] = (Kept){ "host_minutes", &h->lobby.minutes };
    out[n++] = (Kept){ "host_bots", &h->lobby.bots }, out[n++] = (Kept){ "host_skill", &h->lobby.skill }, out[n++] = (Kept){ "host_port", &h->lobby.port };
    out[n++] = (Kept){ "host_internet", &h->lobby.internet };
    return n;
}
static void words(OhbHost *h, Words out[WORDS_KEPT]) {
    out[0] = (Words){ "textures", h->set.textures, sizeof h->set.textures }, out[1] = (Words){ "pilot_name", h->lobby.name, sizeof h->lobby.name };
    out[2] = (Words){ "host_name", h->lobby.game, sizeof h->lobby.game }, out[3] = (Words){ "join", h->lobby.address, sizeof h->lobby.address };
    out[4] = (Words){ "host_arena", h->lobby.level, sizeof h->lobby.level };
}
static void read_settings(OhbHost *h) {
    Kept k[KEPT];
    Words w[WORDS_KEPT];
    const int n = kept(h, k);
    char file[1100], *save = NULL;
    words(h, w);
    SDL_snprintf(file, sizeof file, "%sopenhellbender.ini", h->home);
    char *text = h->home[0] ? (char *)SDL_LoadFile(file, NULL) : NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &save) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &save)) {
        char *is = SDL_strchr(line, '=');
        if (!is) continue;
        *is++ = 0;
        const int v = SDL_atoi(is);
        for (int i = 0; i < WORDS_KEPT; i++) if (!SDL_strcmp(line, w[i].name)) SDL_strlcpy(w[i].text, is, w[i].size);
        for (int i = 0; i < n; i++) if (!SDL_strcmp(line, k[i].name)) *k[i].value = v;
        const int c = !SDL_strncmp(line, "key_", 4) ? ohb_control_named(line + 4) : -1;
        if (c >= 0) h->input->key[c] = (uint8_t)SDL_clamp(v, 0, 127);
    }
    SDL_free(text);
    h->draw.picture = h->set.picture = SDL_clamp(h->set.picture, 0, OHB_PICTURE_MODES - 1);
    if (h->set.cinematics < 0 || h->set.cinematics >= OHB_FILM_MODES) h->set.cinematics = OHB_FILM_ORIGINAL;
    h->cinematics = SDL_min(h->set.cinematics, (int)SDL_arraysize(k_films)-1);
    h->hd_audio = h->set.hd_audio = h->set.hd_audio != 0;
    h->set.sight = SDL_clamp(h->set.sight, 50, 700), h->set.antialias = SDL_clamp(h->set.antialias, 1, 8);
    h->full_screen = h->full_screen != 0, h->sync = h->sync != 0, h->set.artists_colours = h->set.artists_colours != 0;
    h->draw.sight = (float)h->set.sight / 100.0f, h->draw.antialias = h->set.antialias, h->draw.artists_colours = h->set.artists_colours;
    h->difficulty = SDL_clamp(h->difficulty, 0, 3);
    h->sounds = SDL_clamp(h->sounds, 0, 10), h->music = SDL_clamp(h->music, 0, 10), h->speaks = h->speaks != 0, h->words = h->words != 0;
    h->view = SDL_clamp(h->view, 0, OHB_VIEWS - 1), h->instruments = SDL_clamp(h->instruments, 0, OHB_INSTRUMENT_WAYS - 1), h->crosshair = h->crosshair != 0, h->map = h->map != 0, h->films = h->films != 0;
    h->input->mouse = SDL_clamp(h->input->mouse, 0, OHB_MOUSE_WAYS - 1), h->input->mouse_speed = SDL_clamp(h->input->mouse_speed, 25, 300);
    ohb_lobby_check(&h->lobby);
    h->input->mouse_invert = h->input->mouse_invert != 0, h->input->pad_invert = h->input->pad_invert != 0, h->input->level = h->input->level != 0;
}
/* SDL_IOprintf returns the bytes written, which can be a short write. */
static int setting_line(SDL_IOStream *file, SDL_PRINTF_FORMAT_STRING const char *format, ...) SDL_PRINTF_VARARG_FUNC(2);
static int setting_line(SDL_IOStream *file, const char *format, ...) {
    char *line;
    va_list args;
    va_start(args, format);
    const int n = SDL_vasprintf(&line, format, args);
    va_end(args);
    if (n < 0) return 0;
    const int ok = SDL_WriteIO(file, line, (size_t)n) == (size_t)n;
    SDL_free(line);
    return ok;
}
static void write_settings(OhbHost *h) {
    Kept k[KEPT];
    Words w[WORDS_KEPT];
    const int n = kept(h, k);
    char file[1100];
    words(h, w);
    SDL_snprintf(file, sizeof file, "%sopenhellbender.ini", h->home);
    OhbReplacement to;
    SDL_IOStream *f = ohb_replace_begin(&to, file);
    int ok = f != NULL;
    for (int i = 0; ok && i < n; i++) ok = setting_line(f, "%s=%d\n", k[i].name, *k[i].value);
    for (int i = 0; ok && i < WORDS_KEPT; i++) ok = setting_line(f, "%s=%s\n", w[i].name, w[i].text);
    for (int i = 0; ok && i < OHB_CONTROLS; i++)         /* only the keys that were changed */
        if (h->input->key[i] != ohb_controls[i].key) ok = setting_line(f, "key_%s=%d\n", ohb_controls[i].name, h->input->key[i]);
    if (!ohb_replace_end(&to, ok)) SDL_Log("Cannot save settings: %s", SDL_GetError());
}
void ohb_host_end(OhbHost *h, int keep) {
    if (keep && h->home[0]) write_settings(h);
    ohb_lobby_end(&h->lobby);
    ohb_campaign_free(&h->campaign);
}

/* Beside the program; or where the system has a place for such things, when nothing can be written there. */
static void find_home(OhbHost *h) {
    const char *base = SDL_GetBasePath();
    char file[1100];
    SDL_strlcpy(h->home, base ? base : "./", sizeof h->home);
    SDL_snprintf(file, sizeof file, "%sopenhellbender.ini", h->home);
    SDL_IOStream *f = SDL_IOFromFile(file, "a");
    if (f) { SDL_CloseIO(f); return; }
    char *place = SDL_GetPrefPath(NULL, "OpenHellbender");
    SDL_strlcpy(h->home, place ? place : "", sizeof h->home);
    SDL_free(place);
}
void ohb_host_begin(OhbHost *h, OhbMenuHost *m, OhbInput *input, OhbParty *party, const OhbPod *game, const char *folder, int keeps) {
    h->input = input, h->mission = -1, ohb_lobby_begin(&h->lobby, party, &h->campaign);
    ohb_campaign_load(&h->campaign, game), h->saves.campaign = &h->campaign;
    if (keeps) find_home(h), SDL_snprintf(h->saves.folder, sizeof h->saves.folder, "%ssaves/", h->home), ohb_saves_data(&h->saves, folder), ohb_host_look(h);
    h->sync = 1, h->difficulty = 1, h->set.sight = 400, h->set.antialias = 4;
    h->sounds = 10, h->music = 6, h->speaks = h->words = h->crosshair = h->films = 1;
    SDL_strlcpy(h->set.textures, "auto", sizeof h->set.textures);
    read_settings(h);
    find_packs(h, folder);
    if (!ohb_host_textures(h, h->set.textures)) ohb_host_textures(h, "auto");
    memset(m, 0, sizeof *m);
    m->ctx = h, m->version = "OpenHellbender (standalone)";
    m->page = page, m->setting = setting, m->set = set, m->bind = bind, m->save = save, m->mission = mission, m->objective = objective, m->count = counted, m->forget = forget;
    m->now = now, m->difficulty = difficulty, m->has = has, m->title = title, m->beside = beside, m->draws = draws, m->typed = typed, m->where = where;
}
