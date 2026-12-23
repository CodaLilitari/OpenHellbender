/*
 * menu_pictures.c - each screen of the menus in a picture, to look at: with
 * the made-up program of menu_made_up.h, on SDL's software renderer.
 *
 *   menu_pictures FOLDER WIDTHxHEIGHT [--game DIR] [--behind FILE.bmp] [--only NAME] [--pad]
 *
 * --game: the emblem and the briefings from there. The pictures then have the
 * game's art in them (AGENTS.md: not into the repository).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_sdl.h"
#include "emblem.h"
#include "menu_made_up.h"

static SDL_Renderer *g_ren;
static SDL_Surface *g_surface;
static SDL_Texture *g_behind;
static const char *g_folder, *g_only;
static OhbMenu g_m;
static double g_t;

static void shoot(const char *name) {
    char path[1024];
    if (g_only && strcmp(g_only, name)) return;
    for (int i = 0; i < 40; i++) {                       /* till everything has come to rest */
        const OhbCanvas *c = ui_sdl_begin(g_ren, g_surface->w, g_surface->h);
        SDL_SetRenderDrawColor(g_ren, 60, 70, 80, 255);
        SDL_RenderClear(g_ren);
        if (!c) { fprintf(stderr, "%s\n", SDL_GetError()); exit(1); }
        if (g_m.kind != OHB_MENU_TITLE && g_behind && i == 39) {
            float w = (float)g_surface->w, h = (float)g_surface->h, bw = h * 4 / 3;
            SDL_FRect at = { (w - bw) / 2, 0, bw, h };
            ui_sdl_backdrop(g_behind, &at, 1);
        }
        ohb_menu_draw(&g_m, c, g_t += 0.1);
        ui_sdl_end();
    }
    SDL_RenderPresent(g_ren);
    snprintf(path, sizeof path, "%s/%s_%dx%d.bmp", g_folder, name, g_surface->w, g_surface->h);
    if (!SDL_SaveBMP(g_surface, path)) fprintf(stderr, "%s: %s\n", path, SDL_GetError());
}
static void key(OhbKey k, int times) { while (times--) ohb_menu_key(&g_m, k, g_m.with); }

int main(int argc, char **argv) {
    int w = 0, h = 0, pad = 0;
    const char *game = NULL, *behind = NULL;
    if (argc < 3 || sscanf(argv[2], "%dx%d", &w, &h) != 2 || w < 64 || h < 64) {
        fprintf(stderr, "menu_pictures FOLDER WIDTHxHEIGHT [--game DIR] [--behind FILE.bmp] [--only NAME] [--pad]\n");
        return 2;
    }
    g_folder = argv[1];
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--game") && i + 1 < argc) game = argv[++i];
        else if (!strcmp(argv[i], "--behind") && i + 1 < argc) behind = argv[++i];
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) g_only = argv[++i];
        else if (!strcmp(argv[i], "--pad")) pad = 1;
    }
    g_surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
    g_ren = g_surface ? SDL_CreateSoftwareRenderer(g_surface) : NULL;
    if (!g_ren) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    OhbPod pod;
    char path[1024];
    snprintf(path, sizeof path, "%s/system/GAME.POD", game ? game : ".");
    int have = game && ohb_pod_open(&pod, path);
    ohb_campaign_load(&g_made_campaign, have ? &pod : NULL);
    if (have) ohb_pod_close(&pod);
    snprintf(path, sizeof path, "%s/system/STARTUP.POD", game ? game : ".");
    if (game && ohb_pod_open(&pod, path)) {
        size_t n;
        int pw, ph, cw, ch;
        uint8_t *file = ohb_pod_read(&pod, "ui/splash.bmp", &n);
        uint32_t *all = file ? ohb_bmp(file, n, &pw, &ph) : NULL, *e = all ? ohb_cut_out(all, pw, ph, &cw, &ch) : NULL;
        for (int k = 0; e && k < 3; k++) {
            ui_sdl_picture(OHB_PICTURE_EMBLEM, e, cw << k, ch << k);
            uint32_t *next = k < 2 ? ohb_double(e, cw << k, ch << k) : NULL;
            free(e), e = next;
        }
        free(all), free(file);
        ohb_pod_close(&pod);
    }
    if (behind) {
        SDL_Surface *s = SDL_LoadBMP(behind);
        g_behind = s ? SDL_CreateTextureFromSurface(g_ren, s) : NULL;
    }
    g_m.with = pad ? OHB_WITH_PAD : OHB_WITH_KEYS;
    ohb_menu_open(&g_m, &g_made_up, OHB_MENU_TITLE), shoot("title");
    key(OHB_KEY_DOWN, 1), key(OHB_KEY_CHOOSE, 1), key(OHB_KEY_DOWN, 1), key(OHB_KEY_RIGHT, 9), shoot("new");
    key(OHB_KEY_BACK, 1), key(OHB_KEY_DOWN, 1), key(OHB_KEY_CHOOSE, 1), key(OHB_KEY_DOWN, 1), shoot("load");
    key(OHB_KEY_BACK, 1), key(OHB_KEY_DOWN, 3), key(OHB_KEY_CHOOSE, 1), shoot("settings");
    static const char *const pages[] = { "game", "picture", "sound", "controls", "keys" };
    for (int i = 1; i < 5; i++) {
        key(OHB_KEY_TAB, 1);
        if (i == 1) key(OHB_KEY_DOWN, 2);
        shoot(pages[i]);
        if (i == 4) key(OHB_KEY_DOWN, 12), shoot("keys_below"), key(OHB_KEY_CHOOSE, 1), shoot("keys_waiting"), key(OHB_KEY_BACK, 1);
        if (i == 1) key(OHB_KEY_UP, 2);
    }
    ohb_menu_open(&g_m, &g_made_up, OHB_MENU_PAUSE), shoot("pause");
    key(OHB_KEY_DOWN, 1), key(OHB_KEY_CHOOSE, 1), key(OHB_KEY_CHOOSE, 1), shoot("save_name");
    key(OHB_KEY_BACK, 1), key(OHB_KEY_DOWN, 1), key(OHB_KEY_CHOOSE, 1), shoot("replace");
    key(OHB_KEY_BACK, 2), key(OHB_KEY_DOWN, 3), key(OHB_KEY_CHOOSE, 1), shoot("leave");
    return 0;
}
