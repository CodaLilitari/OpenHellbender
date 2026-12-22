/*
 * 0x489C10, texture_size_load: puts one size of a texture into the renderer's
 * memory, out of its .RAW or out of its largest size, and gives the level's
 * colour nearest to its average. cdecl (name, palette, side of the source,
 * side wanted, its number, record, the largest size's texels or 0).
 *
 * All that changes is the palette the loader (0x489D80) gives for the .RAW.
 * Where there is an .ACT by the texture's name, that is the loader's copy of
 * it, the 256 colours the texture was drawn with, and its texels are fitted
 * from those into the level's. 58 textures still have an .ACT though they had
 * been saved in the level's colours already, so the game fits them from colours
 * they are not in: the two photographs of its makers in the caves of mission 6
 * come out as a mess of green and orange, and the power cans with specks. These
 * get the level's palette, as the textures without an .ACT do.
 */
#include <ctype.h>
#include "replace.h"

#define LEVEL_PALETTE 0x005B3350u
#define ACT_PALETTE   0x0058A940u

/* # is a digit. tools/textures.py has the same list, and tools/test_own_colours.py compares both with the game's files. */
static const char *const not_theirs[] = { "msteam##.raw", "trteam##.raw", "enca####.raw", "back2.raw", "exp1.raw" };

static int is(uint32_t name, const char *like) {
    for (;; name++, like++) {
        int c = tolower(MEM8(name));
        if (*like == '#' ? c < '0' || c > '9' : c != *like) return 0;
        if (!c) return 1;
    }
}

void sub_00489C10(void) {
    if (!g_alias_entry && !ohb_use_lifted(0x00489C10u) && ARG(1) == ACT_PALETTE)
        for (size_t i = 0; i < sizeof not_theirs / sizeof *not_theirs; i++)
            if (is(ARG(0), not_theirs[i])) ARG(1) = LEVEL_PALETTE;
    sub_00489C10_lifted();
}
