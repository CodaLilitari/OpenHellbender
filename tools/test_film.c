/*
 * test_film.c - the films' decoder (src/engine/data/film.c) on a film of two
 * frames that it makes itself, whole and damaged. With names of films it says
 * what they are, and with --raw writes one's pictures (24 bits) or its sound
 * (16 bits) to compare with another decoder's:
 *
 *   test_film --raw picture MORBBRF.SMK | md5sum
 *   ffmpeg -i MORBBRF.SMK -f rawvideo -pix_fmt rgb24 - | md5sum
 *   test_film --raw sound MORBBRF.SMK | md5sum
 *   ffmpeg -i MORBBRF.SMK -f s16le - | md5sum
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "film.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

enum { SAMPLES = 50 };
static uint8_t g_film[1024];
static size_t g_size;
static int g_bit;                                        /* of the byte that is being filled */

static void byte(int v) { g_film[g_size++] = (uint8_t)v, g_bit = 8; }
static void dword(uint32_t v) { for (int i = 0; i < 4; i++) byte((int)(v >> 8 * i & 255)); }
static void bits(uint32_t v, int n) {
    for (int i = 0; i < n; i++, g_bit++) {
        if (g_bit == 8) g_film[g_size++] = 0, g_bit = 0;
        g_film[g_size - 1] |= (uint8_t)((v >> i & 1) << g_bit);
    }
}
static void put(size_t at, uint32_t v) { for (int i = 0; i < 4; i++) g_film[at + (size_t)i] = (uint8_t)(v >> 8 * i); }

