/*
 * config.c - hellbender-recomp.ini persistence for the portable host.
 *
 * Loads [display], [pad] and the mouse's keys in [hellbender] (whose pad= the
 * 32-bit Windows host writes, and which counts where [pad] has none) on
 * startup before chdir(game_dir), lets CLI flags override the active session
 * without clobbering saved values, and writes updated settings back when they
 * are changed: in the settings (settings.c), and by F11 and F12.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "config.h"
#include "controls.h"
#include "os.h"

static char g_ini_path[PATH_MAX];

/* [pad]: what each button does, by controls.h's names, or none. */
static const char *const k_buttons[PAD_BUTTONS] = {
    "a", "b", "x", "y", "lb", "rb", "lt", "rt", "ls", "rs", "up", "down", "left", "right", "back"
};
const int8_t k_pad_usual[PAD_BUTTONS] = {
    [PAD_A] = OHB_FIRE, [PAD_B] = OHB_NEXT_WEAPON, [PAD_X] = OHB_MISSILE_TARGET, [PAD_Y] = OHB_CLOAK,
    [PAD_LB] = OHB_SLOWER, [PAD_RB] = OHB_FASTER, [PAD_LT] = OHB_AFTERBURNER, [PAD_RT] = OHB_FIRE,
    [PAD_LS] = OHB_HEADLIGHT, [PAD_RS] = OHB_LOOK_BACK, [PAD_UP] = OHB_CHANGE_VIEW, [PAD_DOWN] = OHB_NEXT_OBJECTIVE,
    [PAD_LEFT] = OHB_TO_SHIELDS, [PAD_RIGHT] = OHB_TO_WEAPONS, [PAD_BACK] = OHB_MAP,
};
static int button_named(const char *s) {
    for (int b = 0; b < PAD_BUTTONS; b++) if (!strcasecmp(s, k_buttons[b])) return b;
    return -1;
}

int hb_config_parse_res(const char *s, int *w_out, int *h_out) {
    if (!s || !w_out || !h_out) return 0;
    int w = 0, h = 0;
    char sep = 0, extra = 0;
    int n = sscanf(s, " %d%c%d %c", &w, &sep, &h, &extra);
    if (n != 3 || (sep != 'x' && sep != 'X')) return 0;
    if (w < 320 || w > 3840 || h < 200 || h > 2160) return 0;
    if ((w % 4) != 0 || (h % 4) != 0) return 0;
    *w_out = w;
    *h_out = h;
    return 1;
}

int hb_config_valid_scale(const char *s) {
    if (!s) return 0;
    static const char *const k_scales[] = { "sharp", "smooth", "crt", "nearest", "integer" };
    for (unsigned i = 0; i < sizeof k_scales / sizeof *k_scales; i++)
        if (!strcasecmp(s, k_scales[i])) return 1;
    return 0;
}

int hb_config_valid_view(const char *s) {
    return s && (!strcasecmp(s, "auto") || !strcasecmp(s, "classic") || !strcasecmp(s, "direct3d") || !strcasecmp(s, "wide"));
}

/* A word of the settings, in lower case. */
static void set_word(char *out, size_t room, const char *val) {
    size_t i = 0;
    for (; i < room - 1 && val[i]; i++) out[i] = (char)tolower((unsigned char)val[i]);
    out[i] = 0;
}

void hb_config_defaults(hb_config_t *cfg) {
    if (!cfg) return;
    memset(cfg, 0, sizeof *cfg);
    cfg->width = 640;
    cfg->height = 480;
    snprintf(cfg->scale, sizeof cfg->scale, "%s", "sharp");
    cfg->bars_blur = 1;
    cfg->fullscreen = 0;
    snprintf(cfg->view, sizeof cfg->view, "%s", "auto");
    cfg->lines = 0;
    cfg->gpu = 1;
    cfg->antialias = 4;
    snprintf(cfg->textures, sizeof cfg->textures, "%s", "auto");
    cfg->pad_enabled = 1;
    memcpy(cfg->pad_does, k_pad_usual, sizeof cfg->pad_does);
    cfg->mouse = 1;
    cfg->mouse_speed = 100;
}

