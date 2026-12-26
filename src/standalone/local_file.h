/* SDL paths are UTF-8. The engine's stream readers take ownership of the result. */
#ifndef OHB_LOCAL_FILE_H
#define OHB_LOCAL_FILE_H

#include <SDL3/SDL.h>
#include <stdio.h>
#ifdef _WIN32
#include <wchar.h>
#endif

static inline FILE *ohb_open_local(const char *path) {
#ifdef _WIN32
    wchar_t *wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, SDL_strlen(path) + 1);
    FILE *file = wide ? _wfopen(wide, L"rb") : NULL;
    SDL_free(wide);
    return file;
#else
    return fopen(path, "rb");
#endif
}

#endif
