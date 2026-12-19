/* Already culled on enqueue. Queue playback has restored the lighting
 * vector and the base index used by this command's corner triples. */
#include "polygon_command.h"

void sub_00457AE0(void) {
    OR_LIFTED(0x00457AE0u, sub_00457AE0_lifted);
    uint32_t cmd = ARG(0);
    if (MEM32(cmd + 4u) > OHB_CLIP_SLOTS) {
        sub_00457AE0_lifted();
        return;
    }
    ENTER(0x00457AE0u);
    polygon_save();
    polygon_span(0x4A01E9u, 1, 0);
    MEM32(0x5B3A18u) = polygon_light(cmd);
    polygon_corners(cmd);
    polygon_next(cmd);
    g_esp += 16u;
    RETURN_VOID();
}
