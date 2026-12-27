/*
 * film.h - STORY\*.SMK, the game's films: pictures of 256 colors and one track
 * of sound, as RAD's Smacker packed them in 1996 (SMK2). One frame after the
 * other, from a file that stays open.
 */
#ifndef OHB_FILM_H
#define OHB_FILM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct OhbFilm OhbFilm;
typedef struct {
    int    w, h, frames;
    double seconds;                                      /* that a frame lasts */
    int    rate, channels;                               /* of its sound; 0 for none */
} OhbFilmIs;
typedef struct {
    const uint8_t *picture;                              /* w x h numbers of colors, the top row first */
    uint8_t (*color)[3];                                 /* 256 times red, green, blue */
    const int16_t *sound;                                /* what comes with it: left and right in turn when there are two channels */
    int samples;                                         /* so many for each channel */
} OhbFilmFrame;

OhbFilm *ohb_film_open(const char *path, OhbFilmIs *is); /* NULL when there is no such film */
/* Takes ownership of the file, even when it cannot be read. */
OhbFilm *ohb_film_open_file(FILE *file, OhbFilmIs *is);
/* Optionally keep the compressed file for a checksum and subsequent reads.
 * Keeps the current frame. The bytes belong to f until close. Returns NULL
 * for a file over the limit or when buffering is unavailable. */
const uint8_t *ohb_film_preload(OhbFilm *f, size_t limit, size_t *bytes);
void ohb_film_close(OhbFilm *f);
/* The next one, there till the one after it is asked for; 0 when the film is over, or what follows makes no sense. */
int  ohb_film_next(OhbFilm *f, OhbFilmFrame *out);
/* All of its sound from its beginning on, for free(), and how many samples that are for each channel; NULL for none. The next frame is the first again. */
int16_t *ohb_film_sound(OhbFilm *f, int *samples);

#endif
