/*
 * saves.h - saved games: a folder with a file for each. In one is what the
 * menus say of it, what he had as the mission began, a small picture, and the
 * flight as it was (engine/flight/keep.h). When this program cannot go on with
 * the flight, because it is another one's, the mission begins again.
 *
 * After them come those of the original, *.hel (engine/data/hel.h): in
 * its own folder, data, or in ours when somebody has put them there. One can go
 * on from them; they are never written to or deleted.
 */
#ifndef OHB_SAVES_H
#define OHB_SAVES_H

#include "battle.h"
#include "campaign.h"

#include <SDL3/SDL.h>

enum { OHB_RECENT = 48, OHB_OUR_SAVES = OHB_RECENT + 2, OHB_THEIR_SAVES = 40, OHB_SAVES = OHB_OUR_SAVES + OHB_THEIR_SAVES, OHB_SAVE_NAME = 48 };
typedef enum { OHB_SAVED_HERE, OHB_ORIGINAL_HERE /* put into our folder */, OHB_ORIGINAL_THERE /* in its own */ } OhbSavedBy;
typedef struct {
    char     file[64], name[OHB_SAVE_NAME];              /* the file's, without its folder; and the player's */
    char     level[16];                                  /* "KREASH2" */
    OhbSavedBy by;
    int      difficulty;
    SDL_Time when;
    int      armed;                                      /* he came with arms from the mission before: */
    OhbArms  arms;
    Sint64   picture, flight;                            /* how many bytes each has in the file, or 0 */
    Uint64   header_sum;                                /* notice a replaced file between the menu and Load */
    Sint64   from;                                       /* where the first of the two begins */
} OhbSaved;
typedef struct {
    char     folder[1100];                               /* with a / at its end */
    char     data[1100];                                 /* the original's, too; or empty */
    const OhbCampaign *campaign;                         /* its missions go by numbers. NULL: its saves are left out */
    OhbSaved save[OHB_SAVES];                            /* the newest first, plus quick and automatic if older; and then the original's, the newest first */
    int      saves;
} OhbSaves;                                              /* all of it 0 at first */

#define OHB_AUTOMATIC "Automatic"                        /* the names of the ones that nobody named */
#define OHB_QUICK     "Quick save"

void ohb_saves_find(OhbSaves *s, const char *folder);
/* Where the original keeps its own, from the folder that the game's files were found in. */
void ohb_saves_data(OhbSaves *s, const char *game);
/* One file from anywhere, ours or the original's, as the only one in the list. 0: it is none. */
int  ohb_saves_take(OhbSaves *s, const char *path);
/* Under the name that is in it, in place of one that has it. picture and flight may be NULL. 0, and SDL_GetError, when it cannot be written. */
int  ohb_saves_write(OhbSaves *s, const OhbSaved *what, SDL_Surface *picture, const void *flight, size_t size);
/* Verify the whole save before changing the live game. A valid checkpoint has no flight.
 * The caller frees a returned flight with SDL_free. One of the original's is the whole file. */
int  ohb_saves_read(const OhbSaves *s, int save, void **flight, size_t *size);
SDL_Surface *ohb_saves_picture(const OhbSaves *s, int save);
int  ohb_saves_named(const OhbSaves *s, const char *name);   /* which one of ours has it, or -1 */
int  ohb_saves_forget(const OhbSaves *s, int save);          /* one of ours, off the disk */

#endif
