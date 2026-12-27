/* movie_pack.c - see movie_pack.h and tools/upscale_films.py. All numbers
 * on disk are little endian. Each entry is one independently decodable WebP. */
#include "movie_pack.h"

#ifdef OHB_HAVE_WEBP
#include "film_scale.h"
#include "local_file.h"

#include <stdlib.h>
#include <webp/decode.h>

enum {
    MOST_FRAMES = 4096, MOST_BYTES = 4 * 1024 * 1024,
    BLOCK_BYTES = 2 * 1024 * 1024, SLOTS = 4
};
typedef struct { uint32_t at, bytes, crc; int block; } Entry;
typedef struct { uint32_t at, bytes; } Block;
struct OhbMoviePack {
    FILE    *file;
    int      frames;
    Entry   *index;
    uint8_t *data;
    Block   *block;
    int      blocks;
    SDL_Thread *worker;
    SDL_Mutex *lock;
    SDL_Condition *changed;
    int requested, ready[SLOTS], stop, failed;
};

/* The reader fills up to four groups of adjacent pictures. It invalidates
 * a slot under the lock before writing to it. Once the display thread
 * acquires its group, the reader can fill only the other slots until
 * the next request. Neither disk I/O nor WebP decoding holds the lock. */
static int fill(OhbMoviePack *p, int i) {
    const Block b = p->block[i];
    return !fseek(p->file, (long)b.at, SEEK_SET) &&
           fread(p->data + (i % SLOTS)*BLOCK_BYTES, 1, b.bytes, p->file) == b.bytes;
}

static int SDLCALL read_ahead(void *opaque) {
    OhbMoviePack *p = (OhbMoviePack *)opaque;
    SDL_LockMutex(p->lock);
    while (!p->stop && !p->failed) {
        const int end = SDL_min(p->blocks, p->requested + SLOTS);
        int i = p->requested;
        while (i < end && p->ready[i % SLOTS] == i) i++;
        if (i == end) {
            SDL_WaitCondition(p->changed, p->lock);
            continue;
        }
        p->ready[i % SLOTS] = -1;
        SDL_UnlockMutex(p->lock);
        const int ok = fill(p, i);
        SDL_LockMutex(p->lock);
        if (ok) p->ready[i % SLOTS] = i;
        else p->failed = 1;
        SDL_SignalCondition(p->changed);
    }
    SDL_UnlockMutex(p->lock);
    return 0;
}

static int buffer(OhbMoviePack *p, uint32_t largest, int first) {
    const Entry last = p->index[p->frames-1];
    if (largest > BLOCK_BYTES || last.at+last.bytes <= BLOCK_BYTES)
        return (p->data = (uint8_t *)malloc(largest)) != NULL;
    p->block = (Block *)calloc(p->frames, sizeof *p->block);
    p->data = (uint8_t *)malloc(SLOTS * BLOCK_BYTES);
    p->lock = SDL_CreateMutex();
    p->changed = SDL_CreateCondition();
    /* Low on memory or threads: read individual pictures synchronously. */
    if (!p->data) return (p->data = (uint8_t *)malloc(largest)) != NULL;
    if (!p->lock || !p->changed || !p->block) return 1;
    for (int i = 0; i < p->frames; i++) {
        Entry *e = &p->index[i];
        if (!p->blocks || p->block[p->blocks-1].bytes + e->bytes > BLOCK_BYTES)
            p->block[p->blocks++].at = e->at;
        e->block = p->blocks-1;
        p->block[e->block].bytes += e->bytes;
    }
    for (int i = 0; i < SLOTS; i++) p->ready[i] = -1;
    p->requested = p->index[first].block;
    if (!fill(p, p->requested)) return 0;                 /* before the sound starts */
    p->ready[p->requested % SLOTS] = p->requested;
    p->worker = SDL_CreateThread(read_ahead, "movie reader", p);
    return 1;
}

static const uint8_t *compressed(OhbMoviePack *p, Entry e, int live, int *late) {
    if (!p->worker) {
        if (fseek(p->file, (long)e.at, SEEK_SET) || fread(p->data, 1, e.bytes, p->file) != e.bytes) return NULL;
        return p->data;
    }
    const int slot = e.block % SLOTS;
    SDL_LockMutex(p->lock);
    if (p->requested != e.block) {
        p->requested = e.block;
        SDL_SignalCondition(p->changed);
    }
    /* Never put the window thread to sleep behind a late read. The next
     * request advances the reader even when this frame came from the SMK. */
    while (!live && p->ready[slot] != e.block && !p->failed) SDL_WaitCondition(p->changed, p->lock);
    const int valid = p->ready[slot] == e.block;
    *late = !valid && !p->failed;
    SDL_UnlockMutex(p->lock);
    return valid ? p->data + slot*BLOCK_BYTES + (e.at - p->block[e.block].at) : NULL;
}

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Check every byte of the original before starting the sound. For all
 * 32 CD films the same compressed bytes can serve the decoder, including
 * after switching to a pack in the middle of a film. A slow drive then
 * needs to stream only the pack. Larger files or low memory use a
 * separate stream for this check, leaving the decoder's position alone. */
