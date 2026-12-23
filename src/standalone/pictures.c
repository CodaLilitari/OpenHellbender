/* pictures.c - see pictures.h */
#include "pictures.h"

#include <stdlib.h>
#include <string.h>

#define COLOURS SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
enum {
    OWN = 64, LARGEST = 1024,                            /* a side: the game's textures, and the pack's at the most */
    ROOM = 768,                                          /* megabytes, for all of a level's: smaller pictures where that is not enough */
    READERS = 6, AT_ONCE = 8, WAITING = 32               /* threads; pictures that go up with one frame, and that wait for it */
};

typedef struct { int layer, picture; uint8_t holes[OHB_PACK_HOLES]; } Job;
typedef struct { int layer; uint32_t *texels; } Ready;   /* with all of its smaller ones, one after the other */

struct OhbPictures {
    SDL_GPUDevice *dev;
    SDL_GPUTexture *array;
    SDL_GPUTransferBuffer *up;
    int side, levels;                                    /* of the array */
    size_t each;                                         /* texels of a picture with all of its smaller ones */
    OhbPack pack;
    /* Everything from here on is for who holds the lock. */
    SDL_Mutex *lock;
    SDL_Condition *more, *less, *done;                   /* jobs; room in ready; something is ready, or nobody reads */
    SDL_Thread *thread[READERS];
    int threads, quit, reading;
    Job *job;
    int jobs, next;
    Ready ready[WAITING];
    int readies;
};

/* ---- one picture: read, brought to the array's size, and made smaller step by step */
static uint32_t blend(const uint32_t c[4]) {             /* the middle of four, by how solid each is */
    uint32_t sum[3] = { 0 }, alpha = 0;
    for (int i = 0; i < 4; i++) alpha += c[i] >> 24;
    if (alpha == 4 * 255 || !alpha) {                    /* the usual case */
        const uint64_t mask = 0x00FF00FF00FF00FFull, two = 0x0002000200020002ull;
        uint64_t s = two;
        for (int i = 0; i < 4; i++) { const uint64_t v = c[i]; s += ((v & 0xFF00FF00u) << 24 | (v & 0x00FF00FFu)) & mask; }
        s = s >> 2 & mask;
        return (uint32_t)s | (uint32_t)(s >> 24 & 0xFF00FF00u);
    }
    for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) sum[k] += (c[i] >> 8 * k & 255) * (c[i] >> 24);
    return sum[0] / alpha | sum[1] / alpha << 8 | sum[2] / alpha << 16 | (alpha + 2) / 4 << 24;
}
static void smaller(uint32_t *texels, int side) {
    for (uint32_t *from = texels; side > 1; side /= 2) {
        uint32_t *to = from + (size_t)side * (size_t)side;
        for (int y = 0; y < side / 2; y++) for (int x = 0; x < side / 2; x++) {
            const uint32_t *a = from + (size_t)(2 * y) * (size_t)side + 2 * x, *b = a + side;
            to[y * (side / 2) + x] = blend((const uint32_t[4]){ a[0], a[1], b[0], b[1] });
        }
        from = to;
    }
}
static uint32_t swap(uint32_t argb) { return (argb & 0xFF00FF00u) | (argb >> 16 & 255) | (argb & 255) << 16; }
/* w x h pixels, 0xAARRGGBB, as side x side, 0xAABBGGRR. */
static void fit(uint32_t *out, int side, const uint32_t *in, int w, int h) {
    for (int y = 0; y < side; y++) {
        const float v = ((float)y + 0.5f) * (float)h / (float)side - 0.5f, fv = v - SDL_floorf(v);
        const int y0 = SDL_clamp((int)SDL_floorf(v), 0, h - 1), y1 = SDL_min(y0 + 1, h - 1);
        for (int x = 0; x < side; x++) {
            if (w == side && h == side) { out[y * side + x] = swap(in[y * w + x]); continue; }
            const float u = ((float)x + 0.5f) * (float)w / (float)side - 0.5f, fu = u - SDL_floorf(u);
            const int x0 = SDL_clamp((int)SDL_floorf(u), 0, w - 1), x1 = SDL_min(x0 + 1, w - 1);
            const uint32_t c[4] = { in[y0 * w + x0], in[y0 * w + x1], in[y1 * w + x0], in[y1 * w + x1] };
            uint32_t p = 0;
            for (int k = 0; k < 32; k += 8) {
                const float top = (float)(c[0] >> k & 255) * (1 - fu) + (float)(c[1] >> k & 255) * fu;
                const float low = (float)(c[2] >> k & 255) * (1 - fu) + (float)(c[3] >> k & 255) * fu;
                p |= (uint32_t)(top * (1 - fv) + low * fv + 0.5f) << k;
            }
            out[y * side + x] = swap(p);
        }
    }
}
static uint32_t *picture(const OhbPictures *a, const Job *j) {
    static SDL_AtomicInt said;
    const char *why = "there is no memory for it";
    int w, h;
    uint32_t *px = ohb_pack_read(&a->pack, j->picture, j->holes, a->side, &w, &h, &why), *all = px ? (uint32_t *)malloc(a->each * sizeof *all) : NULL;
    if (all) fit(all, a->side, px, w, h), smaller(all, a->side);
    else if (SDL_AddAtomicInt(&said, 1) < 20) SDL_Log("%s: %s", a->pack.picture[j->picture].file, why);
    free(px);
    return all;
}
static int SDLCALL reader(void *arg) {
    OhbPictures *a = (OhbPictures *)arg;
    SDL_LockMutex(a->lock);
    while (!a->quit) {
        if (a->next == a->jobs) { SDL_WaitCondition(a->more, a->lock); continue; }
        if (a->readies + a->reading >= WAITING) { SDL_WaitCondition(a->less, a->lock); continue; }
        const Job j = a->job[a->next++];
        a->reading++;
        SDL_UnlockMutex(a->lock);
        uint32_t *texels = picture(a, &j);
        SDL_LockMutex(a->lock);
        a->reading--;
        if (texels) a->ready[a->readies++] = (Ready){ j.layer, texels };
        SDL_BroadcastCondition(a->done);
    }
    SDL_UnlockMutex(a->lock);
    return 0;
}
/* Nobody reads for the last level any more. */
static void stop(OhbPictures *a) {
    SDL_LockMutex(a->lock);
    a->next = a->jobs = 0;
    while (a->reading) SDL_WaitCondition(a->done, a->lock);
    for (int i = 0; i < a->readies; i++) free(a->ready[i].texels);
    a->readies = 0;
    free(a->job), a->job = NULL;
    SDL_BroadcastCondition(a->less);
    SDL_UnlockMutex(a->lock);
}

