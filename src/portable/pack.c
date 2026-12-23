/* pack.c - see pack.h */
#include "pack.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LARGEST_FILE = 4096 };

/* ---- one picture */
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int head(SDL_IOStream *io, uint32_t *w, uint32_t *h, const char **why) {
    uint8_t is[24];
    const int png = SDL_ReadIO(io, is, sizeof is) == sizeof is && !memcmp(is, "\x89PNG\r\n\x1a\n", 8);
    *w = png ? word(is + 16) : 0, *h = png ? word(is + 20) : 0;
    *why = png ? "it is larger than 4096 a side" : "it is not a PNG file";
    return *w && *h && *w <= LARGEST_FILE && *h <= LARGEST_FILE;
}
int ohb_pack_size(const OhbPack *p, int number, int *w, int *h) {
    char file[OHB_PACK_PATH * 2];
    const char *why;
    uint32_t fw = 0, fh = 0;
    snprintf(file, sizeof file, "%s/%s", p->folder, p->picture[number].file);
    SDL_IOStream *io = SDL_IOFromFile(file, "rb");
    const int ok = io && head(io, &fw, &fh, &why);
    if (io) SDL_CloseIO(io);
    *w = (int)fw, *h = (int)fh;
    return ok;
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
/* One without an alpha channel is see-through where the game's texture is, if
 * the game draws that so: on what it draws solid, as nearly everything, the
 * alpha does not count. */
static uint32_t *read_picture(const char *file, const uint8_t *holes, int largest, int *pw, int *ph, const char **why) {
    uint32_t fw, fh;
    SDL_IOStream *io = SDL_IOFromFile(file, "rb");
    *why = "it cannot be opened";
    if (!io) return NULL;
    if (!head(io, &fw, &fh, why) || SDL_SeekIO(io, 0, SDL_IO_SEEK_SET) != 0) {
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
    while (px && (w > largest || h > largest)) {         /* halved: a level has hundreds */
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
static uint32_t *read_picture(const char *file, const uint8_t *holes, int largest, int *w, int *h, const char **why) {
    (void)file, (void)holes, (void)largest, (void)w, (void)h;
    *why = "this needs SDL 3.4";
    return NULL;
}
#endif
uint32_t *ohb_pack_read(const OhbPack *p, int number, const uint8_t holes[OHB_PACK_HOLES], int largest, int *w, int *h, const char **why) {
    char file[OHB_PACK_PATH * 2];
    snprintf(file, sizeof file, "%s/%s", p->folder, p->picture[number].file);
    return read_picture(file, holes, largest, w, h, why);
}

/* ---- a pack */
static int is_png(const char *file) { size_t n = strlen(file); return n > 4 && !SDL_strcasecmp(file + n - 4, ".png"); }
static int by_key(const void *a, const void *b) { return strcmp(((const OhbPackPicture *)a)->key, ((const OhbPackPicture *)b)->key); }
static int is_folder(const char *path) {
    SDL_PathInfo info;
    return *path && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}
/* Every NAME.png of the folder and of the folders in it, sorted by name. */
int ohb_pack_open(OhbPack *p, const char *folder) {
    memset(p, 0, sizeof *p);
    snprintf(p->folder, sizeof p->folder, "%s", folder);
    if (!is_folder(p->folder)) return 0;
    int n = 0;
    char **file = SDL_GlobDirectory(p->folder, NULL, 0, &n);
    p->picture = calloc((size_t)n + 1, sizeof *p->picture);
    for (int i = 0; i < n && p->picture; i++) {
        for (char *c = file[i]; *c; c++) if (*c == '\\') *c = '/';
        const char *slash = strchr(file[i], '/');
        if (!is_png(file[i]) || (slash && strchr(slash + 1, '/'))) continue;
        OhbPackPicture *q = &p->picture[p->pictures];
        q->key = SDL_strdup(file[i]), q->file = SDL_strdup(file[i]);
        if (!q->key || !q->file) { SDL_free(q->key), SDL_free(q->file), q->key = q->file = NULL; continue; }
        q->key[strlen(q->key) - 4] = 0;
        for (char *c = q->key; *c; c++) *c = (char)tolower((unsigned char)*c);
        p->pictures++;
    }
    SDL_free(file);
    if (p->picture) qsort(p->picture, (size_t)p->pictures, sizeof *p->picture, by_key);
    return 1;
}
void ohb_pack_close(OhbPack *p) {
    for (int i = 0; i < p->pictures; i++) SDL_free(p->picture[i].key), SDL_free(p->picture[i].file);
    free(p->picture);
    memset(p, 0, sizeof *p);
}
int ohb_pack_find(const OhbPack *p, const char *name, const char *level, const char *world) {
    const char *const folder[] = { level, world, "" };
    char key[OHB_PACK_NAME];
    const OhbPackPicture want = { key, NULL }, *q = NULL;
    for (int i = 0; i < 3 && !q && p->pictures; i++) {
        snprintf(key, sizeof key, "%s%s%s", folder[i], *folder[i] ? "/" : "", name);
        for (char *c = key; *c; c++) *c = (char)tolower((unsigned char)*c);
        q = bsearch(&want, p->picture, (size_t)p->pictures, sizeof *p->picture, by_key);
    }
    return q ? (int)(q - p->picture) : -1;
}

/* ---- the packs there are */
typedef struct { char (*name)[OHB_PACK_NAME]; int n, max; } list_t;
static SDL_EnumerationResult SDLCALL list_one(void *arg, const char *folder, const char *name) {
    list_t *l = arg;
    char path[OHB_PACK_PATH * 2];
    const size_t n = strlen(folder);
    snprintf(path, sizeof path, "%s%s%s", folder, n && (folder[n - 1] == '/' || folder[n - 1] == '\\') ? "" : "/", name);
    if (*name == '.' || strlen(name) >= OHB_PACK_NAME || !strcmp(name, "game") || !strcmp(name, "smooth") || !strcmp(name, "auto") || !is_folder(path))
        return SDL_ENUM_CONTINUE;
    snprintf(l->name[l->n++], OHB_PACK_NAME, "%s", name);
    return l->n < l->max ? SDL_ENUM_CONTINUE : SDL_ENUM_SUCCESS;
}
static int by_name(const void *a, const void *b) { return SDL_strcasecmp(a, b); }
int ohb_packs(const char *folder, char (*name)[OHB_PACK_NAME], int max) {
    list_t l = { name, 0, max };
    if (max > 0) SDL_EnumerateDirectory(folder, list_one, &l);
    qsort(name, (size_t)l.n, sizeof *name, by_name);
    return l.n;
}
