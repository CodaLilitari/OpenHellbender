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

enum { SLOTS = 1024, LARGEST = 1024, LARGEST_FILE = 4096, KEPT = 256 << 20 };

enum { UNREAD, ASKED, READ, BROKEN };
typedef struct {
    char *key, *file;                /* "name" or "folder/name", in small letters; the file, from the pack's folder */
    int state, w, h;
    uint32_t *px;                    /* 0xAARRGGBB */
    unsigned used;                   /* the frame it was last put up in */
    uint8_t holes[64 * 64 / 8];      /* where the game's texture is see-through */
} picture_t;

typedef struct {
    char name[20], level[20], world[20];         /* in small letters, without their endings */
    uint32_t surface;
    picture_t *want;
    int shown;
    uint8_t holes[64 * 64 / 8];
} slot_t;

static char g_folder[PATH_MAX], g_pack[PATH_MAX];
static int g_wait;
static picture_t *g_pic;             /* the pack's, by key */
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

#if SDL_VERSION_ATLEAST(3, 4, 0)
/* How solid the game's texture is at a place of a picture of w x h, 0 to 255:
 * its texels blended, and the slope kept to about two of the picture's pixels. */
static int solid(const uint8_t *holes, int x, int y, int w, int h) {
    float u = ((float)x + .5f) * 64.f / (float)w - .5f, v = ((float)y + .5f) * 64.f / (float)h - .5f, sum = 0;
    int l = (int)SDL_floorf(u), t = (int)SDL_floorf(v);
    for (int k = 0; k < 4; k++) {
        int i = l + (k & 1), j = t + (k >> 1);
        float part = (k & 1 ? u - (float)l : 1 - u + (float)l) * (k >> 1 ? v - (float)t : 1 - v + (float)t);
        i = i < 0 ? 0 : i > 63 ? 63 : i, j = j < 0 ? 0 : j > 63 ? 63 : j;
        if (!(holes[(j * 64 + i) >> 3] >> (i & 7) & 1)) sum += part;
    }
    float steep = (float)w / 128.f;
    if (steep > 1) sum = (sum - .5f) * steep + .5f;
    return sum <= 0 ? 0 : sum >= 1 ? 255 : (int)(sum * 255.f + .5f);
}
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
/* A picture's pixels, or NULL and why. One without an alpha channel is
 * see-through where the game's texture is, if the game draws that so: on what
 * it draws solid, as nearly everything, the alpha does not count. */
static uint32_t *read_picture(const char *file, const uint8_t *holes, int *pw, int *ph, const char **why) {
    uint8_t head[24];
    SDL_IOStream *io = SDL_IOFromFile(file, "rb");
    *why = "it cannot be opened";
    if (!io) return NULL;
    int ok = SDL_ReadIO(io, head, sizeof head) == sizeof head && !memcmp(head, "\x89PNG\r\n\x1a\n", 8);
    uint32_t fw = ok ? word(head + 16) : 0, fh = ok ? word(head + 20) : 0;
    *why = !ok ? "it is not a PNG file" : "it is larger than 4096 a side";
    if (!ok || !fw || !fh || fw > LARGEST_FILE || fh > LARGEST_FILE || SDL_SeekIO(io, 0, SDL_IO_SEEK_SET) != 0) {
        SDL_CloseIO(io);
        return NULL;
    }
    SDL_Surface *s = SDL_LoadPNG_IO(io, true);
    *why = "the file is damaged";
    if (!s) return NULL;
    int w = s->w, h = s->h, alpha = s->format == SDL_PIXELFORMAT_RGBA32;
    const SDL_Palette *pal = s->format == SDL_PIXELFORMAT_INDEX8 ? SDL_GetSurfacePalette(s) : NULL;
    if (pal) for (int i = 0; i < pal->ncolors; i++) alpha |= pal->colors[i].a != 255;
    int see_through = 0;
    if (!alpha) for (int i = 0; i < 64 * 64 / 8; i++) see_through |= holes[i];
    uint32_t *px = pal || alpha || s->format == SDL_PIXELFORMAT_RGB24 ? malloc((size_t)w * (size_t)h * 4) : NULL;
    *why = "there is no memory for it";
    for (int y = 0; px && y < h; y++) {
        const uint8_t *from = (const uint8_t *)s->pixels + (ptrdiff_t)y * s->pitch;
        for (int x = 0; x < w; x++) {
            SDL_Color c = { 0, 0, 0, 255 };
            if (pal) c = *from < pal->ncolors ? pal->colors[*from] : c, from++;
            else c.r = from[0], c.g = from[1], c.b = from[2], c.a = alpha ? from[3] : 255, from += 3 + alpha;
            if (see_through) c.a = (Uint8)solid(holes, x, y, w, h);
            px[(size_t)y * (size_t)w + (size_t)x] = (uint32_t)c.a << 24 | (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
        }
    }
    SDL_DestroySurface(s);
    while (px && (w > LARGEST || h > LARGEST)) {         /* halved: that is 16 pixels for a texel, and a level has hundreds */
        int dx = w > 1, dy = h > 1, nw = w >> dx, nh = h >> dy;
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++) {
                const uint32_t *a = px + (size_t)(y << dy) * (size_t)w + (x << dx), *b = a + (size_t)dy * (size_t)w;
                uint32_t out = 0;
                for (int k = 0; k < 32; k += 8)
                    out |= (((a[0] >> k & 255) + (a[dx] >> k & 255) + (b[0] >> k & 255) + (b[dx] >> k & 255) + 2) >> 2) << k;
                px[(size_t)y * (size_t)nw + (size_t)x] = out;
            }
        w = nw, h = nh;
    }
    *pw = w, *ph = h;
    return px;
}
#else
static uint32_t *read_picture(const char *file, const uint8_t *holes, int *w, int *h, const char **why) {
    (void)file, (void)holes, (void)w, (void)h;
    *why = "this needs SDL 3.4";
    return NULL;
}
#endif

