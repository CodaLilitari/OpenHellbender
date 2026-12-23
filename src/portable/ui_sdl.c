/* ui_sdl.c - see ui_sdl.h */
#include "ui_sdl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3_ttf/SDL_ttf.h>

extern const unsigned char ohb_font_sign[], ohb_font_text[];
extern const unsigned ohb_font_sign_size, ohb_font_text_size;

static SDL_Renderer *g_r;
static TTF_TextEngine *g_engine;
static OhbCanvas g_canvas;
static SDL_BlendMode g_blend;
static unsigned g_frame;

/* ---- text: a font for each size, a text for each string, the last ones kept ---- */
enum { FONTS = 24, TEXTS = 192 };
static struct { TTF_Font *font; int face, size, ascent; unsigned used; } g_font[FONTS];
static struct { TTF_Text *text; uint32_t hash; int font, n; float w; unsigned used; } g_text[TEXTS];

static void forget_font(int f) {
    for (int i = 0; i < TEXTS; i++)
        if (g_text[i].text && g_text[i].font == f) TTF_DestroyText(g_text[i].text), g_text[i].text = NULL;
    if (g_font[f].font) TTF_CloseFont(g_font[f].font);
    g_font[f].font = NULL;
}
static int font_for(int face, float size) {              /* in halves of a pixel */
    int want = (int)(size * 2 + 0.5f), old = 0;
    if (want < 2) want = 2;
    for (int i = 0; i < FONTS; i++) {
        if (g_font[i].font && g_font[i].face == face && g_font[i].size == want) { g_font[i].used = g_frame; return i; }
        if (!g_font[i].font) { if (g_font[old].font) old = i; }
        else if (g_font[old].font && g_font[i].used < g_font[old].used) old = i;
    }
    forget_font(old);
    SDL_IOStream *io = face == OHB_FONT_SIGN ? SDL_IOFromConstMem(ohb_font_sign, ohb_font_sign_size)
                                             : SDL_IOFromConstMem(ohb_font_text, ohb_font_text_size);
    TTF_Font *f = io ? TTF_OpenFontIO(io, true, (float)want / 2) : NULL;
    if (!f) return -1;
    TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
    g_font[old].font = f, g_font[old].face = face, g_font[old].size = want, g_font[old].used = g_frame;
    g_font[old].ascent = TTF_GetFontAscent(f);
    return old;
}
static int text_for(int face, float size, const char *s, int n) {
    int f = n > 0 ? font_for(face, size) : -1, old = 0, w = 0;
    uint32_t hash = 2166136261u;
    if (f < 0) return -1;
    for (int i = 0; i < n; i++) hash = (hash ^ (uint8_t)s[i]) * 16777619u;
    for (int i = 0; i < TEXTS; i++) {
        if (g_text[i].text && g_text[i].font == f && g_text[i].hash == hash && g_text[i].n == n && !strncmp(g_text[i].text->text, s, (size_t)n)) {
            g_text[i].used = g_frame;
            return i;
        }
        if (!g_text[i].text) { if (g_text[old].text) old = i; }
        else if (g_text[old].text && g_text[i].used < g_text[old].used) old = i;
    }
    if (g_text[old].text) TTF_DestroyText(g_text[old].text);
    g_text[old].text = TTF_CreateText(g_engine, g_font[f].font, s, (size_t)n);
    if (!g_text[old].text) return -1;
    if (!TTF_GetStringSize(g_font[f].font, s, (size_t)n, &w, NULL)) w = 0;   /* its spaces counted too */
    g_text[old].hash = hash, g_text[old].font = f, g_text[old].n = n, g_text[old].used = g_frame, g_text[old].w = (float)w;
    return old;
}
static void draw_text(void *ctx, int font, float size, float x, float y, OhbColor c, const char *s, int n) {
    (void)ctx;
    int t = text_for(font, size, s, n);
    if (t < 0) return;
    TTF_SetTextColor(g_text[t].text, (Uint8)(c >> 16), (Uint8)(c >> 8), (Uint8)c, (Uint8)(c >> 24));
    TTF_DrawRendererText(g_text[t].text, floorf(x + 0.5f), floorf(y + 0.5f) - (float)g_font[g_text[t].font].ascent);
}
static float text_width(void *ctx, int font, float size, const char *s, int n) {
    (void)ctx;
    int t = text_for(font, size, s, n);
    return t < 0 ? 0 : g_text[t].w;
}

