/* Exercise the film path without a graphics card or sound device. Optional:
 * test_standalone_films GAME PACK NAME.SMK [...] reads all those pictures. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "films.h"
#include "film_scale.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #x, SDL_GetError()); return 0; } } while (0)

/* Track starts and stops. No audio I/O, even for the optional check. */
static int starts, stops;
void ohb_audio_film(OhbAudio *audio, int16_t *sample, int count, int rate) {
    (void)audio; (void)count; (void)rate;
    free(sample);
    starts++;
}
void ohb_audio_film_over(OhbAudio *audio) { (void)audio; stops++; }

static int spatial(void) {
    static uint32_t src[FILM_PIXELS], clean[FILM_PIXELS], hd[FILM_HD_PIXELS];
    for (int i = 0; i < FILM_PIXELS; i++) src[i] = 0xff1b38ceu;
    ohb_film_clean(clean, src, 0);
    CHECK(!memcmp(clean, src, sizeof clean));
    ohb_film_scale(hd, clean, OHB_FILM_ALL, NULL);
    for (int i = 0; i < FILM_HD_PIXELS; i++) CHECK(hd[i] == src[0]);
    for (int y = 0; y < FILM_H; y++) for (int x = 0; x < FILM_W; x++)
        src[y*FILM_W+x] = (x^y) & 1 ? 0xff161616u : 0xff101010u;
    const int dot = 80*FILM_W + 90;
    src[dot] = 0xfff8f8f8u;
    ohb_film_clean(clean, src, 1);
    CHECK(clean[dot] == src[dot]);
    CHECK(clean[dot+8] > src[dot+8] && clean[dot+9] < src[dot+9]);
    CHECK(clean[200*FILM_W+20] == src[200*FILM_W+20]);
    CHECK(clean[50*FILM_W+260] == src[50*FILM_W+260]);
    for (int i = 0; i < FILM_PIXELS; i++) src[i] = i / FILM_W == 80 ? 0xff292929u : 0xff1e1e1eu;
    ohb_film_clean(clean, src, 0);
    CHECK((clean[dot] & 255) >= 38 && (clean[dot-FILM_W] & 255) <= 32);
    memset(hd, 0, sizeof hd);
    ohb_film_scale(hd, src, OHB_FILM_PANEL, NULL);
    CHECK(hd[320*FILM_HD_W+300] == 0 && hd[750*FILM_HD_W+100] == 0xff1e1e1eu);
    CHECK(hd[256*FILM_HD_W+1024] == 0xff1e1e1eu);
    CHECK((hd[321*FILM_HD_W+1024] & 255) >= 38);  /* right end of the thin line at source row 80 */
    src[dot] = 0xff00ffffu;
    ohb_film_scale(hd, src, OHB_FILM_NAMES, NULL);
    CHECK(hd[320*FILM_HD_W+300] == 0 && (hd[321*FILM_HD_W+361] & 255) > 200);
    for (int y = 0; y < FILM_H; y++) for (int x = 0; x < FILM_W; x++)
        src[y*FILM_W+x] = x < y ? 0xff102030u : 0xffa88464u;
    ohb_film_scale(hd, src, OHB_FILM_ALL, NULL);
    for (int i = 0; i < FILM_HD_PIXELS; i++) {
        const uint32_t p = hd[i];
        CHECK((p >> 24) == 255 && (p >> 16 & 255) >= 16 && (p >> 16 & 255) <= 168);
        CHECK((p >> 8 & 255) >= 32 && (p >> 8 & 255) <= 132 && (p & 255) >= 48 && (p & 255) <= 100);
    }
    CHECK(hd[FILM_HD_W-1] == src[FILM_W-1] && hd[FILM_HD_PIXELS-FILM_HD_W] == src[FILM_PIXELS-FILM_W]);
    return 1;
}