static int matches(const OhbMovieSource *source, uint32_t size, uint32_t expected) {
    if (source->data) return source->bytes == size && SDL_crc32(0, source->data, size) == expected;
    FILE *file = ohb_open_local(source->path);
    if (!file) return 0;
    uint8_t block[32768];
    uint32_t crc = 0;
    while (size) {
        size_t n = SDL_min(sizeof block, size);
        if (fread(block, 1, n, file) != n) break;
        crc = SDL_crc32(crc, block, n);
        size -= (uint32_t)n;
    }
    const int ok = !size && fgetc(file) == EOF && !ferror(file) && crc == expected;
    fclose(file);
    return ok;
}

static int load_index(OhbMoviePack *p, const OhbMovieSource *source, int frames, int first) {
    uint8_t head[32], table[8 * MOST_FRAMES];
    const uint32_t count = (uint32_t)frames;
    if (fread(head, 1, sizeof head, p->file) != sizeof head || SDL_memcmp(head, "OHBMOV1", 8) ||
        word(head+8) != FILM_HD_W || word(head+12) != FILM_HD_H || word(head+16) != count ||
        fread(table, 8, count, p->file) != count || SDL_crc32(0, table, 8*count) != word(head+28)) return 0;
    p->index = (Entry *)calloc(count, sizeof *p->index);
    if (!p->index) return 0;
    uint32_t at = 32 + 8*count, largest = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t n = word(table + 8*i);
        if (n < 20 || n > MOST_BYTES || n > INT32_MAX - at) return 0;
        p->index[i] = (Entry){ at, n, word(table + 8*i + 4), 0 };
        largest = SDL_max(largest, n);
        at += n;
    }
    if (fseek(p->file, 0, SEEK_END) || ftell(p->file) != (long)at ||
        !matches(source, word(head+20), word(head+24))) return 0;
    p->frames = frames;
    return buffer(p, largest, first);
}

OhbMoviePack *ohb_movie_open(const char *folder, const char *name,
                             const OhbMovieSource *original, int frames, int first) {
    char stem[17], path[2048];
    size_t len = SDL_strlen(name);
    if (frames < 1 || frames > MOST_FRAMES || first < 0 || first >= frames ||
        len <= 4 || len-4 >= sizeof stem || SDL_strcasecmp(name+len-4, ".smk")) return NULL;
    for (size_t i = 0; i < len-4; i++) {
        int c = SDL_toupper((unsigned char)name[i]);
        if ((c < 'A' || c > 'Z') && (c < '0' || c > '9') && c != '_') return NULL;
        stem[i] = (char)c;
    }
    stem[len-4] = 0;
    const char *base = folder ? folder : SDL_GetBasePath();
    if (!base) return NULL;
    int n = SDL_snprintf(path, sizeof path, "%s%s%s.ohm", base, folder ? "/" : "cinematics/", stem);
    if (n <= 0 || (size_t)n >= sizeof path) return NULL;
    OhbMoviePack *p = (OhbMoviePack *)calloc(1, sizeof *p);
    if (!p) return NULL;
    p->file = ohb_open_local(path);
    if (!p->file || !load_index(p, original, frames, first)) {
        ohb_movie_close(p);
        return NULL;
    }
    return p;
}

int ohb_movie_read(OhbMoviePack *p, int index, uint32_t *pixels, int live) {
    if (!p || !pixels || index < 0 || index >= p->frames) return 0;
    const Entry e = p->index[index];
    WebPBitstreamFeatures info;
    int late = 0;
    const uint8_t *data = compressed(p, e, live, &late);
    if (late) return OHB_MOVIE_LATE;
    if (!data || SDL_crc32(0, data, e.bytes) != e.crc ||
        WebPGetFeatures(data, e.bytes, &info) != VP8_STATUS_OK ||
        info.width != FILM_HD_W || info.height != FILM_HD_H || info.has_animation || info.has_alpha) return 0;
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
    return WebPDecodeBGRAInto(data, e.bytes, (uint8_t *)pixels, 4 * FILM_HD_PIXELS, 4 * FILM_HD_W) != NULL;
#else
    if (!WebPDecodeRGBAInto(data, e.bytes, (uint8_t *)pixels, 4 * FILM_HD_PIXELS, 4 * FILM_HD_W)) return 0;
    for (int i = 0; i < FILM_HD_PIXELS; i++) pixels[i] = 0xff000000u | (pixels[i] >> 8);
    return 1;
#endif
}

void ohb_movie_close(OhbMoviePack *p) {
    if (!p) return;
    if (p->worker) {
        SDL_LockMutex(p->lock);
        p->stop = 1;
        SDL_SignalCondition(p->changed);
        SDL_UnlockMutex(p->lock);
        SDL_WaitThread(p->worker, NULL);
    }
    if (p->changed) SDL_DestroyCondition(p->changed);
    if (p->lock) SDL_DestroyMutex(p->lock);
    free(p->block);
    if (p->file) fclose(p->file);
    free(p->index), free(p->data), free(p);
}
#else
OhbMoviePack *ohb_movie_open(const char *folder, const char *name,
                             const OhbMovieSource *original, int frames, int first) {
    (void)folder; (void)name; (void)original; (void)frames; (void)first;
    return 0;
}
int ohb_movie_read(OhbMoviePack *p, int index, uint32_t *pixels, int live) {
    (void)p; (void)index; (void)pixels; (void)live;
    return 0;
}
void ohb_movie_close(OhbMoviePack *p) { (void)p; }
#endif
