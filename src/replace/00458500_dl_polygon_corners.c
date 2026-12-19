/* Display command 24, also used by the unsorted shadow pass. */
#include "polygon_command.h"

void sub_00458500(void) {
    OR_LIFTED(0x00458500u, sub_00458500_lifted);
    uint32_t cmd = ARG(0);
    if (MEM32(cmd + 4u) > OHB_CLIP_SLOTS) {
        sub_00458500_lifted();
        return;
    }
    ENTER(0x00458500u);
    polygon_push(g_ebp);
    g_esp -= 12u;
    MEM32(g_esp) = cmd + 8u;
    polygon_push(g_ebx);
    polygon_push(g_esi);
    polygon_push(g_edi);
    MEM32(g_esp - 4u) = g_esi;
    ++MEM32(0x50C440u);
    if (polygon_facing(cmd)) {
        if (MEM32(OHB_SHADOW)) {
            polygon_span(0x4A7892u, 0, 0);
        } else if (!MEM32(0x5126E4u)) {
            MEM32(0x5B3A18u) = polygon_light(cmd);
            polygon_span(0x4A6360u, 0x51u, 1);
        } else {
            polygon_span(0x4A770Bu, 0x51u, 1);
            /* This branch calls the lighting routine but keeps the
             * pre-existing mix at 0x5B3A18 for the colour ramp. */
            (void)polygon_light(cmd);
            uint32_t s = MEM32(0x5B3888u);
            int32_t low = 0, high = 0;
            if (ohb_signed32(s) >= 0) {
                low = ohb_signed32(MEM32(0x50C4E8u + 4u * s));
                high = ohb_signed32(MEM32(0x50C528u + 4u * s));
            }
            MEM32(0x59D100u) = ohb_polygon_color(ohb_signed32(s), low, high,
                                                 ohb_signed32(MEM32(0x5B3A18u)));
        }
        polygon_corners(cmd);
    }
    polygon_next(cmd);
    g_esp += 28u;
    RETURN_VOID();
}