static int lettering(void) {
    static uint8_t pixels[FILM_PIXELS];
    static uint32_t rgb[FILM_PIXELS], wide[FILM_HD_PIXELS], ref[FILM_HD_PIXELS];
    uint8_t palette[256][3] = { {0}, {184, 106, 8}, {240, 129, 4}, {142, 0, 0},
                                {36, 203, 36}, {255, 211, 65} };
    OhbFilmFrame frame = { .picture = pixels, .color = palette };
    /* Two equally orange objects. The border and caption share ink,
     * the fire behind them should still come from the pack. */
    memset(pixels+FILM_W, 1, FILM_W);
    memset(pixels+70*FILM_W, 2, 80*FILM_W);
    pixels[20*FILM_W+35] = 1;
    /* One-pixel red vertical strokes on a black background. */
    for (int y = 182; y < 191; y++) for (int x = 10; x < 52; x += 4) pixels[y*FILM_W+x] = 3;
    ohb_film_rgb(rgb, &frame);
    ohb_film_scale(ref, rgb, OHB_FILM_ALL, NULL);
    ohb_film_scale(wide, rgb, OHB_FILM_LABELS, &frame);
    const int camera = 81*FILM_HD_W+141, red = 738*FILM_HD_W+58;
    CHECK((ref[camera] & 0xffffff) && (ref[red] & 0xffffff));
    CHECK(wide[camera] == ref[camera] && wide[red] == ref[red]);
    CHECK(!wide[400*FILM_HD_W+120]);
    memset(pixels, 0, sizeof pixels);                    /* a cut, no lettering */
    memset(wide, 0, sizeof wide);
    ohb_film_rgb(rgb, &frame);
    ohb_film_scale(wide, rgb, OHB_FILM_LABELS, &frame);
    CHECK(!wide[camera] && !wide[red]);

    /* A diagram before and after the rest of its text types in. The
     * first stroke and border must not change treatment as it grows. */
    for (int edge = 3; edge <= 4; edge++) {
        const uint8_t letter = edge == 3 ? 3 : 5;
        memset(pixels, 0, sizeof pixels);
        memset(pixels + 3*FILM_W, edge, FILM_W);
        const int border = 13*FILM_HD_W+201;
        for (int count = 1; count <= 10; count += 9) {
            for (int y = 182; y < 191; y++) for (int i = 0; i < count; i++)
                pixels[y*FILM_W + 14 + 4*i] = letter;
            memset(wide, 0, sizeof wide);
            ohb_film_rgb(rgb, &frame);
            ohb_film_scale(ref, rgb, OHB_FILM_ALL, NULL);
            ohb_film_scale(wide, rgb, OHB_FILM_LABELS, &frame);
            CHECK((ref[border] & 0xffffff) && (ref[red] & 0xffffff));
            CHECK(wide[border] == ref[border] && wide[red] == ref[red]);
        }
    }
    return 1;
}

