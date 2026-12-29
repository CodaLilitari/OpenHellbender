/* options.c - see app.h: where the game is, and what the command line asks for (main.c has the list) */
#include "app.h"
#include "local_file.h"

#include <string.h>

/* ---- the game's files */
static int archive(OhbPod *pod, const char *folder, const char *name, const char *expected) {
    static const char *const in[] = { "", "system/", "SYSTEM/", "data/", "DATA/" };
    char path[1024], other[32];
    for (int k = 0; k < 2; k++) {
        SDL_strlcpy(other, name, sizeof other);
        if (k) SDL_strlwr(other);
        for (size_t i = 0; i < SDL_arraysize(in); i++) {
            int n = SDL_snprintf(path, sizeof path, "%s/%s%s", folder, in[i], other);
            if (n < 0 || (size_t)n >= sizeof path || !ohb_pod_open_file(pod, ohb_open_local(path))) continue;
            const OhbPodEntry *found = ohb_pod_find(pod, expected);
            if (found && found->size) return 1;
            ohb_pod_close(pod);
        }
    }
    return 0;
}
/* The folder that was named, else this one, the program's, and one called game beside either. */
int app_find_game(App *a) {
    const char *base = SDL_GetBasePath();
    char beside[1024], mine[1024];
    SDL_snprintf(mine, sizeof mine, "%s", base ? base : ".");
    SDL_snprintf(beside, sizeof beside, "%s/game", mine);
    const char *const all[] = { ".", "game", mine, beside };
    const char *const *folder = a->args.game ? &a->args.game : all;
    for (int i = 0; i < (a->args.game ? 1 : 4); i++) {
        if (!*folder[i] || !archive(&a->game, folder[i], "GAME.POD", "MORBOS.LVL")) continue;
        if (archive(&a->startup, folder[i], "STARTUP.POD", "SPLASH.BMP")) {
            SDL_strlcpy(a->folder, folder[i], sizeof a->folder);
            return 1;
        }
        ohb_pod_close(&a->game);                         /* a partial install must not hide a good one */
    }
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
int app_options(Args *a, int argc, char **argv) {
    int other = 0;
    for (int i = 1; i < argc; i++) {
        const char *k = argv[i], *s = i + 1 < argc ? argv[i + 1] : NULL;
        int ok = 1;
        #define IS(name) (!strcmp(k, name) && s && ++i)
        if (!strcmp(k, "--agent")) { a->agent = 1; continue; }
        if (!strcmp(k, "--state-only")) { a->state_only = 1; continue; }
        if (IS("--mission")) {
            char *end;
            const long n = SDL_strtol(s, &end, 10);
            if (*end || n < 1 || n > OHB_LEVELS) { SDL_Log("--mission needs 1 to %d", OHB_LEVELS); return 0; }
            a->mission = (int)n;
            continue;
        }
        if (strcmp(k, "--game") && strcmp(k, "--difficulty") && strcmp(k, "--view") && strcmp(k, "--display") &&
            strcmp(k, "--size") && strcmp(k, "--textures") && strcmp(k, "--picture") && strcmp(k, "--antialias")) other = 1;
        if (!strcmp(k, "--check-game")) { a->check_game = 1; continue; }
        if (!strcmp(k, "--display")) { a->display = 1; continue; }
        if (!strcmp(k, "--teams")) { a->teams = 1; continue; }
        if (!strcmp(k, "--together")) { a->together = 1; continue; }
        if (!strcmp(k, "--internet")) { a->internet = 1; continue; }
        if (!strcmp(k, "--autopilot")) { a->autopilot = 1; continue; }
        if (IS("--game")) a->game = s;
        else if (IS("--level")) a->level = s;
        else if (IS("--load")) a->load = s;
        else if (IS("--shot")) a->shot = s;
        else if (IS("--wav")) a->wav = s;
        else if (IS("--film")) a->film = s;
        else if (IS("--frames")) a->frames = s;
        else if (IS("--scene")) a->scene = !strcmp(s, "leaves") ? OHB_LEAVES : OHB_ARRIVES;
        else if (IS("--size")) ok = SDL_sscanf(s, "%dx%d", &a->w, &a->h) == 2 && a->w >= 64 && a->h >= 64 && a->w <= 16384 && a->h <= 16384;
        else if (IS("--sight")) a->sight = (float)SDL_atof(s);
        else if (IS("--antialias")) a->antialias = SDL_atoi(s);
        else if (IS("--textures")) a->textures = s;
        else if (IS("--picture")) {
            if (!strcmp(s, "original")) a->picture = OHB_PICTURE_ORIGINAL;
            else if (!strcmp(s, "clear")) a->picture = OHB_PICTURE_CLEAR;
            else if (!strcmp(s, "lifted")) a->picture = OHB_PICTURE_LIFTED;
            else ok = 0;
        }
        else if (IS("--cinematics")) {
            if (!strcmp(s, "original")) a->cinematics = OHB_FILM_ORIGINAL;
            else if (!strcmp(s, "enhanced")) a->cinematics = OHB_FILM_ENHANCED;
            else if (!strcmp(s, "remastered")) a->cinematics = OHB_FILM_REMASTERED;
            else ok = 0;
        }
        else if (IS("--film-pack")) a->film_pack = s, ok = s[0] != 0;
        else if (IS("--audio")) ok = (a->hd_audio = !strcmp(s, "hd")) || !strcmp(s, "original");
        else if (IS("--sound-pack")) a->sound_pack = s, ok = s[0] != 0;
        else if (IS("--tall")) a->tall = (float)SDL_atof(s);
        else if (IS("--run")) {
            char *end;
            a->run = (float)SDL_strtod(s, &end);
            ok = end != s && !*end && a->run > 0 && a->run * STEPS < (float)SDL_MAX_SINT32;
        }
        else if (IS("--hold")) ok = hold(a, s);
        else if (IS("--view")) a->view = !strcmp(s, "behind") ? OHB_FROM_BEHIND : OHB_FROM_SHIP, a->instruments = strcmp(s, "cockpit") ? OHB_DISPLAY : OHB_COCKPIT;
        else if (IS("--difficulty")) a->difficulty = SDL_atoi(s), ok = a->difficulty >= 0 && a->difficulty <= 3;
        else if (IS("--start")) ok = a->placed = numbers(s, a->start, 4);
        else if (IS("--map")) a->map = SDL_atoi(s), ok = a->map >= 8 && a->map <= OHB_CELLS;
        else if (IS("--objective")) a->objective = SDL_atoi(s);
        else if (IS("--host")) a->host = s;
        else if (IS("--serve")) a->serve = s;
        else if (IS("--join")) a->join = s;
        else if (IS("--port")) a->port = SDL_atoi(s), ok = a->port > 0 && a->port < 65536;
        else if (IS("--name")) a->name = s;
        else if (IS("--ship")) a->looks = SDL_atoi(s), ok = a->looks >= 1 && a->looks <= OHB_LOOKS;
        else if (IS("--bots")) a->bots = SDL_atoi(s), ok = a->bots >= 0 && a->bots < OHB_PILOTS;
        else if (IS("--skill")) a->skill = SDL_atoi(s), ok = a->skill >= 0 && a->skill <= 3;
        else if (IS("--kills")) a->kills = SDL_atoi(s), ok = a->kills >= 0;
        else if (IS("--minutes")) a->minutes = SDL_atoi(s), ok = a->minutes >= 0;
        else if (IS("--at")) ok = a->elsewhere = numbers(s, a->at, 3);
        else if (IS("--look")) ok = numbers(s, a->look, 3);
        else ok = 0;
        if (!ok) { SDL_Log("What is %s %s?", k, s ? s : ""); return 0; }
    }
    if (!a->agent && (a->mission || a->state_only)) { SDL_Log("--mission and --state-only require --agent"); return 0; }
    if (a->agent && (other || a->w > 3840 || a->h > 2160)) {
        SDL_Log("--agent accepts only campaign and display settings up to 3840x2160"); return 0;
    }
    if (a->film_pack && a->cinematics >= 0 && a->cinematics != OHB_FILM_REMASTERED) {
        SDL_Log("--film-pack needs Remastered cinematics"); return 0;
    }
    if (a->film_pack) a->cinematics = OHB_FILM_REMASTERED;
    if (a->sound_pack && a->hd_audio == 0) { SDL_Log("--sound-pack conflicts with --audio original"); return 0; }
    if (a->frames && (a->film || a->run <= 0)) { SDL_Log("--frames needs a timed flight or scene"); return 0; }
    if (a->wav && !a->film && a->run <= 0) { SDL_Log("--wav needs --run or --film"); return 0; }
    if (a->serve && (a->film || a->shot || a->wav || a->frames)) { SDL_Log("A dedicated server cannot capture audio or pictures"); return 0; }
    return 1;
}
