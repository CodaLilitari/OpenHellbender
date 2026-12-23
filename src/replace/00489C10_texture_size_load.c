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
#include "replace.h"
#include "art.h"

#define LEVEL_PALETTE 0x005B3350u
#define ACT_PALETTE   0x0058A940u

void sub_00489C10(void) {
    if (!g_alias_entry && !ohb_use_lifted(0x00489C10u) && ARG(1) == ACT_PALETTE) {
        char name[20];
        for (uint32_t i = 0; i < sizeof name; i++) name[i] = (char)MEM8(ARG(0) + i);
        name[sizeof name - 1] = 0;
        if (!ohb_texture_has_own_colours(name)) ARG(1) = LEVEL_PALETTE;
    }
    sub_00489C10_lifted();
}
