/* films.c - see films.h */
#include "films.h"
#include "local_file.h"

#include <stdlib.h>

enum { WIDEST = 1024 };                                  /* the game's have 320 columns */

void ohb_films_find(OhbFilms *f, const char *folder) {
    static const char *const in[] = { "", "system/", "SYSTEM/", "data/", "DATA/" };
    for (size_t i = 0; i < SDL_arraysize(in) && !f->files; i++) for (int k = 0; k < 3 && !f->files; k++) {
        SDL_snprintf(f->folder, sizeof f->folder, "%s/%s%s", folder, in[i], k == 0 ? "Story" : k == 1 ? "STORY" : "story");
        SDL_free(f->file);
        f->file = SDL_GlobDirectory(f->folder, "*.smk", SDL_GLOB_CASEINSENSITIVE, &f->files);
        if (!f->file) f->files = 0;
    }
}
int ohb_films_add(OhbFilms *f, const char *name) {
    for (int i = 0; i < f->files && f->nexts < OHB_FILMS; i++) {
        if (SDL_strcasecmp(f->file[i], name)) continue;
        SDL_strlcpy(f->next[f->nexts++], f->file[i], sizeof f->next[0]);
        return 1;
    }
    return 0;
}

static void close_film(OhbFilms *f) {
    if (f->film) ohb_audio_film_over(f->audio), ohb_film_close(f->film);
    ohb_movie_close(f->pack), f->pack = NULL;
    free(f->work), f->work = NULL;
    f->film = NULL;
    SDL_zero(f->frame);
}

static OhbFilmArea overlay(const char *name) {
    /* These films mix caption cards and camera readouts with action. */
    static const char *const titles[] = {
        "INTRO.SMK", "MORBOS1.SMK", "EYRIE1.SMK", "IOWAH1.SMK", "KRESH1.SMK", "CHIMERA1.SMK",
        "EJECT.SMK", "ASTROUT.SMK", "SNOWOUT.SMK", "SHIV1OUT.SMK"
    };
    if (SDL_strcasestr(name, "BRF.SMK")) return OHB_FILM_PANEL;
    if (!SDL_strcasecmp(name, "CREDITS.SMK")) return OHB_FILM_NAMES;
    for (size_t i = 0; i < SDL_arraysize(titles); i++)
        if (!SDL_strcasecmp(name, titles[i])) return OHB_FILM_LABELS;
    return OHB_FILM_ALL;
}

/* Reserve the live filter's buffers even when a good pack is present. If
 * a later picture is bad we can still draw that very frame from the SMK. */
static void choose(OhbFilms *f) {
    ohb_movie_close(f->pack), f->pack = NULL;
    f->scale = 2;
    if (f->is.w != FILM_W || f->is.h != FILM_H) return;
    /* Reading one frame from slow storage can stall even the default movie.
     * Cache the compressed file before starting its clock. The sound, pack
     * check and pictures share the same bytes across mode changes. */
    OhbMovieSource original = {0};
    if (f->live || f->mode != OHB_FILM_ORIGINAL)
        original.data = ohb_film_preload(f->film, 32u << 20, &original.bytes);
    if (f->mode == OHB_FILM_ORIGINAL) return;
    if (!f->work) {
        uint32_t *work = (uint32_t *)malloc(2 * FILM_PIXELS * sizeof *work);
        if (!work) return;
        uint32_t *big = (uint32_t *)realloc(f->picture, FILM_HD_PIXELS * sizeof *big);
        if (!big) { free(work); return; }
        f->work = work;
        f->picture = big;
    }
    f->scale = 4;
    f->overlay = overlay(f->name);
    if (f->mode == OHB_FILM_REMASTERED) {
        char path[1300];
        SDL_snprintf(path, sizeof path, "%s/%s", f->folder, f->name);
        original.path = path;
        f->pack = ohb_movie_open(f->pack_folder, f->name, &original, f->is.frames, SDL_max(0, f->seen-1));
        SDL_Log("%s: %s", f->name, f->pack ? "Remastered 1280x960" : "no matching movie pack, using Enhanced");
    } else SDL_Log("%s: Enhanced 1280x960", f->name);
}

