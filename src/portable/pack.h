/*
 * pack.h - texture packs: folders of PNG files that go by the names of the
 * game's textures (docs/textures.md). The recompiled game's (textures.c) and
 * our own program's (src/standalone/pictures.c).
 */
#ifndef OHB_PACK_H
#define OHB_PACK_H

#include <stddef.h>
#include <stdint.h>

enum { OHB_PACK_PATH = 1024, OHB_PACK_NAME = 64, OHB_PACK_HOLES = 64 * 64 / 8 };

typedef struct {
    char *key;                                           /* "name" or "folder/name", in small letters */
    char *file;                                          /* from the pack's folder */
} OhbPackPicture;
typedef struct {
    char folder[OHB_PACK_PATH];
    OhbPackPicture *picture;                             /* by key */
    int pictures;
} OhbPack;

int  ohb_pack_open(OhbPack *p, const char *folder);      /* 0: there is no such folder. For ohb_pack_close either way */
void ohb_pack_close(OhbPack *p);

/* The number of the picture for this texture: the level's own, the world's (all
 * levels with that palette), or anyone's; -1 when the pack has none. All of the
 * names are without their endings, in any letters. */
int  ohb_pack_find(const OhbPack *p, const char *name, const char *level, const char *world);

/* Its pixels, 0xAARRGGBB, for free(); no side is larger than `largest`. Where a
 * picture has no alpha channel, a bit in `holes` for each of the game's 64 x 64
 * texels, row by row, says what is see-through. NULL, and why, when it cannot be
 * used. Any thread may call this. */
uint32_t *ohb_pack_read(const OhbPack *p, int number, const uint8_t holes[OHB_PACK_HOLES], int largest, int *w, int *h, const char **why);

/* How large it is, by the file's first bytes: 0 when it is no PNG file, or none that can be used. */
int  ohb_pack_size(const OhbPack *p, int number, int *w, int *h);

/* The packs in a folder, sorted: how many (at most max). */
int  ohb_packs(const char *folder, char (*name)[OHB_PACK_NAME], int max);

#endif
