/* A save or settings file stays in place until its replacement has closed.
 * Use a separate file in the same folder. A leftover from an interrupted write
 * is never opened for truncation. */
#ifndef OHB_REPLACE_H
#define OHB_REPLACE_H

#include <SDL3/SDL.h>

typedef struct {
    const char   *path;                                 /* valid until ohb_replace_end */
    char         *part;
    SDL_IOStream *file;
} OhbReplacement;

static inline SDL_IOStream *ohb_replace_begin(OhbReplacement *to, const char *path) {
    SDL_zerop(to);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type != SDL_PATHTYPE_FILE) {
        SDL_SetError("Cannot replace %s: not a regular file", path);
        return NULL;
    }
    to->path = path;
    if (SDL_asprintf(&to->part, "%s.%" SDL_PRIu64 ".part", path, SDL_GetTicksNS()) < 0) return NULL;
    to->file = SDL_IOFromFile(to->part, "wbx");
    if (!to->file) SDL_free(to->part), to->part = NULL;
    return to->file;
}
static inline int ohb_replace_end(OhbReplacement *to, int ok) {
    if (!to->file) return 0;
    if (!SDL_CloseIO(to->file)) ok = 0;
    if (ok) ok = SDL_RenamePath(to->part, to->path);
    if (!ok) SDL_RemovePath(to->part);
    SDL_free(to->part);
    SDL_zerop(to);
    return ok;
}

#endif
