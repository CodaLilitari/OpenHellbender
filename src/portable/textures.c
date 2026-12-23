/*
 * textures.c - the game's textures on the graphics card, and packs of bigger
 * pictures for them (docs/textures.md).
 *
 * The game loads every texture for Direct3D into one of its slots, 64 x 64
 * texels, and keeps the file's name beside it (0x4038B0, 0x4039F0). So a pack
 * goes by those names: NAME.png for NAME.RAW. 16 of the 256 colours are a
 * world's own and 16 its sky's, so a folder in the pack may be for one level
 * (HOTH2/NAME.png) or for a world, which is all the levels with its palette.
 * pcrecomp shows the picture in the texture's place (hle_d3d_texture_picture).
 * Only the graphics card draws them: the game's own picture, its data and the
 * replays' logs are the same with a pack and without.
 */
#include <SDL3/SDL.h>
#include <ctype.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp_types.h"
#include "win32hle.h"

#include "os.h"
#include "pack.h"
#include "textures.h"

/* The game's slots (symbols/hellbender_retail.csv). */
#define SLOT_COUNT   0x5002B4u
#define SLOT_NOW     0x5002ACu       /* the one that is being loaded */
#define SLOT_NAMES   0x51852Cu       /* 20 bytes each */
#define SLOT_SURFACE 0x51EE50u
#define TEXELS       0x51FED8u       /* the last one loaded: 64 rows of 64, 0 where it is see-through */
#define TEXEL_SIZE   0x5D29E0u
#define LEVEL_RAW    0x666CDCu       /* the level's heights, as its .LVL names them: always the level's own name */
#define LEVEL_ACT    0x666D2Cu       /* and its palette: the world */

enum { SLOTS = 1024, LARGEST = 1024 /* 16 pixels for a texel */, KEPT = 256 << 20 };

enum { UNREAD, ASKED, READ, BROKEN };
typedef struct {                     /* one of the pack's */
    int state, w, h;
    uint32_t *px;                    /* 0xAARRGGBB */
    unsigned used;                   /* the frame it was last put up in */
    uint8_t holes[OHB_PACK_HOLES];   /* where the game's texture is see-through */
} picture_t;

typedef struct {
    char name[20], level[20], world[20];         /* in small letters, without their endings */
    uint32_t surface;
    picture_t *want;
    int shown;
    uint8_t holes[OHB_PACK_HOLES];
} slot_t;

static char g_folder[PATH_MAX];
static int g_wait;
static OhbPack g_pack;
static picture_t *g_pic;             /* each of the pack's */
static int g_npic;
static slot_t g_slot[SLOTS];
static unsigned g_frame = 1;

/* ---- the readers ----
 * All of a picture but its state belongs to the thread that reads it while it
 * is ASKED, and to the game's otherwise. */
static SDL_Mutex *g_lock;
static SDL_Condition *g_more, *g_idle;
static picture_t **g_queue;          /* the last one asked for is read first: it is in sight */
static int g_nqueue, g_reading, g_nthread, g_read;
static size_t g_bytes;
static void lock(void)   { if (g_lock) SDL_LockMutex(g_lock); }
static void unlock(void) { if (g_lock) SDL_UnlockMutex(g_lock); }

static void small(char *out, size_t room, uint32_t from, size_t most) {   /* a file's name in the game's memory, without its ending */
    size_t n = 0;
    for (; n < room - 1 && n < most; n++) {
        char c = (char)MEM8(from + (uint32_t)n);
        if (!c || c == '.') break;
        out[n] = (char)tolower((unsigned char)c);
    }
    out[n] = 0;
}

static void read_one(picture_t *p) {                     /* without the lock */
    static int said;
    const char *why;
    const int n = (int)(p - g_pic);
    p->px = ohb_pack_read(&g_pack, n, p->holes, LARGEST, &p->w, &p->h, &why);
    if (!p->px && said < 20) said++, fprintf(stderr, "[textures] %s: %s\n", g_pack.picture[n].file, why);
}
static void done(picture_t *p) {                         /* with it */
    p->state = p->px ? READ : BROKEN;
    if (p->px) g_bytes += (size_t)p->w * (size_t)p->h * 4;
    g_read++;
}
static int SDLCALL reader(void *arg) {
    (void)arg;
    SDL_LockMutex(g_lock);
    for (;;) {
        while (!g_nqueue) SDL_WaitCondition(g_more, g_lock);
        picture_t *p = g_queue[--g_nqueue];
        g_reading++;
        SDL_UnlockMutex(g_lock);
        read_one(p);
        SDL_LockMutex(g_lock);
        done(p);
        if (!--g_reading) SDL_SignalCondition(g_idle);
    }
    return 0;
}