static void ensure_path(void) {
    if (g_ini_path[0]) return;
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof cwd)) {
        int n = snprintf(g_ini_path, sizeof g_ini_path, "%.*s/hellbender-recomp.ini",
                         (int)(sizeof g_ini_path - 32), cwd);
        if (n > 0 && (size_t)n < sizeof g_ini_path) return;
    }
    snprintf(g_ini_path, sizeof g_ini_path, "%s", "hellbender-recomp.ini");
}

void hb_config_set_path(const char *path) {
    if (!path || !path[0]) { g_ini_path[0] = 0; return; }
    snprintf(g_ini_path, sizeof g_ini_path, "%s", path);
}

const char *hb_config_path(void) {
    ensure_path();
    return g_ini_path;
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    return s;
}

static int parse_bool(const char *v, int def) {
    if (!v || !v[0]) return def;
    if (!strcasecmp(v, "1") || !strcasecmp(v, "true") || !strcasecmp(v, "yes") || !strcasecmp(v, "on")) return 1;
    if (!strcasecmp(v, "0") || !strcasecmp(v, "false") || !strcasecmp(v, "no") || !strcasecmp(v, "off")) return 0;
    return def;
}

int hb_config_load(hb_config_t *cfg) {
    if (!cfg) return 0;
    ensure_path();
    FILE *f = fopen(g_ini_path, "r");
    if (!f) return 0;
    int have_pad = 0;
    char line[512], sec[64] = "";
    while (fgets(line, sizeof line, f)) {
        char *s = trim(line);
        if (!s[0] || s[0] == ';' || s[0] == '#') continue;
        if (s[0] == '[') {
            char *e = strchr(s, ']');
            if (e) {
                *e = 0;
                snprintf(sec, sizeof sec, "%s", trim(s + 1));
            }
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = trim(s);
        char *val = trim(eq + 1);
        if (!strcasecmp(sec, "display")) {
            if (!strcasecmp(key, "resolution")) {
                int w, h;
                if (hb_config_parse_res(val, &w, &h)) cfg->width = w, cfg->height = h;
            } else if (!strcasecmp(key, "scale")) {
                if (hb_config_valid_scale(val)) set_word(cfg->scale, sizeof cfg->scale, val);
            } else if (!strcasecmp(key, "bars")) {
                if (!strcasecmp(val, "blur")) cfg->bars_blur = 1;
                else if (!strcasecmp(val, "black")) cfg->bars_blur = 0;
                else cfg->bars_blur = parse_bool(val, cfg->bars_blur);
            } else if (!strcasecmp(key, "fullscreen")) {
                cfg->fullscreen = parse_bool(val, cfg->fullscreen);
            } else if (!strcasecmp(key, "view")) {
                if (hb_config_valid_view(val)) set_word(cfg->view, sizeof cfg->view, val);
            } else if (!strcasecmp(key, "lines")) {
                int v = atoi(val);
                if (!strcasecmp(val, "window")) cfg->lines = 0;
                else if (v >= 480 && v <= 4320) cfg->lines = v;
            } else if (!strcasecmp(key, "gpu")) {
                cfg->gpu = parse_bool(val, cfg->gpu);
            } else if (!strcasecmp(key, "antialias")) {
                int v = atoi(val);
                if (v == 0 || v == 1 || v == 2 || v == 4 || v == 8) cfg->antialias = v ? v : 1;
            } else if (!strcasecmp(key, "textures")) {
                if (!strcasecmp(val, "auto") || !strcasecmp(val, "game") || !strcasecmp(val, "smooth"))
                    set_word(cfg->textures, sizeof cfg->textures, val);
                else if (*val && strlen(val) < sizeof cfg->textures) snprintf(cfg->textures, sizeof cfg->textures, "%s", val);
            }
        } else if (!strcasecmp(sec, "hellbender") && !strcasecmp(key, "mouse")) {
            cfg->mouse = parse_bool(val, cfg->mouse);
        } else if (!strcasecmp(sec, "hellbender") && !strcasecmp(key, "mouse_look")) {
            cfg->mouse_look = parse_bool(val, cfg->mouse_look);
        } else if (!strcasecmp(sec, "hellbender") && !strcasecmp(key, "mouse_invert")) {
            cfg->mouse_invert = parse_bool(val, cfg->mouse_invert);
        } else if (!strcasecmp(sec, "hellbender") && !strcasecmp(key, "mouse_speed")) {
            int v = atoi(val);
            if (v) cfg->mouse_speed = v < 25 ? 25 : v > 400 ? 400 : v;
        } else if (!strcasecmp(sec, "hellbender") && !strcasecmp(key, "menus")) {
            if (!strcasecmp(val, "new") || !strcasecmp(val, "original")) cfg->old_menus = !strcasecmp(val, "original");
        } else if (!strcasecmp(sec, "pad") && !strcasecmp(key, "invert")) {
            cfg->pad_invert = parse_bool(val, cfg->pad_invert);
        } else if (!strcasecmp(sec, "pad") && button_named(key) >= 0) {
            int does = ohb_control_named(val);
            if (does >= 0 || !strcasecmp(val, "none")) cfg->pad_does[button_named(key)] = (int8_t)does;
        } else if (!strcasecmp(sec, "pad") || (!have_pad && !strcasecmp(sec, "hellbender"))) {
            if (!strcasecmp(key, "pad") || !strcasecmp(key, "enabled")) {
                cfg->pad_enabled = parse_bool(val, cfg->pad_enabled);
                if (!strcasecmp(sec, "pad")) have_pad = 1;  /* [hellbender] is a fallback */
            }
        }
    }
    fclose(f);
    fprintf(stderr, "[config] loaded %s (%dx%d, scale=%s, bars=%s, fullscreen=%d, pad=%d)\n",
            g_ini_path, cfg->width, cfg->height, cfg->scale,
            cfg->bars_blur ? "blur" : "black", cfg->fullscreen, cfg->pad_enabled);
    return 1;
}

/* A line of any length, its newline included, in *line (freed by the
 * caller); 0 at the end. */
static int read_line(char **line, size_t *room, FILE *f) {
    size_t n = 0;
    for (;;) {
        if (*room - n < 128) {
            char *more = realloc(*line, *room + 256);
            if (!more) return 0;
            *line = more, *room += 256;
        }
        if (!fgets(*line + n, (int)(*room - n), f)) return n != 0;
        n += strlen(*line + n);
        if (n && (*line)[n - 1] == '\n') return 1;
    }
}

/* The keys that are this host's, by section. The other host's settings,
 * comments and unknown keys stay. */
enum { SEC_DISPLAY = 1, SEC_PAD = 2, SEC_HELLBENDER = 4 };
static int section_of(const char *name) {
    return !strcasecmp(name, "display") ? SEC_DISPLAY : !strcasecmp(name, "pad") ? SEC_PAD
         : !strcasecmp(name, "hellbender") ? SEC_HELLBENDER : 0;
}
static int is_ours(int section, const char *key) {
    static const struct { int section; const char *key; } ours[] = {
        { SEC_DISPLAY, "resolution" }, { SEC_DISPLAY, "scale" }, { SEC_DISPLAY, "bars" }, { SEC_DISPLAY, "fullscreen" },
        { SEC_DISPLAY, "view" }, { SEC_DISPLAY, "lines" }, { SEC_DISPLAY, "gpu" }, { SEC_DISPLAY, "antialias" },
        { SEC_DISPLAY, "textures" },
        { SEC_PAD, "pad" }, { SEC_PAD, "enabled" }, { SEC_PAD, "invert" },
        { SEC_HELLBENDER, "mouse" }, { SEC_HELLBENDER, "mouse_look" }, { SEC_HELLBENDER, "mouse_invert" },
        { SEC_HELLBENDER, "mouse_speed" }, { SEC_HELLBENDER, "menus" },
    };
    if (section == SEC_PAD && button_named(key) >= 0) return 1;
    for (unsigned i = 0; i < sizeof ours / sizeof *ours; i++)
        if (ours[i].section == section && !strcasecmp(ours[i].key, key)) return 1;
    return 0;
}
/* Each set once, even if an older INI has a section twice. */
static void write_section(FILE *f, int section, const hb_config_t *cfg) {
    if (section == SEC_DISPLAY) {
        char lines[16] = "window";
        if (cfg->lines) snprintf(lines, sizeof lines, "%d", cfg->lines);
        fprintf(f, "[display]\nresolution=%dx%d\nscale=%s\nbars=%s\nfullscreen=%d\nview=%s\nlines=%s\ngpu=%d\nantialias=%d\ntextures=%s\n",
                cfg->width, cfg->height, cfg->scale[0] ? cfg->scale : "sharp",
                cfg->bars_blur ? "blur" : "black", cfg->fullscreen != 0,
                cfg->view[0] ? cfg->view : "auto", lines, cfg->gpu != 0, cfg->antialias,
                cfg->textures[0] ? cfg->textures : "auto");
    } else if (section == SEC_PAD) {
        fprintf(f, "[pad]\npad=%d\ninvert=%d\n", cfg->pad_enabled != 0, cfg->pad_invert != 0);
        for (int b = 0; b < PAD_BUTTONS; b++)
            fprintf(f, "%s=%s\n", k_buttons[b], cfg->pad_does[b] >= 0 ? ohb_controls[cfg->pad_does[b]].name : "none");
    } else
        fprintf(f, "[hellbender]\nmouse=%d\nmouse_look=%d\nmouse_invert=%d\nmouse_speed=%d\nmenus=%s\n",
                cfg->mouse != 0, cfg->mouse_look != 0, cfg->mouse_invert != 0, cfg->mouse_speed, cfg->old_menus ? "original" : "new");
}

static int update_ini(FILE *in, FILE *out, const hb_config_t *cfg) {
    char *line = NULL;
    size_t capacity = 0;
    int section = 0, written = 0;
    while (in && read_line(&line, &capacity, in)) {
        char *copy = strdup(line);
        if (!copy) { free(line); return 0; }
        char *s = trim(copy), *end;
        int keep = 1;
        if (*s == '[' && (end = strchr(s, ']'))) {
            *end = 0;
            s = trim(s + 1);
            section = section_of(s);
            if (section && !(written & section)) {
                write_section(out, section, cfg);
                written |= section;
                keep = 0;
            }
        } else if (section && (end = strchr(s, '='))) {
            *end = 0;
            keep = !is_ours(section, trim(s));
        }
        free(copy);
        if (keep) fputs(line, out);
    }
    free(line);
    if (in && (!feof(in) || ferror(in))) return 0;
    for (int k = SEC_DISPLAY; k <= SEC_HELLBENDER; k *= 2) {
        if (written & k) continue;
        if (in || k != SEC_DISPLAY) fputc('\n', out);
        write_section(out, k, cfg);
    }
    return !ferror(out);
}

int hb_config_save(const hb_config_t *cfg) {
    if (!cfg) return 0;
    ensure_path();
    char tmp[PATH_MAX + 16], target[PATH_MAX];
    const char *path = realpath(g_ini_path, target) ? target : g_ini_path;
    FILE *in = fopen(path, "r");
    if (!in && errno != ENOENT) goto failed;
    snprintf(tmp, sizeof tmp, "%s.tmp.XXXXXX", path);
    int fd = mkstemp(tmp);
    FILE *out = fd < 0 ? NULL : fdopen(fd, "w");
    if (!out) {
        if (in) fclose(in);
        if (fd >= 0) { close(fd); unlink(tmp); }
        goto failed;
    }
#ifndef _WIN32
    struct stat st;
    if (in && !fstat(fileno(in), &st)) fchmod(fd, st.st_mode & 0777);
#endif
    int ok = update_ini(in, out, cfg);
    if (in) fclose(in);
    if (fclose(out) || !ok || os_replace(tmp, path)) {
        unlink(tmp);
        goto failed;
    }
    fprintf(stderr, "[config] saved %s (%dx%d, scale=%s, bars=%s, fullscreen=%d, pad=%d)\n",
            g_ini_path, cfg->width, cfg->height, cfg->scale,
            cfg->bars_blur ? "blur" : "black", cfg->fullscreen, cfg->pad_enabled);
    return 1;
failed:
    fprintf(stderr, "[config] cannot update %s\n", g_ini_path);
    return 0;
}
