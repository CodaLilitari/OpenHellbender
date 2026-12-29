/* saves.c - see saves.h. A file is some lines of "name=value" and an empty one, the picture (PNG), the flight, and a number that
 * the bytes before it add up to. */
#include "saves.h"
#include "hel.h"
#include "replace.h"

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
    Sint64 when = 0, nanos = 0;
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
        else if (!SDL_strcmp(l, "when")) when = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "nanos")) nanos = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "picture")) s->picture = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "flight")) s->flight = SDL_strtoll(is, NULL, 10);
        else if (!SDL_strcmp(l, "arms")) {
            int32_t *n = (int32_t *)&s->arms, i = 0;
            for (char *end = is; i < NUMBERS && *is; i++, is = end) { n[i] = (int32_t)SDL_strtol(is, &end, 10); if (end == is) break; }
            s->armed = i == NUMBERS && s->arms.weapon >= 0 && s->arms.weapon < OHB_WEAPONS && s->arms.weapon_before >= 0 && s->arms.weapon_before < OHB_WEAPONS;
        }
    }
    if (nanos < 0 || nanos >= SDL_NS_PER_SECOND || when < 0 || when > (SDL_MAX_SINT64 - nanos) / SDL_NS_PER_SECOND) return 0;
    s->when = when * SDL_NS_PER_SECOND + nanos;
    return line > 0 && s->name[0] && s->level[0] && s->picture >= 0 && s->flight >= 0;
}
static SDL_IOStream *open_save(const OhbSaves *s, const OhbSaved *k) {
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s%s", k->by == OHB_ORIGINAL_THERE ? s->data : s->folder, k->file);
    return SDL_IOFromFile(path, "rb");
}
static int read_head(const OhbSaves *all, const char *file, OhbSaved *s) {
    char text[HEAD + 1];
    OhbSaved is = { .by = OHB_SAVED_HERE };
    SDL_IOStream *f = SDL_strlcpy(is.file, file, sizeof is.file) < sizeof is.file ? open_save(all, &is) : NULL;
    if (!f) return 0;
    const size_t n = SDL_ReadIO(f, text, HEAD);
    const Sint64 size = SDL_GetIOSize(f);
    SDL_CloseIO(f);
    text[n] = 0;
    char *end = SDL_strstr(text, "\n\n");
    if (!end) return 0;
    const Sint64 from = end + 2 - text;
    const Uint64 header_sum = sum(SUM, text, (size_t)from);
    *end = 0;
    if (!read_lines(s, text) || size < from + 8 || size >= 1 << 28 || s->picture > size - from - 8 ||
        s->flight != size - from - 8 - s->picture) return 0;
    s->header_sum = header_sum;
    s->from = from, SDL_strlcpy(s->file, file, sizeof s->file);
    return 1;
}

/* One of the original's: its name is the file's, and of the rest its head says enough. */
static int read_original(const OhbSaves *all, const char *folder, const char *file, OhbSavedBy by, OhbSaved *s) {
    char path[1200];
    uint8_t head[OHB_HEL_HEAD];
    SDL_PathInfo info;
    OhbHel its;
    SDL_zerop(s);
    if (SDL_strlcpy(s->file, file, sizeof s->file) >= sizeof s->file) return 0;
    SDL_snprintf(path, sizeof path, "%s%s", folder, file);
    SDL_IOStream *f = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size == OHB_HEL_SIZE ? SDL_IOFromFile(path, "rb") : NULL;
    const size_t n = f ? SDL_ReadIO(f, head, sizeof head) : 0;
    if (f) SDL_CloseIO(f);
    if (n != sizeof head || !ohb_hel_read(&its, head)) return 0;
    SDL_strlcpy(s->name, file, SDL_min(sizeof s->name, SDL_strlen(file) - 3));   /* without ".hel" */
    SDL_strlcpy(s->level, all->campaign->level[its.mission].level, sizeof s->level);
    s->by = by, s->difficulty = 1, s->when = info.modify_time, s->flight = OHB_HEL_SIZE, s->header_sum = sum(SUM, head, sizeof head);
    return s->name[0] && s->level[0];
}

/* ---- the folder */
static int SDLCALL newest_first(const void *a, const void *b) {
    const OhbSaved *x = (const OhbSaved *)a, *y = (const OhbSaved *)b;
    return x->when < y->when ? 1 : x->when > y->when ? -1 : SDL_strcmp(x->file, y->file);
}
/* Enumeration order is filesystem-dependent. Keep the newest saves even when the
 * folder has more entries than the menu, and never lose F9 or the checkpoint.
 * from: the first that it is sorted in with. */
