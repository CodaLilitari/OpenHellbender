/* Optional, picture-only companions to the Story films. The original film still
 * controls the clock, sound, skips, and which frame can be displayed. */
#ifndef OHB_MOVIE_PACK_H
#define OHB_MOVIE_PACK_H

#include <stddef.h>
#include <stdint.h>

enum { OHB_FILM_ORIGINAL, OHB_FILM_ENHANCED, OHB_FILM_REMASTERED, OHB_FILM_MODES };
typedef struct OhbMoviePack OhbMoviePack;
/* Borrowed for ohb_movie_open only. Use the compressed bytes already
 * held by the player, or a separate file stream if data is NULL. */
typedef struct {
    const char *path;
    const uint8_t *data;
    size_t bytes;
} OhbMovieSource;

/* folder NULL: cinematics beside the program. Start reading at the
 * zero-based first frame, also when changing modes during a film.
 * Missing or mismatched packs return NULL. Read one picture at a time
 * into FILM_HD_PIXELS words, from a single display thread. */
OhbMoviePack *ohb_movie_open(const char *folder, const char *name,
                             const OhbMovieSource *original, int frames, int first);
/* 1 for a decoded picture, 0 for a failed read. During live playback
 * OHB_MOVIE_LATE leaves the pack active and asks for the live filter on
 * this frame. Offline screenshots and tests always wait for their data. */
enum { OHB_MOVIE_LATE = -1 };
int  ohb_movie_read(OhbMoviePack *pack, int index, uint32_t *pixels, int live);
void ohb_movie_close(OhbMoviePack *pack);

#endif