/* ---- */
OhbPictures *ohb_pictures_open(SDL_GPUDevice *dev) {
    OhbPictures *a = (OhbPictures *)calloc(1, sizeof *a);
    if (!a) return NULL;
    a->dev = dev, a->lock = SDL_CreateMutex(), a->more = SDL_CreateCondition(), a->less = SDL_CreateCondition(), a->done = SDL_CreateCondition();
    if (a->lock && a->more && a->less && a->done) return a;
    ohb_pictures_close(a);
    return NULL;
}
void ohb_pictures_close(OhbPictures *a) {
    if (!a) return;
    if (a->lock && a->more && a->less && a->done) {
        stop(a);
        SDL_LockMutex(a->lock);
        a->quit = 1;
        SDL_BroadcastCondition(a->more), SDL_BroadcastCondition(a->less);
        SDL_UnlockMutex(a->lock);
        for (int i = 0; i < a->threads; i++) SDL_WaitThread(a->thread[i], NULL);
    }
    SDL_DestroyCondition(a->more), SDL_DestroyCondition(a->less), SDL_DestroyCondition(a->done), SDL_DestroyMutex(a->lock);
    SDL_ReleaseGPUTexture(a->dev, a->array), SDL_ReleaseGPUTransferBuffer(a->dev, a->up);
    ohb_pack_close(&a->pack);
    free(a);
}
int ohb_pictures_pack(OhbPictures *a, const char *folder) {
    stop(a);
    ohb_pack_close(&a->pack);
    if (!folder || !*folder) return 1;
    if (!ohb_pack_open(&a->pack, folder)) return 0;
    SDL_Log("%s: %d pictures", folder, a->pack.pictures);
    for (int i = SDL_clamp(SDL_GetNumLogicalCPUCores() / 2, 1, READERS); a->threads < i; a->threads++)
        if (!(a->thread[a->threads] = SDL_CreateThread(reader, "textures", a))) break;
    return 1;
}
SDL_GPUTexture *ohb_pictures_array(const OhbPictures *a) { return a->array; }