/* ---- shapes ---- */
static SDL_FColor of(OhbColor c) {
    return (SDL_FColor){ (float)(c >> 16 & 0xFF) / 255, (float)(c >> 8 & 0xFF) / 255, (float)(c & 0xFF) / 255, (float)(c >> 24) / 255 };
}
static void draw_quad(void *ctx, float x, float y, float w, float h, const OhbColor k[4]) {
    static const int order[6] = { 0, 1, 2, 0, 2, 3 };
    (void)ctx;
    x = floorf(x + 0.5f), y = floorf(y + 0.5f), w = w < 1 ? ceilf(w) : floorf(w + 0.5f), h = h < 1 ? ceilf(h) : floorf(h + 0.5f);
    SDL_Vertex v[4] = { { { x, y }, of(k[0]), { 0, 0 } }, { { x + w, y }, of(k[1]), { 0, 0 } },
                        { { x + w, y + h }, of(k[2]), { 0, 0 } }, { { x, y + h }, of(k[3]), { 0, 0 } } };
    SDL_RenderGeometry(g_r, NULL, v, 4, order, 6);
}
/* Half a pixel in from its edge a shape is whole, half a pixel out it is gone. */
static void draw_poly(void *ctx, const float *xy, int n, OhbColor color) {
    enum { MOST = 80 };
    SDL_Vertex v[2 * MOST];
    int order[3 * (MOST - 2) + 6 * MOST], k = 0;
    SDL_FColor in = of(color), out = in;
    float area = 0;
    (void)ctx;
    if (n < 3 || n > MOST) return;
    out.a = 0;
    for (int i = 0; i < n; i++) {
        const float *a = xy + 2 * i, *b = xy + 2 * ((i + 1) % n);
        area += a[0] * b[1] - b[0] * a[1];
    }
    float turn = area < 0 ? -0.5f : 0.5f;
    for (int i = 0; i < n; i++) {
        const float *a = xy + 2 * ((i + n - 1) % n), *b = xy + 2 * i, *c = xy + 2 * ((i + 1) % n);
        float ux = b[0] - a[0], uy = b[1] - a[1], vx = c[0] - b[0], vy = c[1] - b[1];
        float ul = sqrtf(ux * ux + uy * uy), vl = sqrtf(vx * vx + vy * vy);
        if (ul < 1e-4f) ux = vx, uy = vy, ul = vl;
        if (vl < 1e-4f) vx = ux, vy = uy, vl = ul;
        if (ul < 1e-4f) return;
        float nx = uy / ul + vy / vl, ny = -ux / ul - vx / vl, l = nx * nx + ny * ny;   /* outward, between the two sides' */
        float s = l > 0.2f ? 2 * turn / l : turn;
        nx *= s, ny *= s;
        v[i] = (SDL_Vertex){ { b[0] - nx, b[1] - ny }, in, { 0, 0 } };
        v[n + i] = (SDL_Vertex){ { b[0] + nx, b[1] + ny }, out, { 0, 0 } };
    }
    for (int i = 2; i < n; i++) order[k++] = 0, order[k++] = i - 1, order[k++] = i;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        order[k++] = i, order[k++] = j, order[k++] = n + j;
        order[k++] = i, order[k++] = n + j, order[k++] = n + i;
    }
    SDL_RenderGeometry(g_r, NULL, v, 2 * n, order, k);
}
static void draw_line(void *ctx, const float *xy, int n, int closed, float width, OhbColor color) {
    enum { MOST = 128 };
    SDL_Vertex v[4 * MOST];
    int order[18 * MOST], k = 0;
    SDL_FColor in = of(color), out;
    (void)ctx;
    if (n < 2 || n > MOST) return;
    if (width < 1) in.a *= width, width = 1;             /* thinner than a pixel is fainter */
    out = in, out.a = 0;
    for (int i = 0; i < n; i++) {
        const float *b = xy + 2 * i, *a = i ? b - 2 : closed ? xy + 2 * (n - 1) : b, *c = i + 1 < n ? b + 2 : closed ? xy : b;
        float ux = b[0] - a[0], uy = b[1] - a[1], vx = c[0] - b[0], vy = c[1] - b[1];
        const float ul = sqrtf(ux * ux + uy * uy), vl = sqrtf(vx * vx + vy * vy);
        if (ul > 1e-4f) ux /= ul, uy /= ul;
        if (vl > 1e-4f) vx /= vl, vy /= vl; else vx = ux, vy = uy;
        if (ul <= 1e-4f) ux = vx, uy = vy;
        const float nx = uy + vy, ny = -ux - vx, l = nx * nx + ny * ny, s = l > 0.4f ? 2 / l : 1;   /* across both of its sides */
        const float half[4] = { -width / 2 - 0.5f, -width / 2 + 0.5f, width / 2 - 0.5f, width / 2 + 0.5f };
        for (int j = 0; j < 4; j++) v[4 * i + j] = (SDL_Vertex){ { b[0] + nx * s * half[j], b[1] + ny * s * half[j] }, j == 1 || j == 2 ? in : out, { 0, 0 } };
    }
    for (int i = 0; i + !closed < n; i++) for (int j = 0; j < 3; j++) {
        const int p = 4 * i + j, q = 4 * ((i + 1) % n) + j;
        order[k++] = p, order[k++] = p + 1, order[k++] = q + 1, order[k++] = p, order[k++] = q + 1, order[k++] = q;
    }
    SDL_RenderGeometry(g_r, NULL, v, 4 * n, order, k);
}
static void set_clip(void *ctx, float x, float y, float w, float h) {
    (void)ctx;
    SDL_Rect r = { (int)x, (int)y, (int)(x + w + 0.5f) - (int)x, (int)(y + h + 0.5f) - (int)y };
    SDL_SetRenderClipRect(g_r, w > 0 ? &r : NULL);
}

