/*
 * films.h - the game's films, system\Story\*.SMK (engine/data/film.h), one
 * after the other: their pictures, as large as the window has room for, and
 * what is heard of them.
 */
#ifndef OHB_FILMS_H
#define OHB_FILMS_H

#include "audio.h"
#include "film_scale.h"
#include "movie_pack.h"

#include <SDL3/SDL.h>

enum { OHB_FILMS = 12 };
typedef struct {
    char      folder[1200];                              /* where they are; empty: they are not here */
    char    **file;                                      /* as they are written there */
    int       files;
    char      next[OHB_FILMS][24];                       /* yet to come */
    int       nexts;
    OhbFilm  *film;                                      /* that is seen, or NULL */
    OhbFilmIs is;
    double    at;                                        /* seconds into it */
    int       failed;                                    /* a short film read in a scripted run */
    int       seen;                                      /* so many of its pictures */
    int       mode;                                      /* requested presentation */
    char      name[24];
    OhbFilmFrame frame;                                  /* borrowed until the next step */
    const char *pack_folder;                             /* override, or NULL */
    OhbMoviePack *pack;                                  /* pictures only, optional */
    int       live, waiting;                            /* window playback, and an Enhanced frame while the reader catches up */
    int       scale;
    OhbFilmArea overlay;                                 /* regions to restore from the source */
    uint32_t *work;                                      /* two 320 by 240 buffers */
    uint32_t *picture;                                   /* the last frame, even after its file closes */
    int       fresh;                                     /* the texture has not got it yet */
    SDL_Texture *texture;
    OhbAudio *audio;                                     /* or NULL */
} OhbFilms;

void ohb_films_find(OhbFilms *f, const char *folder);   /* the folder with the archives, or the one that it is in */
int  ohb_films_add(OhbFilms *f, const char *name);       /* "morbos1.smk", after the others; 0 when it is not here, or "null" */
void ohb_films_mode(OhbFilms *f, int mode);
int  ohb_films_step(OhbFilms *f, double seconds);        /* on by so long; 0 when there is nothing left to see */
void ohb_films_skip(OhbFilms *f);                        /* the one that is seen, for the next */
int ohb_films_draw(OhbFilms *f, SDL_Renderer *r, int w, int h);
void ohb_films_end(OhbFilms *f);

#endif