static void bare(char out[OHB_PACK_NAME], const char *name) {   /* without its ending */
    SDL_strlcpy(out, name, OHB_PACK_NAME);
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}
/* The jobs for a level, and how large a picture may be: as the largest of them, if there is room for all layers of that size. */
static int plan(OhbPictures *a, const uint32_t *texels, const char *(*name)(void *, int), void *ctx, int n, const char *level, const char *world) {
    char l[OHB_PACK_NAME], w[OHB_PACK_NAME], own[OHB_PACK_NAME];
    int side = OWN, most = LARGEST;
    bare(l, level), bare(w, world);
    a->job = a->pack.pictures && a->threads ? (Job *)malloc((size_t)n * sizeof *a->job) : NULL;
    int jobs = 0;
    for (int i = 0; i < n && a->job; i++) {
        bare(own, name(ctx, i));
        const int k = own[0] ? ohb_pack_find(&a->pack, own, l, w) : -1;
        int pw = 0, ph = 0;
        if (k < 0 || !ohb_pack_size(&a->pack, k, &pw, &ph)) continue;
        Job *j = &a->job[jobs++];
        j->layer = i, j->picture = k;
        memset(j->holes, 0, sizeof j->holes);
        const uint32_t *t = texels + (size_t)i * OWN * OWN;
        for (int b = 0; b < OWN * OWN; b++) if (!(t[b] >> 24)) j->holes[b >> 3] |= (uint8_t)(1 << (b & 7));
        while (side < SDL_max(pw, ph) && side < LARGEST) side *= 2;
    }
    while (most > OWN && (double)n * most * most * 4 * 4 / 3 > (double)ROOM * (1 << 20)) most /= 2;
    a->side = jobs ? SDL_min(side, most) : OWN;
    return jobs;
}
static SDL_GPUTexture *layers(OhbPictures *a, int side, int n, int levels) {
    const SDL_GPUTextureCreateInfo i = { SDL_GPU_TEXTURETYPE_2D_ARRAY, COLOURS, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                                         (Uint32)side, (Uint32)side, (Uint32)n, (Uint32)levels, SDL_GPU_SAMPLECOUNT_1, 0 };
    return SDL_CreateGPUTexture(a->dev, &i);
}
/* The game's own, as they are or scaled up by the card. */
static int own(OhbPictures *a, const uint32_t *texels, int n) {
    const size_t each = OWN * OWN * sizeof *texels;
    SDL_GPUTexture *small = a->side == OWN ? a->array : layers(a, OWN, n, 1);
    SDL_GPUTransferBuffer *up = SDL_CreateGPUTransferBuffer(a->dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, (Uint32)(each * (size_t)n), 0 });
    void *p = small && up ? SDL_MapGPUTransferBuffer(a->dev, up, false) : NULL;
    SDL_GPUCommandBuffer *c = p ? SDL_AcquireGPUCommandBuffer(a->dev) : NULL;
    if (p) memcpy(p, texels, each * (size_t)n), SDL_UnmapGPUTransferBuffer(a->dev, up);
    if (c) {
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
        for (int k = 0; k < n; k++)
            SDL_UploadToGPUTexture(pass, &(SDL_GPUTextureTransferInfo){ up, (Uint32)(each * (size_t)k), OWN, OWN },
                                   &(SDL_GPUTextureRegion){ small, 0, (Uint32)k, 0, 0, 0, OWN, OWN, 1 }, false);
        SDL_EndGPUCopyPass(pass);
        for (int k = 0; k < n && small != a->array; k++) {
            const Uint32 s = (Uint32)a->side;
            SDL_BlitGPUTexture(c, &(SDL_GPUBlitInfo){ .source = { small, 0, (Uint32)k, 0, 0, OWN, OWN }, .destination = { a->array, 0, (Uint32)k, 0, 0, s, s },
                                                      .load_op = SDL_GPU_LOADOP_DONT_CARE, .filter = SDL_GPU_FILTER_LINEAR });
        }
        SDL_GenerateMipmapsForGPUTexture(c, a->array);
        SDL_SubmitGPUCommandBuffer(c);
    }
    SDL_ReleaseGPUTransferBuffer(a->dev, up);
    if (small != a->array) SDL_ReleaseGPUTexture(a->dev, small);
    return c != NULL;
}
int ohb_pictures_level(OhbPictures *a, const uint32_t *texels, const char *(*name)(void *, int), void *ctx, int n, const char *level, const char *world) {
    stop(a);
    SDL_ReleaseGPUTexture(a->dev, a->array), SDL_ReleaseGPUTransferBuffer(a->dev, a->up);
    a->up = NULL;
    const int jobs = plan(a, texels, name, ctx, n, level, world);
    for (;; a->side /= 2) {
        a->each = 0, a->levels = 0;
        for (int s = a->side; s; s /= 2) a->each += (size_t)s * (size_t)s, a->levels++;
        if ((a->array = layers(a, a->side, n, a->levels)) || a->side == OWN) break;
    }
    if (!a->array || !own(a, texels, n)) return 0;
    if (!jobs) return 1;
    a->up = SDL_CreateGPUTransferBuffer(a->dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, (Uint32)(a->each * AT_ONCE * 4), 0 });
    if (!a->up) return 1;
    SDL_Log("%d of %d textures from the pack, %d x %d", jobs, n, a->side, a->side);
    SDL_LockMutex(a->lock);
    a->jobs = jobs;
    SDL_BroadcastCondition(a->more);
    SDL_UnlockMutex(a->lock);
    return 1;
}

