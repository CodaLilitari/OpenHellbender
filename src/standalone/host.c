/* host.c - see host.h */
#include "host.h"

#include <stdlib.h>
#include <string.h>

enum { PAGE_PICTURE, PAGE_CONTROLS, PAGE_KEYS, PAGES };
enum { FULL_SCREEN = 1, SYNC, SIGHT, EDGES, COLOURS, MOUSE, MOUSE_SPEED, MOUSE_INVERT, PAD_INVERT, LEVEL, KEYS_AS_USUAL, KEYS = 100 };

static const struct { float times; const char *name; } k_sight[] = {
    { 1.0f, "As in 1996" }, { 2.0f, "Twice as far" }, { 4.0f, "Four times as far" }, { 7.0f, "All the way" }
};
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

/* ---- what the menus ask */
static const char *page(void *ctx, int i) {
    static const char *const names[PAGES] = { "Picture", "Controls", "Keys" };
    (void)ctx;
    return i >= 0 && i < PAGES ? names[i] : NULL;
}
static void choice(OhbSetting *s, int id, const char *label, const char *help, int value, int count, const char *shown) {
    s->kind = OHB_SET_CHOICE, s->id = id, s->label = label, s->help = help, s->value = value, s->count = count;
    SDL_strlcpy(s->shown, shown, sizeof s->shown);
}
static int setting(void *ctx, int which, int i, OhbSetting *s) {
    OhbHost *h = (OhbHost *)ctx;
    const OhbInput *in = h->input;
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
        case 3: choice(s, COLOURS, "Colors", "192 textures were drawn in more colors than the original could show. It fitted them into the level's 256.",
                       h->draw.artists_colours, 2, h->draw.artists_colours ? "As they were drawn" : "As in 1996"); return 1;
        case 4: choice(s, SYNC, "Wait for the screen", "Pictures only when the screen is ready for one, so that none is torn.", h->sync, 2, k_yes[h->sync]); return 1;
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
            if (!i--) { s->kind = OHB_SET_HEADING, s->id = 0, s->label = k->heading; return 1; }
            for (int n = 0; k->control[n] >= 0; n++) {
                if (i--) continue;
                const OhbControl *c = &ohb_controls[k->control[n]];
                s->kind = OHB_SET_KEY, s->id = KEYS + k->control[n], s->label = c->label, s->help = c->help;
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
    switch (id) {
    case FULL_SCREEN: h->full_screen = v != 0; break;
    case SYNC: h->sync = v != 0; break;
    case SIGHT: h->draw.sight = k_sight[SDL_clamp(v, 0, 3)].times; break;
    case EDGES: h->draw.antialias = 1 << SDL_clamp(v, 0, 3); break;
    case COLOURS: h->draw.artists_colours = v != 0; break;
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
static int no_save(void *ctx, int i, OhbSave *out) { (void)ctx, (void)i, (void)out; return 0; }
static int no_objective(void *ctx, int i, OhbObjective *out) { (void)ctx, (void)i, (void)out; return 0; }
static int now(void *ctx) { return ((OhbHost *)ctx)->mission; }
static void suggest(void *ctx, char *name, size_t n) { (void)ctx; if (n) name[0] = 0; }
/* A world to fly in, so far: nobody in it fights, and there is nothing to save. */
static int has(void *ctx, OhbMenuPart part) { (void)ctx, (void)part; return 0; }

/* ---- openhellbender.ini: a name, =, a number on each line */
typedef struct { const char *name; int *value; } Kept;
static int kept(OhbHost *h, Kept out[16], int *sight) {
    int n = 0;
    out[n++] = (Kept){ "full_screen", &h->full_screen }, out[n++] = (Kept){ "sync", &h->sync };
    out[n++] = (Kept){ "sight_percent", sight }, out[n++] = (Kept){ "antialias", &h->draw.antialias };
    out[n++] = (Kept){ "artists_colors", &h->draw.artists_colours };
    out[n++] = (Kept){ "mouse", &h->input->mouse }, out[n++] = (Kept){ "mouse_speed", &h->input->mouse_speed };
    out[n++] = (Kept){ "mouse_invert", &h->input->mouse_invert }, out[n++] = (Kept){ "pad_invert", &h->input->pad_invert };
    out[n++] = (Kept){ "level", &h->input->level };
    return n;
}
static void read_settings(OhbHost *h) {
    Kept k[16];
    int sight = (int)(h->draw.sight * 100.0f), n = kept(h, k, &sight);
    char *text = h->file[0] ? (char *)SDL_LoadFile(h->file, NULL) : NULL, *save = NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &save) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &save)) {
        char *is = SDL_strchr(line, '=');
        if (!is) continue;
        *is++ = 0;
        const int v = SDL_atoi(is);
        for (int i = 0; i < n; i++) if (!SDL_strcmp(line, k[i].name)) *k[i].value = v;
        const int c = !SDL_strncmp(line, "key_", 4) ? ohb_control_named(line + 4) : -1;
        if (c >= 0) h->input->key[c] = (uint8_t)SDL_clamp(v, 0, 127);
    }
    SDL_free(text);
    h->draw.sight = SDL_clamp((float)sight / 100.0f, 0.5f, 7.0f);
    h->draw.antialias = SDL_clamp(h->draw.antialias, 1, 8);
    h->full_screen = h->full_screen != 0, h->sync = h->sync != 0, h->draw.artists_colours = h->draw.artists_colours != 0;
    h->input->mouse = SDL_clamp(h->input->mouse, 0, OHB_MOUSE_WAYS - 1), h->input->mouse_speed = SDL_clamp(h->input->mouse_speed, 25, 300);
    h->input->mouse_invert = h->input->mouse_invert != 0, h->input->pad_invert = h->input->pad_invert != 0, h->input->level = h->input->level != 0;
}
void ohb_host_end(OhbHost *h) {
    Kept k[16];
    int sight = (int)(h->draw.sight * 100.0f + 0.5f), n = kept(h, k, &sight);
    SDL_IOStream *f = h->file[0] ? SDL_IOFromFile(h->file, "w") : NULL;
    for (int i = 0; f && i < n; i++) SDL_IOprintf(f, "%s=%d\n", k[i].name, *k[i].value);
    for (int i = 0; f && i < OHB_CONTROLS; i++)          /* only the keys that were changed */
        if (h->input->key[i] != ohb_controls[i].key) SDL_IOprintf(f, "key_%s=%d\n", ohb_controls[i].name, h->input->key[i]);
    if (f) SDL_CloseIO(f);
    ohb_campaign_free(&h->campaign);
}

void ohb_host_begin(OhbHost *h, OhbMenuHost *m, OhbInput *input, const OhbPod *game) {
    h->input = input, h->mission = -1;
    ohb_campaign_load(&h->campaign, game);
    read_settings(h);
    memset(m, 0, sizeof *m);
    m->ctx = h, m->version = "OpenHellbender, its own program";
    m->page = page, m->setting = setting, m->set = set, m->bind = bind, m->save = no_save, m->mission = mission, m->objective = no_objective;
    m->now = now, m->suggest = suggest, m->has = has;
}