static int open_next(OhbFilms *f) {
    char path[1300];
    while (!f->film && f->nexts) {
        SDL_strlcpy(f->name, f->next[0], sizeof f->name);
        SDL_snprintf(path, sizeof path, "%s/%s", f->folder, f->name);
        SDL_memmove(f->next, f->next + 1, (size_t)--f->nexts * sizeof *f->next);
        if (!(f->film = ohb_film_open_file(ohb_open_local(path), &f->is)) || f->is.w > WIDEST) { SDL_Log("%s: not a film that can be shown", path), close_film(f); continue; }
        free(f->picture), f->picture = (uint32_t *)calloc((size_t)f->is.w * (size_t)f->is.h, 4 * sizeof *f->picture);
        if (!f->picture) { close_film(f); continue; }
        f->seen = 0;
        choose(f);
        int n = 0;
        int16_t *sound = f->audio ? ohb_film_sound(f->film, &n) : NULL;
        for (int i = 0; sound && f->is.channels == 2 && i < n; i++) sound[i] = (int16_t)((sound[2 * i] + sound[2 * i + 1]) / 2);
        ohb_audio_film(f->audio, sound, n, f->is.rate);
        f->at = 0, f->fresh = 1;
    }
    return f->film != NULL;
}
/* Twice as wide and as high: each new point is a quarter of the way between two of the film's, on a curve through the four that are nearest. */
static void double_it(uint32_t *out, const OhbFilmFrame *frame, int w, int h) {
    static int16_t row[4][2 * WIDEST * 3];               /* four of the film's rows, wider already */
    static const int8_t near[2][4] = { { -3, 29, 111, -9 }, { -9, 111, 29, -3 } };   /* in 128ths, for a point before one of the film's and after it */
    int have[4] = { -1, -1, -1, -1 };
    for (int y = 0; y < 2 * h; y++) {
        const int8_t *n = near[y & 1];
        const int16_t *r[4];
        for (int k = 0; k < 4; k++) {
            const int from = SDL_clamp((y + 1) / 2 - 2 + k, 0, h - 1);
            const uint8_t *line = frame->picture + from * w;
            int16_t *to = row[from & 3];
            r[k] = to;
            if (have[from & 3] == from) continue;
            have[from & 3] = from;
            for (int x = 0; x < 2 * w; x++, to += 3) {
                const int8_t *m = near[x & 1];
                const uint8_t *c[4];
                for (int i = 0; i < 4; i++) c[i] = frame->color[line[SDL_clamp((x + 1) / 2 - 2 + i, 0, w - 1)]];
                for (int i = 0; i < 3; i++) to[i] = (int16_t)((m[0] * c[0][i] + m[1] * c[1][i] + m[2] * c[2][i] + m[3] * c[3][i]) >> 1);
            }
        }
        for (int x = 0; x < 6 * w; x += 3) {
            uint32_t p = 0xFF;
            for (int i = x; i < x + 3; i++) {
                const int v = (n[0] * r[0][i] + n[1] * r[1][i] + n[2] * r[2][i] + n[3] * r[3][i] + (1 << 12)) >> 13;
                p = p << 8 | (uint32_t)SDL_clamp(v, 0, 255);
            }
            *out++ = p;
        }
    }
}
static void picture(OhbFilms *f, const OhbFilmFrame *frame) {
    f->waiting = 0;
    if (f->scale == 2) {
        double_it(f->picture, frame, f->is.w, f->is.h);
        return;
    }
    if (f->pack) {
        const int got = ohb_movie_read(f->pack, f->seen-1, f->picture, f->live);
        if (got > 0) {
            if (f->overlay != OHB_FILM_ALL) {
                ohb_film_rgb(f->work, frame);
                ohb_film_scale(f->picture, f->work, f->overlay, frame);
            }
            return;
        }
        if (got == OHB_MOVIE_LATE) f->waiting = 1;
        else {
            SDL_Log("Movie pack frame %d unreadable, continuing with Enhanced", f->seen);
            ohb_movie_close(f->pack), f->pack = NULL;
        }
    }
    ohb_film_rgb(f->work, frame);
    ohb_film_clean(f->work + FILM_PIXELS, f->work, f->overlay == OHB_FILM_PANEL);
    ohb_film_scale(f->picture, f->work + FILM_PIXELS, OHB_FILM_ALL, NULL);
}

/* F10 can change the picture over a paused film. The decoder still owns
 * this frame until the next step. Keep the same position and audio. */
void ohb_films_mode(OhbFilms *f, int mode) {
    if (mode == f->mode) return;
    f->mode = mode;
    if (f->film && f->seen) {
        choose(f);
        picture(f, &f->frame);
        f->fresh = 1;
    }
}

int ohb_films_step(OhbFilms *f, double seconds) {
    int got = 0;
    if (f->film && (f->at += seconds) + 1e-9 >= f->is.frames * f->is.seconds) close_film(f);
    const int begins = !f->film;
    if (begins && !open_next(f)) return 0;
    const int due = SDL_min((int)((f->at + 1e-9) / f->is.seconds) + 1, f->is.frames);
    for (; f->seen < due; f->seen++) if (!(got = ohb_film_next(f->film, &f->frame))) {
        SDL_Log("Cannot read film frame %d of %d", f->seen + 1, f->is.frames);
        close_film(f);
        f->failed = 1;
        return f->nexts != 0;                           /* a missing frame need not cut off the next film */
    }
    if (got) picture(f, &f->frame), f->fresh = 1;
    return begins ? 2 : 1;
}
void ohb_films_skip(OhbFilms *f) { close_film(f); }
int ohb_films_draw(OhbFilms *f, SDL_Renderer *r, int w, int h) {
    if (!f->picture || !f->seen) return 0;                /* a still can use the last frame at the end */
    const int pw = f->scale * f->is.w, ph = f->scale * f->is.h;
    if (f->texture && (f->texture->w != pw || f->texture->h != ph)) SDL_DestroyTexture(f->texture), f->texture = NULL;
    if (!f->texture) {
        if (!(f->texture = SDL_CreateTexture(r, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, pw, ph))) return 0;
        SDL_SetTextureScaleMode(f->texture, SDL_SCALEMODE_LINEAR), SDL_SetTextureBlendMode(f->texture, SDL_BLENDMODE_NONE);
        f->fresh = 1;
    }
    if (f->fresh && !SDL_UpdateTexture(f->texture, NULL, f->picture, pw * 4)) return 0;
    f->fresh = 0;
    const float scale = SDL_min((float)w / (float)pw, (float)h / (float)ph), sw = scale * (float)pw, sh = scale * (float)ph;
    const SDL_FRect to = { ((float)w - sw) / 2, ((float)h - sh) / 2, sw, sh };
    return SDL_RenderTexture(r, f->texture, NULL, &to);
}
void ohb_films_end(OhbFilms *f) {
    close_film(f);
    if (f->texture) SDL_DestroyTexture(f->texture);
    SDL_free(f->file), free(f->picture);
    f->file = NULL, f->picture = NULL, f->texture = NULL, f->files = f->nexts = 0;
}