static int change(void) {
    /* Two blank 50 ms frames, 320 by 240, four empty SMK2 trees. */
    uint8_t clip[123] = { 'S', 'M', 'K', '2', 64, 1, 0, 0, 240, 0, 0, 0, 2, 0, 0, 0, 50 };
    clip[52] = 1;
    clip[104] = clip[108] = 4;
    SDL_Time now;
    CHECK(SDL_GetCurrentTime(&now));
    OhbFilms f = {0};
    char path[1300];
    CHECK(SDL_snprintf(f.folder, sizeof f.folder, "%sohb-movies-%" SDL_PRIs64, SDL_GetBasePath(), now) < (int)sizeof f.folder);
    CHECK(!SDL_GetPathInfo(f.folder, NULL) && SDL_CreateDirectory(f.folder));
    SDL_snprintf(path, sizeof path, "%s/TEST.SMK", f.folder);
    CHECK(SDL_SaveFile(path, clip, sizeof clip));
    f.pack_folder = f.folder;
    SDL_strlcpy(f.next[f.nexts++], "TEST.SMK", sizeof f.next[0]);
    SDL_Surface *surface = SDL_CreateSurface(120, 90, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    CHECK(renderer);
    f.live = 1;
    CHECK(ohb_films_step(&f, 0) == 2 && f.seen == 1);
    CHECK(f.mode == OHB_FILM_ORIGINAL && f.scale == 2 && !f.pack && !f.work);
    CHECK(ohb_films_step(&f, 0.055) == 1 && f.seen == 2);
    const double at = f.at;
    const int modes[] = { OHB_FILM_ORIGINAL, OHB_FILM_ENHANCED, OHB_FILM_REMASTERED, OHB_FILM_ORIGINAL };
    for (size_t i = 0; i < SDL_arraysize(modes); i++) {
        ohb_films_mode(&f, modes[i]);
        CHECK(f.seen == 2 && f.at == at && starts == 1 && !stops && !f.pack);
        CHECK(ohb_films_draw(&f, renderer, 120, 90) && SDL_RenderPresent(renderer));
        CHECK(f.texture && f.texture->w == (modes[i] ? 1280 : 640) && f.texture->h == (modes[i] ? 960 : 480));
    }
    CHECK(!ohb_films_step(&f, 0.05) && stops == 1);
    CHECK(ohb_films_draw(&f, renderer, 120, 90));
    ohb_films_end(&f);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    CHECK(SDL_RemovePath(path) && SDL_RemovePath(f.folder));
    return 1;
}

#ifdef OHB_HAVE_WEBP
static void put32(uint8_t *p, uint32_t word) {
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(word >> (8*i));
}

/* A jump outside the four groups in flight always misses the first time
 * under the lock. No sleeping or assumption about the speed of the disk. */
static int late_read(void) {
    /* Solid red lossless WebP, 1280 by 960, from test_standalone_data.py. */
    static const uint8_t red[] = {
        0x52, 0x49, 0x46, 0x46, 0x56, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50, 0x56, 0x50,
        0x38, 0x4c, 0x49, 0x00, 0x00, 0x00, 0x2f, 0xff, 0xc4, 0xef, 0x00, 0x07, 0x10, 0xfd,
        0x8f, 0xfe, 0x07, 0x04, 0x24, 0x49, 0xff, 0xff, 0x93, 0x11, 0xfd, 0xcf, 0xf8, 0xcf,
        0x7f, 0xfe, 0xf3, 0x9f, 0xff, 0xfc, 0xe7, 0x3f, 0xff, 0xf9, 0xcf, 0x7f, 0xfe, 0xf3,
        0x9f, 0xff, 0xfc, 0xe7, 0x3f, 0xff, 0xf9, 0xcf, 0x7f, 0xfe, 0xf3, 0x9f, 0xff, 0xfc,
        0xe7, 0x3f, 0xff, 0xf9, 0xcf, 0x7f, 0xfe, 0xf3, 0x9f, 0xff, 0xfc, 0xe7, 0x3f, 0xff,
        0xf9, 0xcf, 0x7f, 0xfe, 0xf3, 0x9f, 0xff, 0x8f, 0x00, 0x00,
    };
    enum { frames = 7, header = 32 + frames * 8, pad = 1 << 20, size = sizeof red + 8 + pad };
    uint8_t clip[105 + 9 * frames] = { 'S', 'M', 'K', '2', 64, 1, 0, 0, 240, 0, 0, 0, frames, 0, 0, 0, 50 };
    clip[52] = 1;
    for (int i = 0; i < frames; i++) clip[104 + 4*i] = 4;
    uint8_t *file = (uint8_t *)calloc(1, header + frames * size);
    CHECK(file);
    memcpy(file, "OHBMOV1", 8);
    put32(file+8, FILM_HD_W);
    put32(file+12, FILM_HD_H);
    put32(file+16, frames);
    put32(file+20, sizeof clip);
    put32(file+24, SDL_crc32(0, clip, sizeof clip));
    for (int i = 0; i < frames; i++) {
        uint8_t *frame = file + header + i * size;
        memcpy(frame, red, sizeof red);
        put32(frame+4, size-8);
        memcpy(frame+sizeof red, "JUNK", 4);               /* one picture per group */
        put32(frame+sizeof red+4, pad);
        put32(file+32+8*i, size);
        put32(file+36+8*i, SDL_crc32(0, frame, size));
    }
    put32(file+28, SDL_crc32(0, file+32, 8*frames));

    OhbFilms f = {0};
    SDL_Time now;
    char movie[1300], pack[1300];
    CHECK(SDL_GetCurrentTime(&now));
    CHECK(SDL_snprintf(f.folder, sizeof f.folder, "%sohb-late-%" SDL_PRIs64, SDL_GetBasePath(), now) < (int)sizeof f.folder);
    CHECK(!SDL_GetPathInfo(f.folder, NULL) && SDL_CreateDirectory(f.folder));
    SDL_snprintf(movie, sizeof movie, "%s/TEST.SMK", f.folder);
    SDL_snprintf(pack, sizeof pack, "%s/TEST.ohm", f.folder);
    CHECK(SDL_SaveFile(movie, clip, sizeof clip));
    CHECK(SDL_SaveFile(pack, file, header + frames * size));
    free(file);
    f.pack_folder = f.folder;
    starts = stops = 0;
    f.live = 1;
    SDL_strlcpy(f.next[f.nexts++], "TEST.SMK", sizeof f.next[0]);
    ohb_films_mode(&f, OHB_FILM_REMASTERED);
    CHECK(ohb_films_step(&f, 0) == 2 && f.seen == 1 && f.pack && !f.waiting);
    CHECK(f.picture[0] == 0xffff0000u);
    CHECK(ohb_films_step(&f, .25) == 1 && f.seen == 6 && f.pack && f.waiting);
    CHECK(f.picture[0] == 0xff000000u && f.scale == 4);
    f.live = 0;                                           /* a capture waits for the actual picture */
    CHECK(ohb_films_step(&f, .05) == 1 && f.seen == 7 && f.pack && !f.waiting);
    CHECK(f.picture[0] == 0xffff0000u && starts == 1 && !stops);
    ohb_films_end(&f);
    CHECK(stops == 1 && SDL_RemovePath(movie) && SDL_RemovePath(pack) && SDL_RemovePath(f.folder));
    return 1;
}
#endif

/* Compare the composite to a separate full spatial pass. The two routes
 * should agree down to the last pixel on the panel and the credit ink. */
static int check_overlay(const OhbFilms *f) {
    static uint32_t src[FILM_PIXELS], clean[FILM_PIXELS], ref[FILM_HD_PIXELS];
    if (SDL_strcasestr(f->name, "BRF.SMK")) {
        CHECK(f->overlay == OHB_FILM_PANEL);
        ohb_film_rgb(src, &f->frame);
        ohb_film_clean(clean, src, 1);
        ohb_film_scale(ref, clean, OHB_FILM_ALL, NULL);
        for (int y = 0; y < FILM_HD_H; y++) {
            const int x = y < 654 ? 974 : 0, at = y * FILM_HD_W + x;
            CHECK(!memcmp(f->picture+at, ref+at, (FILM_HD_W-x)*sizeof *ref));
        }
    } else if (!SDL_strcasecmp(f->name, "CREDITS.SMK")) {
        CHECK(f->overlay == OHB_FILM_NAMES);
        ohb_film_rgb(src, &f->frame);
        ohb_film_scale(ref, src, OHB_FILM_ALL, NULL);
        for (int i = 0; i < FILM_PIXELS; i++) {
            const int red = (src[i] >> 16) & 255;
            if ((int)((src[i] >> 8) & 255) <= red+8 || (int)(src[i] & 255) <= red+8) continue;
            for (int k = 0; k < 4; k++) {
                const int at = (4*(i / FILM_W)+k)*FILM_HD_W + 4*(i % FILM_W);
                CHECK(!memcmp(f->picture+at, ref+at, 4*sizeof *ref));
            }
        }
    }
    return 1;
}

static int check_pack(const char *game, const char *folder, const char *name) {
    OhbFilms f = {0};
    ohb_films_find(&f, game);
    f.pack_folder = folder;
    CHECK(ohb_films_add(&f, name));
    ohb_films_mode(&f, OHB_FILM_REMASTERED);
    uint32_t sum = 0;
    Uint64 begin = SDL_GetTicksNS(), worst = 0, elapsed = 0;
    int n = 0;
    for (;;) {
        Uint64 tick = SDL_GetTicksNS();
        int more = ohb_films_step(&f, n ? f.is.seconds : 0);
        if (!more) break;
        Uint64 dt = SDL_GetTicksNS() - tick;
        if (n) worst = SDL_max(worst, dt), elapsed += dt;
        CHECK(f.pack && f.scale == 4 && f.seen == n + 1);
        CHECK(check_overlay(&f));
        sum = SDL_murmur3_32(f.picture, 4*FILM_HD_PIXELS, sum);
        if (n == 1 || n == f.is.frames * 3 / 4) {       /* also switch back late, after read-ahead has wrapped */
            const double at = f.at;
            const uint32_t expected = SDL_murmur3_32(f.picture, 4*FILM_HD_PIXELS, 0);
            ohb_films_mode(&f, OHB_FILM_ORIGINAL);
            CHECK(!f.pack && f.scale == 2);
            ohb_films_mode(&f, OHB_FILM_REMASTERED);
            CHECK(f.pack && f.seen == n+1 && f.at == at);
            CHECK(SDL_murmur3_32(f.picture, 4*FILM_HD_PIXELS, 0) == expected);
        }
        n++;
    }
    CHECK(!f.failed && n == f.is.frames);
    printf("%s %d frames %08x, %.2fs, mean %.3f ms, worst %.3f ms after first frame\n", name, n, sum,
           (double)(SDL_GetTicksNS()-begin)/1e9, (double)elapsed / SDL_max(1,n-1) / 1e6, (double)worst/1e6);
    fflush(stdout);
    ohb_films_end(&f);
    return 1;
}

int main(int argc, char **argv) {
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_EVENTS)) return 1;
    int ok = argc == 1 ? spatial() && lettering() && change() : argc >= 4;
#ifdef OHB_HAVE_WEBP
    if (ok && argc == 1) ok = late_read();
#endif
    for (int i = 3; ok && i < argc; i++) ok = check_pack(argv[1], argv[2], argv[i]);
    SDL_Quit();
    return !ok;
}
