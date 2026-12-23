/* saves.c - see saves.h. A file is some lines of "name=value" and an empty one, the picture (PNG), the flight, and a number that
 * the bytes before it add up to. */
#include "saves.h"

static const char k_first[] = "OpenHellbender save 1";
enum { NUMBERS = sizeof(OhbArms) / sizeof(int32_t), HEAD = 4096 };
_Static_assert(sizeof(OhbArms) % sizeof(int32_t) == 0, "all of them are numbers");

static Uint64 sum(Uint64 so_far, const void *data, size_t size) {   /* FNV-1a */
    for (const Uint8 *p = (const Uint8 *)data; size--; p++) so_far = (so_far ^ *p) * 0x100000001B3ull;
    return so_far;
}
static const Uint64 SUM = 0xCBF29CE484222325ull;

/* ---- one file's lines */
static int read_lines(OhbSaved *s, char *text) {
    char *rest = NULL;
    int line = 0;
    SDL_zerop(s);
    s->difficulty = 1;
    for (char *l = SDL_strtok_r(text, "\n", &rest); l; l = SDL_strtok_r(NULL, "\n", &rest), line++) {
        char *is = SDL_strchr(l, '=');
        if (!line) { if (SDL_strcmp(l, k_first)) return 0; continue; }
        if (!is) continue;
        *is++ = 0;
        if (!SDL_strcmp(l, "name")) SDL_strlcpy(s->name, is, sizeof s->name);
        else if (!SDL_strcmp(l, "level")) SDL_strlcpy(s->level, is, sizeof s->level);
        else if (!SDL_strcmp(l, "difficulty")) s->difficulty = SDL_clamp(SDL_atoi(is), 0, 3);
        else if (!SDL_strcmp(l, "when")) s->when = SDL_strtoll(is, NULL, 10) * SDL_NS_PER_SECOND;
        else if (!SDL_strcmp(l, "picture")) s->picture = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "flight")) s->flight = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "arms")) {
            int32_t *n = (int32_t *)&s->arms, i = 0;
            for (char *end = is; i < NUMBERS && *is; i++, is = end) { n[i] = (int32_t)SDL_strtol(is, &end, 10); if (end == is) break; }
            s->armed = i == NUMBERS && s->arms.weapon >= 0 && s->arms.weapon < OHB_WEAPONS && s->arms.weapon_before >= 0 && s->arms.weapon_before < OHB_WEAPONS;
        }
    }
    return line > 0 && s->name[0] && s->level[0] && s->picture >= 0 && s->flight >= 0;
}
static SDL_IOStream *open_save(const OhbSaves *s, const char *file) {
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s%s", s->folder, file);
    return SDL_IOFromFile(path, "rb");
}
static int read_head(const OhbSaves *all, const char *file, OhbSaved *s) {
    char text[HEAD + 1];
    SDL_IOStream *f = SDL_strlen(file) < sizeof s->file ? open_save(all, file) : NULL;
    if (!f) return 0;
    const size_t n = SDL_ReadIO(f, text, HEAD);
    const Sint64 size = SDL_GetIOSize(f);
    SDL_CloseIO(f);
    text[n] = 0;
    char *end = SDL_strstr(text, "\n\n");
    if (!end) return 0;
    const Sint64 from = end + 2 - text;
    *end = 0;
    if (!read_lines(s, text) || size != from + s->picture + s->flight + 8) return 0;
    s->from = from, SDL_strlcpy(s->file, file, sizeof s->file);
    return 1;
}

/* ---- the folder */
static int SDLCALL newest_first(const void *a, const void *b) {
    const OhbSaved *x = (const OhbSaved *)a, *y = (const OhbSaved *)b;
    return x->when < y->when ? 1 : x->when > y->when ? -1 : SDL_strcmp(x->file, y->file);
}
void ohb_saves_find(OhbSaves *s, const char *folder) {
    int n = 0;
    if (folder != s->folder) SDL_strlcpy(s->folder, folder, sizeof s->folder);
    s->saves = 0;
    char **file = SDL_GlobDirectory(s->folder, "*.ohb", SDL_GLOB_CASEINSENSITIVE, &n);
    for (int i = 0; file && i < n && s->saves < OHB_SAVES; i++) s->saves += read_head(s, file[i], &s->save[s->saves]);
    SDL_free(file);
    SDL_qsort(s->save, (size_t)s->saves, sizeof *s->save, newest_first);
}
int ohb_saves_named(const OhbSaves *s, const char *name) {
    for (int i = 0; i < s->saves; i++) if (!SDL_strcasecmp(s->save[i].name, name)) return i;
    return -1;
}