/* ---- pictures: each in the sizes it was given in ---- */
enum { PICTURES = 96, SIZES = 4 };
static struct { int id; uint32_t *px[SIZES]; int w[SIZES], h[SIZES]; SDL_Texture *t[SIZES]; } g_picture[PICTURES];

void ui_sdl_picture(int id, const uint32_t *argb, int w, int h) {
    int at = -1;
    for (int i = 0; i < PICTURES && at < 0; i++) if (g_picture[i].px[0] && g_picture[i].id == id) at = i;
    if (!argb) {
        for (int k = 0; at >= 0 && k < SIZES; k++) {
            free(g_picture[at].px[k]);
            if (g_picture[at].t[k]) SDL_DestroyTexture(g_picture[at].t[k]);
            g_picture[at].px[k] = NULL, g_picture[at].t[k] = NULL;
        }
        return;
    }
    for (int i = 0; i < PICTURES && at < 0; i++) if (!g_picture[i].px[0]) at = i;
    for (int k = 0; at >= 0 && k < SIZES; k++) {
        if (g_picture[at].px[k]) continue;
        size_t n = (size_t)w * (size_t)h * 4;
        g_picture[at].id = id, g_picture[at].w[k] = w, g_picture[at].h[k] = h;
        if ((g_picture[at].px[k] = (uint32_t *)malloc(n)) != NULL) memcpy(g_picture[at].px[k], argb, n);
        return;
    }
}
/* The one of a picture's sizes that suits this width. */
static SDL_Texture *picture_for(int id, float w) {
    for (int i = 0; i < PICTURES; i++) {
        if (!g_picture[i].px[0] || g_picture[i].id != id) continue;
        int k = 0;
        while (k + 1 < SIZES && g_picture[i].px[k + 1] && (float)g_picture[i].w[k] < w * 0.9f) k++;
        if (!g_picture[i].t[k]) {
            SDL_Texture *t = SDL_CreateTexture(g_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, g_picture[i].w[k], g_picture[i].h[k]);
            if (!t) return NULL;
            SDL_UpdateTexture(t, NULL, g_picture[i].px[k], g_picture[i].w[k] * 4);
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
            g_picture[i].t[k] = t;
        }
        return g_picture[i].t[k];
    }
    return NULL;
}
static int draw_picture(void *ctx, int id, float x, float y, float w, float h, float alpha) {
    (void)ctx;
    SDL_Texture *t = picture_for(id, w);
    if (!t) return 0;
    const float pw = (float)t->w, ph = (float)t->h, s = w / pw < h / ph ? w / pw : h / ph;
    const SDL_FRect to = { x + (w - pw * s) / 2, y + (h - ph * s) / 2, pw * s, ph * s };
    SDL_SetTextureAlphaModFloat(t, alpha);
    SDL_RenderTexture(g_r, t, NULL, &to);
    return 1;
}
static int draw_rows(void *ctx, int id, const float *x, const float *u, int n, const float y[2], const float v[2], OhbColor tint) {
    enum { MOST = 130 };
    SDL_Vertex at[2 * MOST];
    int order[6 * MOST], k = 0;
    (void)ctx;
    SDL_Texture *t = n < 2 || n > MOST ? NULL : picture_for(id, (x[n - 1] - x[0]) / SDL_max(u[n - 1] - u[0], 1e-3f));
    if (!t) return 0;
    for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) at[2 * i + j] = (SDL_Vertex){ { x[i], y[j] }, of(tint), { u[i], v[j] } };
    for (int i = 0; i + 1 < n; i++) for (int j = 0; j < 6; j++) order[k++] = 2 * i + (int[6]){ 0, 2, 3, 0, 3, 1 }[j];
    SDL_SetTextureAlphaModFloat(t, 1);
    SDL_RenderGeometry(g_r, t, at, 2 * n, order, k);
    return 1;
}