static void insert(OhbSaves *s, const OhbSaved *item, int from, int limit) {
    int at = s->saves;
    while (at > from && newest_first(item, &s->save[at - 1]) < 0) at--;
    if (at >= limit) return;
    if (s->saves < limit) s->saves++;
    SDL_memmove(s->save + at + 1, s->save + at, (size_t)(s->saves - at - 1) * sizeof *item);
    s->save[at] = *item;
}
void ohb_saves_find(OhbSaves *s, const char *folder) {
    int n = 0;
    OhbSaved quick = { 0 }, automatic = { 0 }, item;
    if (folder != s->folder) SDL_strlcpy(s->folder, folder, sizeof s->folder);
    s->saves = 0;
    char **file = SDL_GlobDirectory(s->folder, "*.ohb", SDL_GLOB_CASEINSENSITIVE, &n);
    for (int i = 0; file && i < n; i++) {
        if (!read_head(s, file[i], &item)) continue;
        insert(s, &item, 0, OHB_RECENT);
        if (!SDL_strcasecmp(item.name, OHB_QUICK) && (!quick.name[0] || newest_first(&item, &quick) < 0)) quick = item;
        if (!SDL_strcasecmp(item.name, OHB_AUTOMATIC) && (!automatic.name[0] || newest_first(&item, &automatic) < 0)) automatic = item;
    }
    SDL_free(file);
    if (quick.name[0] && ohb_saves_named(s, OHB_QUICK) < 0) insert(s, &quick, 0, OHB_OUR_SAVES);
    if (automatic.name[0] && ohb_saves_named(s, OHB_AUTOMATIC) < 0) insert(s, &automatic, 0, OHB_OUR_SAVES);
    const int ours = s->saves;
    for (int k = 0; k < 2 && s->campaign; k++) {         /* and the original's */
        const char *in = k ? s->data : s->folder;
        file = in[0] ? SDL_GlobDirectory(in, "*.hel", SDL_GLOB_CASEINSENSITIVE, &n) : NULL;
        for (int i = 0; file && i < n; i++) if (read_original(s, in, file[i], k ? OHB_ORIGINAL_THERE : OHB_ORIGINAL_HERE, &item)) insert(s, &item, ours, ours + OHB_THEIR_SAVES);
        SDL_free(file);
    }
}
/* DATA beside the game's files, or beside the folder called system that they are in. */
void ohb_saves_data(OhbSaves *s, const char *game) {
    static const char *const in[] = { "data", "DATA", "Data", "../data", "../DATA", "../Data" };
    SDL_PathInfo info;
    for (size_t i = 0; i < SDL_arraysize(in); i++) {
        SDL_snprintf(s->data, sizeof s->data, "%s/%s/", game, in[i]);
        if (SDL_GetPathInfo(s->data, &info) && info.type == SDL_PATHTYPE_DIRECTORY) return;
    }
    s->data[0] = 0;
}
int ohb_saves_take(OhbSaves *s, const char *path) {
    const char *file = path;
    for (const char *c = path; *c; c++) if (*c == '/' || *c == '\\') file = c + 1;
    SDL_strlcpy(s->folder, path, SDL_min(sizeof s->folder, (size_t)(file - path) + 1)), s->data[0] = 0;
    const size_t n = SDL_strlen(file);
    const int original = s->campaign && n > 4 && !SDL_strcasecmp(file + n - 4, ".hel");
    return s->saves = original ? read_original(s, s->folder, file, OHB_ORIGINAL_HERE, &s->save[0]) : read_head(s, file, &s->save[0]);
}
int ohb_saves_named(const OhbSaves *s, const char *name) {
    for (int i = 0; i < s->saves; i++) if (s->save[i].by == OHB_SAVED_HERE && !SDL_strcasecmp(s->save[i].name, name)) return i;
    return -1;
}