/* 8 x 8, four blocks: each is of color 7, or as it was. A sound that rises by 2 with each sample. */
static void make(void) {
    memset(g_film, 0, sizeof g_film), g_size = 0, g_bit = 8;
    memcpy(g_film, "SMK2", 4), g_size = 4;
    dword(8), dword(8), dword(2), dword(50), dword(0);   /* 50 ms a frame */
    for (int i = 0; i < 7; i++) dword(0);
    for (int i = 0; i < 5; i++) dword(0);                /* how long the trees are: the first below */
    dword(0xC0000000u | 11025);
    for (int i = 0; i < 7; i++) dword(0);
    assert(g_size == 104);
    dword(0), dword(0), byte(3), byte(0);                /* the frames' sizes, below; the first has colors and sound */
    const size_t trees = g_size;
    bits(0, 3);                                          /* no shapes, no pairs of colors, no whole blocks; and the kinds: */
    bits(1, 1);
    bits(1, 1), bits(1, 1), bits(0, 1), bits(3, 8), bits(0, 1), bits(2, 8), bits(0, 1);   /* low bytes: 0 is a 3, 1 is a 2 */
    bits(1, 1), bits(1, 1), bits(0, 1), bits(7, 8), bits(0, 1), bits(0, 8), bits(0, 1);   /* high bytes: 0 is a 7, 1 is a 0 */
    bits(0xFFFF, 16), bits(0xFFFE, 16), bits(0xFFFD, 16);
    bits(1, 1), bits(0, 1), bits(0, 2), bits(0, 1), bits(3, 2), bits(0, 1);               /* 0 is one block of color 7, 1 is one as it was */
    put(52, (uint32_t)(g_size - trees)), g_bit = 8;
    size_t from = g_size;
    byte(2), byte(0x86), byte(63), byte(0), byte(16), byte(0xFF), byte(0xF7), byte(0);    /* 7 as they are, one new, all the others as they are */
    const size_t sound = g_size;
    dword(0), dword(SAMPLES);
    bits(1, 3), bits(1, 1), bits(0, 1), bits(2, 8), bits(0, 1), bits(100, 8);             /* one channel, 8 bits; each 2 more than the last, from 100 on */
    put(sound, (uint32_t)(g_size - sound)), g_bit = 8;
    bits(4, 4);                                          /* new, new, as it was, new */
    while ((g_size - from) % 4) byte(0);
    put(104, (uint32_t)(g_size - from)), from = g_size, g_bit = 8;
    bits(15, 4);
    while ((g_size - from) % 4) byte(0);
    put(108, (uint32_t)(g_size - from));
}
static OhbFilm *open_made(OhbFilmIs *is, size_t n) {
    FILE *f = fopen("test_film.smk", "wb");
    assert(f && fwrite(g_film, 1, n, f) == n && !fclose(f));
    return ohb_film_open("test_film.smk", is);
}
static void whole(int preload) {
    OhbFilmIs is;
    OhbFilmFrame f;
    make();
    OhbFilm *film = open_made(&is, g_size);
    assert(film && is.w == 8 && is.h == 8 && is.frames == 2 && is.seconds == 0.05 && is.rate == 11025 && is.channels == 1);
    int n;
    size_t bytes;
    if (preload == 1) {
        assert(!ohb_film_preload(film, g_size-1, &bytes));
        const uint8_t *data = ohb_film_preload(film, g_size, &bytes);
        assert(data && bytes == g_size && !memcmp(data, g_film, bytes));
        assert(ohb_film_preload(film, g_size, &bytes) == data);
    }
    int16_t *all = ohb_film_sound(film, &n);
    assert(all && n == SAMPLES);
    for (int k = 0; k < 2; k++) {
        if (k && preload == 2) {
            assert(!ohb_film_preload(film, g_size-1, &bytes));
            const uint8_t *data = ohb_film_preload(film, g_size, &bytes);
            assert(data && bytes == g_size && !memcmp(data, g_film, bytes));
        }
        assert(ohb_film_next(film, &f) && f.samples == (k ? 0 : SAMPLES));
        for (int i = 0; i < 64; i++) assert(f.picture[i] == (i / 32 && i % 8 < 4 ? 0 : 7));   /* the third block is the lower left one */
        assert(f.color[7][0] == 255 && f.color[7][1] == 0 && f.color[7][2] == 65 && f.color[8][0] == 0);
        for (int i = 0; !k && i < SAMPLES; i++) assert(f.sound[i] == (100 + 2 * i - 128) * 256 && all[i] == f.sound[i]);
    }
    assert(!ohb_film_next(film, &f) && !ohb_film_next(film, &f));
    if (preload) {
        int again;
        int16_t *repeated = ohb_film_sound(film, &again);
        assert(repeated && again == n && !memcmp(all, repeated, (size_t)n * sizeof *all));
        assert(ohb_film_next(film, &f) && f.samples == SAMPLES);
        free(repeated);
    }
    free(all), ohb_film_close(film);
}
/* Whatever is wrong with it: no more than an early end. */
static void damaged(void) {
    OhbFilmIs is;
    OhbFilmFrame f;
    unsigned r = 5;
    int opened = 0;
    for (int i = 0; i < 1200; i++) {
        make();
        for (int k = 0; k <= i % 4; k++) r = r * 1103515245u + 12345u, g_film[(r >> 8) % g_size] = (uint8_t)(r >> 24);
        OhbFilm *film = open_made(&is, i % 3 ? g_size : (r >> 4) % g_size);
        if (!film) continue;
        int n;
        if (i % 2) {
            size_t size;
            assert(ohb_film_preload(film, sizeof g_film, &size) && size <= g_size);
        }
        free(ohb_film_sound(film, &n));
        for (n = 0; n < 100 && ohb_film_next(film, &f); n++) {}
        opened++, ohb_film_close(film);
    }
    assert(opened > 300 && !ohb_film_open("no such film", &is));
    remove("test_film.smk");
}

int main(int argc, char **argv) {
    const int raw = argc == 4 && !strcmp(argv[1], "--raw"), sound = raw && !strcmp(argv[2], "sound");
    for (int i = raw ? 3 : 1; i < argc; i++) {
        OhbFilmIs is;
        OhbFilmFrame f;
        OhbFilm *film = ohb_film_open(argv[i], &is);
        int n = 0, samples = 0;
        if (!film) { fprintf(stderr, "%s: no film\n", argv[i]); return 1; }
        for (; ohb_film_next(film, &f); n++) {
            samples += f.samples;
            if (sound) fwrite(f.sound, 2, (size_t)(f.samples * is.channels), stdout);
            else for (int k = 0; raw && k < is.w * is.h; k++) fwrite(f.color[f.picture[k]], 1, 3, stdout);
        }
        fprintf(stderr, "%s: %d x %d, %d of %d frames, %.1f seconds, %d samples at %d\n", argv[i], is.w, is.h, n, is.frames, is.frames * is.seconds, samples, is.rate);
        ohb_film_close(film);
        if (n != is.frames) return 1;
    }
    if (argc > 1) return 0;
    whole(0), whole(1), whole(2), damaged();
    puts("film: OK");
    return 0;
}