static void read_one(picture_t *p) {                     /* without the lock */
    static int said;
    const char *why;
    char file[PATH_MAX * 2];
    snprintf(file, sizeof file, "%s/%s", g_pack, p->file);
    p->px = read_picture(file, p->holes, &p->w, &p->h, &why);
    if (!p->px && said < 20) said++, fprintf(stderr, "[textures] %s: %s\n", p->file, why);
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
static int by_key(const void *a, const void *b) { return strcmp(((const picture_t *)a)->key, ((const picture_t *)b)->key); }
static picture_t *find(const slot_t *s) {
    if (!strcmp(s->name, "shadow")) return NULL;         /* the ship's: the game draws it anew for each frame (0x4304DB) */
    const char *folder[] = { s->level, s->world, "" };
    char key[48];
    picture_t want = { .key = key }, *p = NULL;
    for (int i = 0; i < 3 && !p && g_npic; i++) {
        snprintf(key, sizeof key, "%s%s%s", folder[i], *folder[i] ? "/" : "", s->name);
        p = bsearch(&want, g_pic, (size_t)g_npic, sizeof *g_pic, by_key);
    }
    return p;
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
    for (int i = 0; i < g_npic; i++) free(g_pic[i].key), free(g_pic[i].file), free(g_pic[i].px);
    free(g_pic), free(g_queue);
    g_pic = NULL, g_queue = NULL, g_npic = 0, g_bytes = 0;
}
static int is_png(const char *file) { size_t n = strlen(file); return n > 4 && !SDL_strcasecmp(file + n - 4, ".png"); }
/* Every NAME.png of a pack and of the folders in it, sorted by name. */
static int open_pack(const char *name) {
    SDL_PathInfo info;
    if (strchr(name, '/') || strchr(name, '\\')) snprintf(g_pack, sizeof g_pack, "%s", name);
    else snprintf(g_pack, sizeof g_pack, "%.*s/%s", (int)(sizeof g_pack - TEXTURES_NAME - 2), g_folder, name);
    if (!*name || !SDL_GetPathInfo(g_pack, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return 0;
    int n = 0;
    char **file = SDL_GlobDirectory(g_pack, NULL, 0, &n);
    g_pic = calloc((size_t)n + 1, sizeof *g_pic), g_queue = calloc((size_t)n + 1, sizeof *g_queue);
    if (!g_pic || !g_queue) n = 0;
    for (int i = 0; i < n; i++) {
        for (char *c = file[i]; *c; c++) if (*c == '\\') *c = '/';
        const char *slash = strchr(file[i], '/');
        if (!is_png(file[i]) || (slash && strchr(slash + 1, '/'))) continue;
        picture_t *p = &g_pic[g_npic];
        p->key = strdup(file[i]), p->file = strdup(file[i]);
        if (!p->key || !p->file) { free(p->key), free(p->file), p->key = p->file = NULL; continue; }
        p->key[strlen(p->key) - 4] = 0;
        for (char *c = p->key; *c; c++) *c = (char)tolower((unsigned char)*c);
        g_npic++;
    }
    SDL_free(file);
    qsort(g_pic, (size_t)g_npic, sizeof *g_pic, by_key);
    fprintf(stderr, "[textures] %s: %d pictures\n", g_pack, g_npic);
    return 1;
}
int textures_use(const char *name) {
    int game = !strcmp(name, "game"), pack = !game && strcmp(name, "smooth"), ok = 1;
    let_go();
    if (pack) ok = open_pack(name);
    if (!ok) fprintf(stderr, "[textures] there is no pack %s\n", g_pack);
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

typedef struct { char (*name)[TEXTURES_NAME]; int n, max; } list_t;
static SDL_EnumerationResult SDLCALL list_one(void *arg, const char *folder, const char *name) {
    (void)folder;
    list_t *l = arg;
    char path[PATH_MAX * 2];
    SDL_PathInfo info;
    snprintf(path, sizeof path, "%s/%s", g_folder, name);
    if (*name == '.' || strlen(name) >= TEXTURES_NAME || !strcmp(name, "game") || !strcmp(name, "smooth") || !strcmp(name, "auto") ||
        !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return SDL_ENUM_CONTINUE;
    snprintf(l->name[l->n++], TEXTURES_NAME, "%s", name);
    return l->n < l->max ? SDL_ENUM_CONTINUE : SDL_ENUM_SUCCESS;
}
static int by_name(const void *a, const void *b) { return SDL_strcasecmp(a, b); }
int textures_packs(char (*name)[TEXTURES_NAME], int max) {
    list_t l = { name, 0, max };
    if (max > 0) SDL_EnumerateDirectory(g_folder, list_one, &l);
    qsort(name, (size_t)l.n, sizeof *name, by_name);
    return l.n;
}