/* ---- a slot's picture ---- */
static picture_t *find(const slot_t *s) {
    if (!strcmp(s->name, "shadow")) return NULL;         /* the ship's: the game draws it anew for each frame (0x4304DB) */
    const int n = ohb_pack_find(&g_pack, s->name, s->level, s->world);
    return n >= 0 && n < g_npic ? &g_pic[n] : NULL;
}
/* The least recently used of those no slot has go, once there are many. */
static void make_room(void) {
    while (g_bytes > KEPT) {
        picture_t *old = NULL;
        for (int i = 0; i < g_npic; i++) {
            picture_t *p = &g_pic[i];
            int held = p->state != READ || p->used == g_frame;
            for (int k = 0; k < SLOTS && !held; k++) held = g_slot[k].want == p;
            if (!held && (!old || p->used < old->used)) old = p;
        }
        if (!old) return;
        g_bytes -= (size_t)old->w * (size_t)old->h * 4;
        free(old->px);
        old->px = NULL, old->state = UNREAD;
    }
}
static void show(slot_t *s) {
    picture_t *p = s->want;
    if (!p || s->shown) return;
    lock();
    if (p->state == UNREAD) {
        memcpy(p->holes, s->holes, sizeof p->holes);
        if (g_wait || !g_nthread) read_one(p), done(p);
        else p->state = ASKED, g_queue[g_nqueue++] = p, SDL_SignalCondition(g_more);
    }
    int ready = p->state == READ;
    unlock();
    if (!ready) return;
    p->used = g_frame, s->shown = 1;
    hle_d3d_texture_picture(s->surface, p->px, p->w, p->h);
}
static void on_load(uint32_t surface) {                  /* the game has just put a texture into a slot */
    uint32_t n = MEM32(SLOT_NOW), size = MEM32(TEXEL_SIZE);
    if (n >= SLOTS || MEM32(SLOT_SURFACE + 4 * n) != surface) return;
    slot_t *s = &g_slot[n];
    small(s->name, sizeof s->name, SLOT_NAMES + 20 * n, 20);
    small(s->level, sizeof s->level, LEVEL_RAW, 20);
    small(s->world, sizeof s->world, LEVEL_ACT, 20);
    s->surface = surface, s->shown = 0;
    memset(s->holes, 0, sizeof s->holes);
    if (size >= 1 && size <= 64)
        for (uint32_t i = 0; i < 64 * 64; i++)
            if (!MEM8(TEXELS + (i / 64 * size / 64) * 64 + i % 64 * size / 64)) s->holes[i >> 3] |= (uint8_t)(1 << (i & 7));
    s->want = find(s);
    show(s);
}
void textures_frame(void) {
    static int seen;
    g_frame++;
    lock();
    int now = g_read;
    unlock();
    if (now == seen) return;
    seen = now;
    for (uint32_t k = 0; k < SLOTS; k++)
        if (g_slot[k].want && !g_slot[k].shown && MEM32(SLOT_SURFACE + 4 * k) == g_slot[k].surface) show(&g_slot[k]);
    lock();
    make_room();
    unlock();
}

/* ---- the packs ---- */
static void let_go(void) {                               /* of the pack in use */
    lock();
    g_nqueue = 0;
    while (g_reading) SDL_WaitCondition(g_idle, g_lock);
    unlock();
    for (int k = 0; k < SLOTS; k++) {
        if (g_slot[k].shown) hle_d3d_texture_picture(g_slot[k].surface, NULL, 0, 0);
        g_slot[k].want = NULL, g_slot[k].shown = 0;
    }
    for (int i = 0; i < g_npic; i++) free(g_pic[i].px);
    free(g_pic), free(g_queue);
    ohb_pack_close(&g_pack);
    g_pic = NULL, g_queue = NULL, g_npic = 0, g_bytes = 0;
}
static int open_pack(const char *name) {
    char folder[PATH_MAX * 2];
    if (strchr(name, '/') || strchr(name, '\\')) snprintf(folder, sizeof folder, "%s", name);
    else snprintf(folder, sizeof folder, "%s/%s", g_folder, name);
    if (!*name || !ohb_pack_open(&g_pack, folder)) return 0;
    g_pic = calloc((size_t)g_pack.pictures + 1, sizeof *g_pic), g_queue = calloc((size_t)g_pack.pictures + 1, sizeof *g_queue);
    g_npic = g_pic && g_queue ? g_pack.pictures : 0;
    fprintf(stderr, "[textures] %s: %d pictures\n", g_pack.folder, g_npic);
    return 1;
}
int textures_use(const char *name) {
    int game = !strcmp(name, "game"), pack = !game && strcmp(name, "smooth"), ok = 1;
    let_go();
    if (pack) ok = open_pack(name);
    if (!ok) fprintf(stderr, "[textures] there is no pack %s\n", g_pack.folder);
    if (g_npic && !g_wait && !g_nthread) {
        g_lock = SDL_CreateMutex(), g_more = SDL_CreateCondition(), g_idle = SDL_CreateCondition();
        int most = SDL_GetNumLogicalCPUCores() / 2;
        for (int i = 0; g_lock && g_more && g_idle && i < (most < 1 ? 1 : most > 4 ? 4 : most); i++) {
            SDL_Thread *t = SDL_CreateThread(reader, "textures", NULL);
            if (t) SDL_DetachThread(t), g_nthread++;
        }
    }
    hle_d3d_texture_smooth(!game);
    for (uint32_t k = 0; k < SLOTS && g_npic; k++) {     /* the ones loaded already */
        slot_t *s = &g_slot[k];
        if (!s->surface || MEM32(SLOT_SURFACE + 4 * k) != s->surface) continue;
        s->want = find(s);
        show(s);
    }
    return ok;
}
const char *textures_usual(void) {
    char path[PATH_MAX * 2];
    SDL_PathInfo info;
    snprintf(path, sizeof path, "%s/hd", g_folder);
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY ? "hd" : "smooth";
}
void textures_init(const char *folder, int wait) {
    snprintf(g_folder, sizeof g_folder, "%s", folder);
    g_wait = wait;
    hle_d3d_texture_load_hook = on_load;
}

int textures_packs(char (*name)[TEXTURES_NAME], int max) { return ohb_packs(g_folder, name, max); }