void ui_sdl_when(SDL_Time when, char *out, size_t size) {
    static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September",
                                          "October", "November", "December" };
    SDL_DateTime d, now;
    SDL_Time t;
    out[0] = 0;
    if (!SDL_GetCurrentTime(&t) || !SDL_TimeToDateTime(t, &now, true) || !SDL_TimeToDateTime(when, &d, true)) return;
    int days = d.year == now.year ? SDL_GetDayOfYear(now.year, now.month, now.day) - SDL_GetDayOfYear(d.year, d.month, d.day) : 99;
    if (days == 0 || days == 1) snprintf(out, size, "%s, %02d:%02d", days ? "yesterday" : "today", d.hour, d.minute);
    else if (d.year == now.year) snprintf(out, size, "%d %s, %02d:%02d", d.day, months[(d.month + 11) % 12], d.hour, d.minute);
    else snprintf(out, size, "%d %s %d", d.day, months[(d.month + 11) % 12], d.year);
}

/* ---- behind a pause ----
 * Made smaller by halves and larger again, each time through the card's
 * smoothing, a picture is out of focus. */
enum { BLURS = 5 };
static SDL_Texture *g_blur[BLURS];
static int g_blur_w, g_blur_h;

void ui_sdl_backdrop(SDL_Texture *picture, const SDL_FRect *where, float amount) {
    int w = (int)g_canvas.w, h = (int)g_canvas.h;
    if (!g_r || !picture || amount <= 0) return;
    if (w != g_blur_w || h != g_blur_h)
        for (int i = 0; i < BLURS; i++) if (g_blur[i]) SDL_DestroyTexture(g_blur[i]), g_blur[i] = NULL;
    g_blur_w = w, g_blur_h = h;
    /* The first is about 480 lines high, whatever the window's size. */
    int bh = h < 480 ? h : 480, bw = (int)((float)w * (float)bh / (float)h);
    for (int i = 0; i < BLURS; i++) {
        if (!g_blur[i]) {
            int tw = bw >> i < 1 ? 1 : bw >> i, th = bh >> i < 1 ? 1 : bh >> i;
            g_blur[i] = SDL_CreateTexture(g_r, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, tw, th);
            if (!g_blur[i]) return;
            SDL_SetTextureScaleMode(g_blur[i], SDL_SCALEMODE_LINEAR);
            SDL_SetTextureBlendMode(g_blur[i], SDL_BLENDMODE_NONE);
        }
    }
    SDL_Texture *target = SDL_GetRenderTarget(g_r);
    SDL_ScaleMode scale;
    SDL_GetTextureScaleMode(picture, &scale);
    SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_LINEAR);
    SDL_SetRenderTarget(g_r, g_blur[0]);
    float k = (float)bh / (float)h;
    SDL_FRect at = { where->x * k, where->y * k, where->w * k, where->h * k };
    if (where->x > 0.5f || where->y > 0.5f) SDL_RenderTexture(g_r, picture, NULL, NULL);   /* beside it: more of the same */
    SDL_RenderTexture(g_r, picture, NULL, &at);
    SDL_SetTextureScaleMode(picture, scale);
    for (int i = 1; i < BLURS; i++) SDL_SetRenderTarget(g_r, g_blur[i]), SDL_RenderTexture(g_r, g_blur[i - 1], NULL, NULL);
    for (int i = BLURS - 1; i > 1; i--) SDL_SetRenderTarget(g_r, g_blur[i - 1]), SDL_RenderTexture(g_r, g_blur[i], NULL, NULL);
    SDL_SetRenderTarget(g_r, target);
    SDL_SetTextureBlendMode(g_blur[1], SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaModFloat(g_blur[1], amount);
    SDL_RenderTexture(g_r, g_blur[1], NULL, NULL);
    SDL_SetTextureBlendMode(g_blur[1], SDL_BLENDMODE_NONE);
    SDL_SetTextureAlphaModFloat(g_blur[1], 1);
    ohb_shade(&g_canvas, 0, 0, g_canvas.w, g_canvas.h, ohb_fade(0xE6000000u, amount), ohb_fade(0x90000000u, amount));
}

