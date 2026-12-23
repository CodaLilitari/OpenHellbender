/*
 * saves.h - saved games: a folder with a file for each. In one is what the
 * menus say of it, what he had as the mission began, a small picture, and the
 * flight as it was (engine/flight/keep.h). When this program cannot go on with
 * the flight, because it is another one's, the mission begins again.
 */
#ifndef OHB_SAVES_H
#define OHB_SAVES_H

#include "battle.h"

#include <SDL3/SDL.h>

enum { OHB_SAVES = 48, OHB_SAVE_NAME = 48 };
typedef struct {
    char     file[64], name[OHB_SAVE_NAME];              /* the file's, without its folder; and the player's */
    char     level[16];                                  /* "KREASH2" */
    int      difficulty;
    SDL_Time when;
    int      armed;                                      /* he came with arms from the mission before: */
    OhbArms  arms;
    Sint64   picture, flight;                            /* how many bytes each has in the file, or 0 */
    Sint64   from;                                       /* where the first of the two begins */
} OhbSaved;
typedef struct {
    char     folder[1100];                               /* with a / at its end */
    OhbSaved save[OHB_SAVES];                            /* the newest first */
    int      saves;
} OhbSaves;

#define OHB_AUTOMATIC "Automatic"                        /* the names of the ones that nobody named */
#define OHB_QUICK     "Quick save"

void ohb_saves_find(OhbSaves *s, const char *folder);
/* Under the name that is in it, in place of one that has it. picture and flight may be NULL. 0, and SDL_GetError, when it cannot be written. */
int  ohb_saves_write(OhbSaves *s, const OhbSaved *what, SDL_Surface *picture, const void *flight, size_t size);
/* What was in one of them, for SDL_free; NULL when it was nothing, or is damaged. */
void        *ohb_saves_flight(const OhbSaves *s, int save, size_t *size);
SDL_Surface *ohb_saves_picture(const OhbSaves *s, int save);
int  ohb_saves_named(const OhbSaves *s, const char *name);   /* which one has it, or -1 */
int  ohb_saves_forget(const OhbSaves *s, int save);          /* off the disk */

#endif
