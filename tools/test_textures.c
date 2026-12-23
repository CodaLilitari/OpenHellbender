/* Run from the source root, with SDL 3.4 or later, no game and no graphics card:
 * cc -Wall -Wextra tools/test_textures.c -I $PCRECOMP/runtime/recomp32 -I $PCRECOMP/runtime/win32hle \
 *    $(pkg-config --cflags --libs sdl3) -o /tmp/ohb-test-textures && /tmp/ohb-test-textures
 * The game's slots are in a made-up memory, and the pictures go to made-up
 * surfaces; the packs are files in a folder of its own, removed at the end. */
#define RECOMP_TYPES_H                                   /* neither pcrecomp's memory nor its Direct3D */
#define WIN32HLE_H
#include <stdint.h>
static uint8_t guest[0x900000];
#define MEM8(a)  (guest[a])
#define MEM32(a) (*(uint32_t *)(void *)(guest + (a)))
extern void (*hle_d3d_texture_load_hook)(uint32_t surface);
void hle_d3d_texture_smooth(int on);
void hle_d3d_texture_picture(uint32_t surface, const uint32_t *argb, int w, int h);
#include "../src/portable/pack.c"
#include "../src/portable/textures.c"
#undef NDEBUG
#include <assert.h>

void (*hle_d3d_texture_load_hook)(uint32_t surface);
static int g_smooth = -1, g_calls;
static struct { const uint32_t *px; int w, h; } g_up[SLOTS];     /* by surface: 0x1000 + its slot */
void hle_d3d_texture_smooth(int on) { g_smooth = on; }
void hle_d3d_texture_picture(uint32_t surface, const uint32_t *argb, int w, int h) {
    assert(surface >= 0x1000 && surface < 0x1000 + SLOTS);
    g_up[surface - 0x1000].px = argb, g_up[surface - 0x1000].w = w, g_up[surface - 0x1000].h = h, g_calls++;
}