int ohb_saves_write(OhbSaves *s, const OhbSaved *what, SDL_Surface *picture, const void *flight, size_t size) {
    char path[1200], stem[OHB_SAVE_NAME];
    size_t png = 0;
    SDL_IOStream *shot = picture ? SDL_IOFromDynamicMem() : NULL;
    if (shot && SDL_SavePNG_IO(picture, shot, false)) png = (size_t)SDL_TellIO(shot);
    void *pixels = png ? SDL_GetPointerProperty(SDL_GetIOProperties(shot), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, NULL) : NULL;
    if (!flight) size = 0;
    char *head = NULL, arms[NUMBERS * 12 + 1] = "";
    size_t at = 0;
    for (int i = 0; what->armed && i < NUMBERS; i++) at += (size_t)SDL_snprintf(arms + at, sizeof arms - at, "%s%d", i ? " " : "", (int)((const int32_t *)&what->arms)[i]);
    const int n = SDL_asprintf(&head, "%s\nname=%s\nlevel=%s\ndifficulty=%d\nwhen=%" SDL_PRIs64 "\nnanos=%" SDL_PRIs64 "\npicture=%zu\nflight=%zu\n%s%s%s\n", k_first, what->name, what->level, what->difficulty,
                               (Sint64)(what->when / SDL_NS_PER_SECOND), (Sint64)(what->when % SDL_NS_PER_SECOND),
                               pixels ? png : 0, size, what->armed ? "arms=" : "", arms, what->armed ? "\n" : "");
    for (size_t i = 0; i < sizeof stem; i++) {           /* what a file's name takes everywhere */
        const char c = what->name[i];
        stem[i] = c && ((c >= 0 && c < ' ') || SDL_strchr("\\/:*?\"<>|.", c)) ? '_' : c;
        if (!c) break;
    }
    stem[sizeof stem - 1] = 0;
    SDL_CreateDirectory(s->folder);
    const int old = ohb_saves_named(s, what->name);
    if (old >= 0) SDL_snprintf(path, sizeof path, "%s%s", s->folder, s->save[old].file);
    else SDL_snprintf(path, sizeof path, "%s%s.ohb", s->folder, stem);
    OhbReplacement to;
    SDL_IOStream *f = NULL;
    if (old < 0 && SDL_GetPathInfo(path, NULL)) SDL_SetError("Another file already uses this save name");
    else if (n > 0 && n < HEAD) f = ohb_replace_begin(&to, path);
    int ok = 0;
    if (f) {
        Uint64 is = sum(sum(sum(SUM, head, (size_t)n), pixels, pixels ? png : 0), flight, size);
        ok = SDL_WriteIO(f, head, (size_t)n) == (size_t)n && (!pixels || SDL_WriteIO(f, pixels, png) == png) && (!size || SDL_WriteIO(f, flight, size) == size) && SDL_WriteU64LE(f, is);
        ok = ohb_replace_end(&to, ok);
    }
    SDL_free(head);
    if (shot) SDL_CloseIO(shot);
    ohb_saves_find(s, s->folder);
    return ok;
}

int ohb_saves_forget(const OhbSaves *s, int i) {
    char path[1200];
    if (i < 0 || i >= s->saves) return 0;
    if (s->save[i].by != OHB_SAVED_HERE) { SDL_SetError("%s is the original game's", s->save[i].file); return 0; }
    SDL_snprintf(path, sizeof path, "%s%s", s->folder, s->save[i].file);
    return SDL_RemovePath(path);
}

/* ---- what is in one */
static void *piece(const OhbSaves *s, int i, Sint64 from, Sint64 size) {
    SDL_IOStream *f = i >= 0 && i < s->saves && size > 0 ? open_save(s, &s->save[i]) : NULL;
    void *data = f && size < 1 << 28 && SDL_SeekIO(f, from, SDL_IO_SEEK_SET) == from ? SDL_malloc((size_t)size) : NULL;
    if (data && SDL_ReadIO(f, data, (size_t)size) != (size_t)size) SDL_free(data), data = NULL;
    if (f) SDL_CloseIO(f);
    return data;
}
int ohb_saves_read(const OhbSaves *s, int i, void **flight, size_t *size) {
    *flight = NULL, *size = 0;
    if (i < 0 || i >= s->saves) return 0;
    const OhbSaved *k = &s->save[i];
    if (k->by != OHB_SAVED_HERE) {                       /* it has no sum. Whether its numbers are sound is for ohb_original_back to say */
        uint8_t *is = (uint8_t *)piece(s, i, 0, OHB_HEL_SIZE);
        if (is && sum(SUM, is, OHB_HEL_HEAD) == k->header_sum) { *flight = is, *size = OHB_HEL_SIZE; return 1; }
        SDL_Log("%s has changed or is damaged", k->file);
        SDL_free(is);
        return 0;
    }
    const Sint64 all = k->from + k->picture + k->flight;
    Uint8 *file = (Uint8 *)piece(s, i, 0, all + 8);
    Uint64 is = 0;
    if (!file) return 0;
    for (int b = 0; b < 8; b++) is |= (Uint64)file[all + b] << 8 * b;
    const Uint64 header = sum(SUM, file, (size_t)k->from);
    if (header != k->header_sum || sum(header, file + k->from, (size_t)(all - k->from)) != is) {
        SDL_Log("%s has changed or is damaged", k->file);
        SDL_free(file);
        return 0;
    }
    if (k->flight) {
        SDL_memmove(file, file + k->from + k->picture, (size_t)k->flight);
        *size = (size_t)k->flight, *flight = file;
    } else SDL_free(file);
    return 1;
}
SDL_Surface *ohb_saves_picture(const OhbSaves *s, int i) {
    void *png = i >= 0 && i < s->saves ? piece(s, i, s->save[i].from, s->save[i].picture) : NULL;
    if (!png) return NULL;
    SDL_Surface *is = SDL_LoadPNG_IO(SDL_IOFromConstMem(png, (size_t)s->save[i].picture), true);
    SDL_free(png);
    return is;
}