int ohb_saves_write(OhbSaves *s, const OhbSaved *what, SDL_Surface *picture, const void *flight, size_t size) {
    char path[1200], part[1210], stem[OHB_SAVE_NAME];
    size_t png = 0;
    SDL_IOStream *shot = picture ? SDL_IOFromDynamicMem() : NULL;
    if (shot && SDL_SavePNG_IO(picture, shot, false)) png = (size_t)SDL_TellIO(shot);
    void *pixels = png ? SDL_GetPointerProperty(SDL_GetIOProperties(shot), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, NULL) : NULL;
    if (!flight) size = 0;
    char *head = NULL, arms[NUMBERS * 12 + 1] = "";
    size_t at = 0;
    for (int i = 0; what->armed && i < NUMBERS; i++) at += (size_t)SDL_snprintf(arms + at, sizeof arms - at, "%s%d", i ? " " : "", (int)((const int32_t *)&what->arms)[i]);
    const int n = SDL_asprintf(&head, "%s\nname=%s\nlevel=%s\ndifficulty=%d\nwhen=%" SDL_PRIs64 "\npicture=%zu\nflight=%zu\n%s%s%s\n", k_first, what->name, what->level, what->difficulty,
                               (Sint64)(what->when / SDL_NS_PER_SECOND), pixels ? png : 0, size, what->armed ? "arms=" : "", arms, what->armed ? "\n" : "");
    for (size_t i = 0; i < sizeof stem; i++) {           /* what a file's name takes everywhere */
        const char c = what->name[i];
        stem[i] = c && ((c >= 0 && c < ' ') || SDL_strchr("\\/:*?\"<>|.", c)) ? '_' : c;
        if (!c) break;
    }
    stem[sizeof stem - 1] = 0;
    SDL_CreateDirectory(s->folder);
    SDL_snprintf(path, sizeof path, "%s%s.ohb", s->folder, stem), SDL_snprintf(part, sizeof part, "%s.part", path);
    SDL_IOStream *f = n > 0 && n < HEAD ? SDL_IOFromFile(part, "wb") : NULL;
    int ok = 0;
    if (f) {
        Uint64 is = sum(sum(sum(SUM, head, (size_t)n), pixels, pixels ? png : 0), flight, size);
        ok = SDL_WriteIO(f, head, (size_t)n) == (size_t)n && (!pixels || SDL_WriteIO(f, pixels, png) == png) && (!size || SDL_WriteIO(f, flight, size) == size) && SDL_WriteU64LE(f, is);
        ok = SDL_CloseIO(f) && ok;
        if (ok) ok = SDL_RenamePath(part, path); else SDL_RemovePath(part);   /* the old one stays till the new one is whole */
    }
    SDL_free(head);
    if (shot) SDL_CloseIO(shot);
    ohb_saves_find(s, s->folder);
    return ok;
}

int ohb_saves_forget(const OhbSaves *s, int i) {
    char path[1200];
    if (i < 0 || i >= s->saves) return 0;
    SDL_snprintf(path, sizeof path, "%s%s", s->folder, s->save[i].file);
    return SDL_RemovePath(path);
}

/* ---- what is in one */
static void *piece(const OhbSaves *s, int i, Sint64 from, Sint64 size) {
    SDL_IOStream *f = i >= 0 && i < s->saves && size > 0 ? open_save(s, s->save[i].file) : NULL;
    void *data = f && size < 1 << 28 && SDL_SeekIO(f, from, SDL_IO_SEEK_SET) == from ? SDL_malloc((size_t)size) : NULL;
    if (data && SDL_ReadIO(f, data, (size_t)size) != (size_t)size) SDL_free(data), data = NULL;
    if (f) SDL_CloseIO(f);
    return data;
}
void *ohb_saves_flight(const OhbSaves *s, int i, size_t *size) {
    if (i < 0 || i >= s->saves || !s->save[i].flight) return NULL;
    const OhbSaved *k = &s->save[i];
    const Sint64 all = k->from + k->picture + k->flight;
    Uint8 *file = (Uint8 *)piece(s, i, 0, all + 8);
    Uint64 is = 0;
    if (!file) return NULL;
    for (int b = 0; b < 8; b++) is |= (Uint64)file[all + b] << 8 * b;
    if (sum(SUM, file, (size_t)all) != is) { SDL_Log("%s is damaged", k->file); SDL_free(file); return NULL; }
    SDL_memmove(file, file + k->from + k->picture, (size_t)k->flight);
    *size = (size_t)k->flight;
    return file;
}
SDL_Surface *ohb_saves_picture(const OhbSaves *s, int i) {
    void *png = i >= 0 && i < s->saves ? piece(s, i, s->save[i].from, s->save[i].picture) : NULL;
    if (!png) return NULL;
    SDL_Surface *is = SDL_LoadPNG_IO(SDL_IOFromConstMem(png, (size_t)s->save[i].picture), true);
    SDL_free(png);
    return is;
}