static char g_home[128];
static const char *in_home(const char *file) {
    static char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", g_home, file);
    for (char *c = path + strlen(g_home) + 1; (c = strchr(c, '/')); *c++ = '/') { *c = 0; SDL_CreateDirectory(path); }
    return path;
}
static void write_png(const char *file, SDL_PixelFormat format, int w, int h, SDL_Color c) {
    SDL_Surface *s = SDL_CreateSurface(w, h, format);
    assert(s && SDL_FillSurfaceRect(s, NULL, SDL_MapSurfaceRGBA(s, c.r, c.g, c.b, c.a)) && SDL_SavePNG(s, in_home(file)));
    SDL_DestroySurface(s);
}
static void write_text(const char *file, const char *text, size_t n) {
    FILE *f = fopen(in_home(file), "wb");
    assert(f && fwrite(text, 1, n, f) == n && !fclose(f));
}
/* Red, green and blue without an alpha channel, which SDL_SavePNG always adds. */
static void write_rgb(const char *file, int w, int h, SDL_Color c) {
    size_t row = 1 + 3 * (size_t)w, blocks = (size_t)h, n = 0;           /* a row, uncompressed, is a block of its own */
    uint8_t *out = calloc(1, 100 + blocks * (row + 5)), *at;
    assert(out && row < 65536);
#define PUT(...) do { const uint8_t put[] = { __VA_ARGS__ }; memcpy(out + n, put, sizeof put), n += sizeof put; } while (0)
#define PUT32(v) PUT((uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v))
    PUT(0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R');
    PUT32(w); PUT32(h);
    PUT(8, 2, 0, 0, 0);
    PUT32(SDL_crc32(0, out + 12, 17));
    PUT32(2 + blocks * (row + 5) + 4);
    at = out + n;
    PUT('I', 'D', 'A', 'T', 0x78, 0x01);
    for (int y = 0; y < h; y++) {
        PUT(y == h - 1, (uint8_t)row, (uint8_t)(row >> 8), (uint8_t)~row, (uint8_t)(~row >> 8), 0);
        for (int x = 0; x < w; x++) PUT(c.r, c.g, c.b);
    }
    uint32_t a = 1, b = 0;                               /* zlib's sum */
    for (int y = 0; y < h; y++) for (size_t x = 0; x < row; x++) a = (a + at[6 + (size_t)y * (row + 5) + 5 + x]) % 65521, b = (b + a) % 65521;
    PUT32(b << 16 | a);
    PUT32(SDL_crc32(0, at, (size_t)(out + n - at)));
    PUT(0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82);
    write_text(file, (const char *)out, n);
    free(out);
}
/* As the game does it: the name, the texels, the slot, then IDirect3DTexture::Load. */
static void load(uint32_t slot, const char *name, const char *level, const char *world) {
    strcpy((char *)guest + SLOT_NAMES + 20 * slot, name);
    strcpy((char *)guest + LEVEL_RAW, level), strcpy((char *)guest + LEVEL_ACT, world);
    MEM32(SLOT_NOW) = slot, MEM32(SLOT_SURFACE + 4 * slot) = 0x1000 + slot, MEM32(TEXEL_SIZE) = 64;
    g_up[slot].px = NULL;                                /* the old picture goes with the old texture */
    hle_d3d_texture_load_hook(0x1000 + slot);
}
static uint32_t at(uint32_t slot, int x, int y) { return g_up[slot].px[y * g_up[slot].w + x]; }
static void wait_for(uint32_t slot) {
    for (int i = 0; i < 5000 && !g_up[slot].px; i++) SDL_Delay(1), textures_frame();
    assert(g_up[slot].px);
}

int main(void) {
    static const SDL_Color red = { 255, 0, 0, 255 }, green = { 0, 255, 0, 255 }, blue = { 0, 0, 255, 255 }, half = { 200, 100, 50, 128 };
    snprintf(g_home, sizeof g_home, "/tmp/ohb-textures-%u", (unsigned)SDL_GetTicksNS());
    memset(guest + TEXELS, 7, 64 * 64);
    for (int y = 0; y < 64; y++) memset(guest + TEXELS + 64 * y, 0, 32);        /* the left half is see-through */

    write_png("one/Rock.PNG", SDL_PIXELFORMAT_RGBA32, 128, 128, red);
    write_png("one/HOTH/rock.png", SDL_PIXELFORMAT_RGBA32, 32, 64, green);
    write_png("one/hoth2/ROCK.png", SDL_PIXELFORMAT_RGBA32, 1, 1, blue);
    write_png("one/glass.png", SDL_PIXELFORMAT_RGBA32, 2, 2, half);
    write_rgb("one/fence.png", 512, 256, red);
    write_png("one/big.png", SDL_PIXELFORMAT_RGBA32, 2048, 4096, half);
    write_png("one/strip.png", SDL_PIXELFORMAT_RGBA32, 4096, 1, green);
    write_rgb("one/huge.png", 4100, 2, green);
    write_png("one/not/so/deep.png", SDL_PIXELFORMAT_RGBA32, 2, 2, red);
    write_text("one/text.png", "a text of more than 24 letters", 30);
    write_text("one/short.png", "", 0);
    write_text("one/cut.png", "\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\2\0\0\0\2\10\6\0\0\0\0\0\0\0\0", 33);
    write_text("one/notes.txt", "x", 1);
    SDL_Surface *s = SDL_CreateSurface(2, 1, SDL_PIXELFORMAT_INDEX8);   /* a palette with a clear colour in it */
    SDL_Color pair[2] = { half, { 9, 9, 9, 0 } };
    assert(s && SDL_SetPaletteColors(SDL_CreateSurfacePalette(s), pair, 0, 2));
    ((uint8_t *)s->pixels)[0] = 0, ((uint8_t *)s->pixels)[1] = 1;
    assert(SDL_SavePNG(s, in_home("one/pal.png")));
    SDL_DestroySurface(s);
    write_png("two/rock.png", SDL_PIXELFORMAT_RGBA32, 64, 64, blue);
    write_png("one/shadow.png", SDL_PIXELFORMAT_RGBA32, 64, 64, blue);       /* never used */
    write_png("SMOOTH.png", SDL_PIXELFORMAT_RGBA32, 1, 1, blue);
    write_text(".hidden/x", "x", 1), write_text("smooth/x", "x", 1), write_text("Alpha pack/x", "x", 1);

    char name[8][TEXTURES_NAME];
    for (int threads = 0; threads < 2; threads++) {
        textures_init(g_home, !threads);
        assert(textures_packs(name, 8) == 3 && !strcmp(name[0], "Alpha pack") && !strcmp(name[1], "one") && !strcmp(name[2], "two"));
        assert(textures_packs(name, 1) == 1);
        assert(textures_use("game") && !g_smooth && textures_use("smooth") && g_smooth == 1);
        load(0, "ROCK.RAW", "hoth3.raw", "hoth.act");
        assert(!g_up[0].px);
        assert(!textures_use("none") && g_smooth == 1 && !textures_use("") && !textures_use("SMOOTH.png"));

        assert(textures_use("one") && g_npic == 13);
        wait_for(0);                                     /* it was loaded before the pack was chosen */
        assert(g_up[0].w == 32 && g_up[0].h == 64 && at(0, 31, 63) == 0xFF00FF00u);          /* a world's */
        load(1, "rock.raw", "hoth2.raw", "hoth.act"), wait_for(1);
        assert(g_up[1].w == 1 && at(1, 0, 0) == 0xFF0000FFu);                                /* a level's */
        load(2, "Rock.Raw", "morbos.raw", "morbos.act"), wait_for(2);
        assert(g_up[2].w == 128 && at(2, 5, 5) == 0xFFFF0000u);                              /* all the others' */
        load(3, "GLASS.RAW", "morbos.raw", "morbos.act"), wait_for(3);
        assert(at(3, 0, 0) == 0x80C86432u && at(3, 1, 1) == 0x80C86432u);
        load(4, "PAL.RAW", "morbos.raw", "morbos.act"), wait_for(4);
        assert(at(4, 0, 0) == 0x80C86432u && at(4, 1, 0) == 0x00090909u);
        load(5, "FENCE.RAW", "morbos.raw", "morbos.act"), wait_for(5);                       /* no alpha: the game's holes */
        assert(g_up[5].w == 512 && at(5, 0, 9) == 0x00FF0000u && at(5, 250, 9) == 0x00FF0000u && at(5, 511, 0) == 0xFFFF0000u && at(5, 262, 255) == 0xFFFF0000u);
        assert(at(5, 255, 100) >> 24 > 60 && at(5, 255, 100) >> 24 < 128 && (at(5, 255, 100) & 0xFFFFFF) == 0xFF0000u);
        load(6, "BIG.RAW", "morbos.raw", "morbos.act"), wait_for(6);
        assert(g_up[6].w == 512 && g_up[6].h == 1024 && at(6, 511, 1023) == 0x80C86432u);
        load(7, "STRIP.RAW", "morbos.raw", "morbos.act"), wait_for(7);
        assert(g_up[7].w == 1024 && g_up[7].h == 1 && at(7, 1023, 0) == 0xFF00FF00u);
        static const char *const wrong[] = { "HUGE.RAW", "TEXT.RAW", "SHORT.RAW", "CUT.RAW", "DEEP.RAW", "NOTES.RAW", "NOTHING.RAW", "SHADOW.RAW" };
        for (uint32_t i = 0; i < 8; i++) load(10 + i, wrong[i], "morbos.raw", "morbos.act");
        for (int i = 0; i < 50; i++) SDL_Delay(1), textures_frame();
        for (uint32_t i = 0; i < 8; i++) assert(!g_up[10 + i].px);
        int calls = g_calls;                             /* a texture that is in none of the slots */
        MEM32(SLOT_NOW) = 8, hle_d3d_texture_load_hook(0x1234), MEM32(SLOT_NOW) = 99999, hle_d3d_texture_load_hook(0x1000);
        assert(g_calls == calls);
        load(1, "OTHER.RAW", "hoth2.raw", "hoth.act");   /* the game puts another texture into the slot */
        assert(!g_up[1].px);

        assert(textures_use("two"));                     /* another pack while the game runs */
        wait_for(0), wait_for(2);
        assert(at(0, 0, 0) == 0xFF0000FFu && at(2, 0, 0) == 0xFF0000FFu && !g_up[1].px && !g_up[3].px && !g_up[6].px);
        assert(textures_use(in_home("one")) && textures_use("smooth"));
        for (int i = 0; i < SLOTS; i++) assert(!g_up[i].px);
    }

    /* More than is kept, and packs changed while the threads read. */
    char file[64], raw[24];
    for (int i = 0; i < 80; i++) {
        snprintf(file, sizeof file, "many/t%d.png", i);
        write_png(file, SDL_PIXELFORMAT_RGBA32, 1024, 1024, (SDL_Color){ (Uint8)i, 1, 2, 255 });
    }
    assert(textures_use("many"));
    for (int i = 0; i < 80; i++) {
        snprintf(raw, sizeof raw, "T%d.RAW", i);
        load((uint32_t)i % 4, raw, "ship.raw", "ship.act"), wait_for((uint32_t)i % 4);
        assert(at((uint32_t)i % 4, 1000, 1000) == (0xFF000102u | (uint32_t)i << 16) && g_bytes <= (size_t)KEPT + (8 << 20));
    }
    assert(g_bytes > KEPT - (8 << 20) && g_pic[0].state == UNREAD);      /* t0: the first to go */
    load(9, "T0.RAW", "ship.raw", "ship.act"), wait_for(9);
    assert(at(9, 0, 0) == 0xFF000102u);
    for (int i = 0; i < 60; i++) {
        assert(textures_use(i % 3 ? "many" : i % 2 ? "one" : "smooth"));
        for (int k = 0; k < 12; k++) snprintf(raw, sizeof raw, "T%d.RAW", (i * 7 + k) % 80), load((uint32_t)k, raw, "ship.raw", "ship.act");
        for (int k = 0; k < i % 5; k++) SDL_Delay(1), textures_frame();
    }
    assert(textures_use("smooth") && !g_bytes);

    int n = 0;
    char **left = SDL_GlobDirectory(g_home, NULL, 0, &n);
    assert(left && strncmp(g_home, "/tmp/ohb-textures-", 18) == 0);
    for (int pass = 0; pass < 4; pass++) for (int i = n; i--;) SDL_RemovePath(in_home(left[i]));
    SDL_free(left);
    assert(SDL_RemovePath(g_home));
    printf("test_textures: all checks passed\n");
    return 0;
}