static int some_up(OhbPictures *a, SDL_GPUCommandBuffer *c) {
    Ready r[AT_ONCE];
    SDL_LockMutex(a->lock);
    const int n = SDL_min(a->readies, AT_ONCE);
    a->readies -= n;
    memcpy(r, a->ready + a->readies, (size_t)n * sizeof *r);
    SDL_BroadcastCondition(a->less);
    SDL_UnlockMutex(a->lock);
    uint32_t *p = n ? (uint32_t *)SDL_MapGPUTransferBuffer(a->dev, a->up, true) : NULL;
    for (int i = 0; i < n; i++) { if (p) memcpy(p + (size_t)i * a->each, r[i].texels, a->each * sizeof *p); free(r[i].texels); }
    if (!p) return n;
    SDL_UnmapGPUTransferBuffer(a->dev, a->up);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    for (int i = 0; i < n; i++) {
        size_t at = (size_t)i * a->each * 4;
        for (int l = 0, s = a->side; l < a->levels; l++, at += (size_t)s * (size_t)s * 4, s /= 2)
            SDL_UploadToGPUTexture(pass, &(SDL_GPUTextureTransferInfo){ a->up, (Uint32)at, (Uint32)s, (Uint32)s },
                                   &(SDL_GPUTextureRegion){ a->array, (Uint32)l, (Uint32)r[i].layer, 0, 0, 0, (Uint32)s, (Uint32)s, 1 }, false);
    }
    SDL_EndGPUCopyPass(pass);
    return n;
}
void ohb_pictures_step(OhbPictures *a, SDL_GPUCommandBuffer *c, int all) {
    if (!a->up) return;
    if (!all) { some_up(a, c); return; }
    for (;;) {
        SDL_LockMutex(a->lock);
        while (!a->readies && (a->reading || a->next < a->jobs)) SDL_WaitCondition(a->done, a->lock);
        const int over = !a->readies;
        SDL_UnlockMutex(a->lock);
        if (over) return;
        SDL_GPUCommandBuffer *own = SDL_AcquireGPUCommandBuffer(a->dev);
        if (!own) return;
        some_up(a, own);
        SDL_SubmitGPUCommandBuffer(own);
    }
}
