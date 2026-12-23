/*
 * main.c - OpenHellbender's own program: the player's game files, and no
 * HELLBEND.EXE (docs/standalone.md).
 */
#include "angle.h"
#include "draw.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *game, *level, *shot;
    int   w, h, frames, eye;
    OhbDrawOptions draw;
    OhbCamera camera;
} Args;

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

static int numbers(const char *s, float *out, int n) {
    for (int i = 0; i < n; i++) {
        char *end;
        out[i] = (float)SDL_strtod(s, &end);
        if (end == s || (i + 1 < n && *end != ',')) return 0;
        s = end + 1;
    }
    return 1;
}
static void axes(OhbCamera *c, float pitch, float bank, float heading) {   /* in degrees, as the game's */
    const float turn = 65536.0f / 360.0f;
    const OhbMatrix m = ohb_axes((uint32_t)(int32_t)(pitch * turn), (uint32_t)(int32_t)(bank * turn), (uint32_t)(int32_t)(heading * turn));
    const OhbVec3 *const row[3] = { &m.x, &m.y, &m.z };
    float *const to[3] = { c->right, c->up, c->ahead };
    for (int i = 0; i < 3; i++) to[i][0] = (float)row[i]->x / 65536.0f, to[i][1] = (float)row[i]->y / 65536.0f, to[i][2] = (float)row[i]->z / 65536.0f;
}

static int options(Args *a, int argc, char **argv) {
    float v[3];
    for (int i = 1; i < argc; i++) {
        const char *k = argv[i], *s = i + 1 < argc ? argv[i + 1] : NULL;
        #define IS(name) (!strcmp(k, name) && s && ++i)
        if (IS("--game")) a->game = s;
        else if (IS("--level")) a->level = s;
        else if (IS("--shot")) a->shot = s;
        else if (IS("--size")) { if (SDL_sscanf(s, "%dx%d", &a->w, &a->h) != 2) return 0; }
        else if (IS("--sight")) a->draw.sight = (float)SDL_atof(s);
        else if (IS("--antialias")) a->draw.antialias = SDL_atoi(s);
        else if (IS("--tall")) a->camera.tall = (float)SDL_atof(s);
        else if (IS("--at")) {
            if (!numbers(s, v, 3)) return 0;
            for (int j = 0; j < 3; j++) a->camera.at[j] = (int32_t)(v[j] * 65536.0f);
            a->eye = 1;
        } else if (IS("--look")) { if (!numbers(s, v, 3)) return 0; axes(&a->camera, v[0], v[1], v[2]); }
        else { SDL_Log("What is %s?", k); return 0; }
    }
    return 1;
}

int main(int argc, char **argv) {
    static OhbWorld world;
    OhbPod game, startup;
    const char *missing = "";
    Args a = { ".", "MORBOS", NULL, 1280, 720, 0, 0, { 1.0f, 4, 0 }, { { 0 }, { 0 }, { 0 }, { 0 }, 1.0f } };
    axes(&a.camera, 0, 0, 0);
    if (!options(&a, argc, argv)) return 2;
    if (!archive(&game, a.game, "GAME.POD")) { SDL_Log("No GAME.POD in %s", a.game); return 1; }
    archive(&startup, a.game, "STARTUP.POD");
    if (!ohb_world_load(&world, &game, &startup, a.level, &missing)) { SDL_Log("%s: no .%s", a.level, missing); return 1; }
    if (!SDL_Init(SDL_INIT_VIDEO)) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    SDL_GPUDevice *dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!dev) { SDL_Log("No graphics card: %s", SDL_GetError()); return 1; }
    OhbDraw *draw = ohb_draw_open(dev, &a.draw);
    if (!draw) { SDL_Log("The graphics card cannot: %s", SDL_GetError()); return 1; }
    Uint64 t = SDL_GetTicksNS();
    if (!ohb_draw_level(draw, &world)) { SDL_Log("%s: %s", a.level, SDL_GetError()); return 1; }
    SDL_Log("%s: %.1f ms", a.level, (double)(SDL_GetTicksNS() - t) / 1e6);
    if (a.shot) {
        t = SDL_GetTicksNS();
        SDL_Surface *s = ohb_draw_picture(draw, &world, &a.camera, a.w, a.h) ? ohb_draw_read(draw) : NULL;
        SDL_Log("picture: %.1f ms", (double)(SDL_GetTicksNS() - t) / 1e6);
        if (!s || !SDL_SavePNG(s, a.shot)) { SDL_Log("no picture: %s", SDL_GetError()); return 1; }
        SDL_DestroySurface(s);
    }
    ohb_draw_close(draw);
    SDL_DestroyGPUDevice(dev);
    ohb_world_free(&world), ohb_pod_close(&game), ohb_pod_close(&startup);
    SDL_Quit();
    return 0;
}
