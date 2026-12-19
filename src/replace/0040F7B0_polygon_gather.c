/* Gather the indexed pool once. A rejected polygon keeps all previous
 * scratch vertices. Only the full clip path resets intermediate counts. */
#include "polygon_guest.h"

void sub_0040F7B0(void) {
    OR_LIFTED(0x0040F7B0u, sub_0040F7B0_lifted);
    uint32_t n = ARG(0), indices = ARG(1);
    if (ohb_signed32(n) > OHB_GATHER_SLOTS) {
        sub_0040F7B0_lifted();
        return;
    }
    OhbVertex vertices[OHB_GATHER_SLOTS];
    uint32_t index = 0;
    if (ohb_signed32(n) > 0) {
        for (uint32_t i = 0; i < n; ++i) {
            index = MEM32(indices + 4u * i);
            uint32_t addr = OHB_POOL_BASE + index * OHB_VERTEX_SIZE;
            memcpy(&vertices[i], (const void *)ADDR(addr), OHB_VERTEX_SIZE);
        }
    }
    OhbGather plan = ohb_gather(vertices, ohb_signed32(n) > 0 ? n : 0);
    if (plan.action == OHB_COPY && n > OHB_CLIP_SLOTS) {
        sub_0040F7B0_lifted();
        return;
    }

    ENTER(0x0040F7B0u);
    polygon_save();
    MEM32(OHB_POLY_COUNT) = 0;
    g_ecx = plan.common;
    g_edx = n;
    if (ohb_signed32(n) < 0) {
        polygon_test(n);
    } else if (plan.action == OHB_REJECT) {
        if (n) g_eax = vertices[n - 1].screen_x;
        polygon_test(plan.common << 24);
        g_flag_k = FK_NARROW(FK_TEST, 24);
    } else {
        int clip = plan.action == OHB_CLIP;
        GuestBuffer dst = polygon_buffers[clip ? 0 : 4];
        if (clip)
            for (unsigned i = 1; i <= 4; ++i) MEM32(polygon_buffers[i].count) = 0;
        MEM32(dst.count) = n;
        memcpy((void *)ADDR(dst.data), vertices, n * OHB_VERTEX_SIZE);
        g_eax = index * 4u;
        g_ecx = g_edx = 0;
        g_flag_k = FK_DEC;
        g_flag_a = g_flag_b = 1;
        g_flag_cf = 0;

        if (clip) {
            static void (*const passes[])(void) = {
                sub_0040F370, sub_0040F460, sub_0040F560, sub_0040F650
            };
            for (unsigned i = 0; i < 4; ++i) {
                polygon_call(passes[i], 0);
                g_eax = MEM32(polygon_buffers[i + 1].count);
                polygon_cmp(g_eax, 3);
                if (ohb_signed32(g_eax) < 3) break;
                if (i == 3) polygon_call(sub_0040F750, 0);
            }
        }
    }
    g_esp += 16u;
    RETURN_VOID();
}