/* ---- */
const OhbCanvas *ui_sdl_begin(SDL_Renderer *r, int w, int h) {
    static int no_text;
    if (r != g_r) ui_sdl_close();
    if (no_text) return NULL;
    if (!g_engine) {
        g_r = r;
        if (!TTF_Init() || !(g_engine = TTF_CreateRendererTextEngine(r))) {
            fprintf(stderr, "[menu] no text: %s\n", SDL_GetError());
            no_text = 1;
            return NULL;
        }
    }
    g_frame++;
    g_canvas = (OhbCanvas){ NULL, (float)w, (float)h, draw_quad, draw_poly, draw_text, text_width, set_clip, draw_picture, draw_rows, draw_line };
    SDL_GetRenderDrawBlendMode(r, &g_blend);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    return &g_canvas;
}
void ui_sdl_end(void) {
    if (!g_r) return;
    SDL_SetRenderClipRect(g_r, NULL);
    SDL_SetRenderDrawBlendMode(g_r, g_blend);
}
void ui_sdl_close(void) {
    if (!g_r) return;
    for (int i = 0; i < FONTS; i++) forget_font(i);
    for (int i = 0; i < PICTURES; i++)
        for (int k = 0; k < SIZES; k++) if (g_picture[i].t[k]) SDL_DestroyTexture(g_picture[i].t[k]), g_picture[i].t[k] = NULL;
    for (int i = 0; i < BLURS; i++) if (g_blur[i]) SDL_DestroyTexture(g_blur[i]), g_blur[i] = NULL;
    if (g_engine) TTF_DestroyRendererTextEngine(g_engine), TTF_Quit();
    g_engine = NULL, g_r = NULL;
}
