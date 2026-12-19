/* Display-list command 37. The zero plane is unconditional. Even if the
 * gather rejects the polygon, fixup and draw see its resulting count. */
#include "polygon_command.h"

void sub_004597D0(void) {
    OR_LIFTED(0x004597D0u, sub_004597D0_lifted);
    ENTER(0x004597D0u);
    uint32_t cmd = ARG(0), indices = cmd + 24u;
    uint32_t saved_ebp = g_ebp, saved_edi = g_edi;
    polygon_push(saved_ebp);
    g_ebp = g_esp;
    polygon_push(indices);
    polygon_push(cmd + 8u);
    ++MEM32(0x50C440u);
    polygon_push(g_ebx);
    polygon_push(g_esi);
    polygon_push(g_edi);
    g_edi = cmd;
    MEM32(g_esp - 4u) = g_esi;

    if (polygon_facing(cmd)) {
        polygon_span(0x4A7C18u, 13, 5);
        g_eax = indices;
        g_ecx = MEM32(cmd + 4u);
        polygon_submit(indices, g_ecx);
    }
    g_esp += 24u;
    g_ebp = saved_ebp;
    g_edi = saved_edi;
    RETURN(indices + MEM32(cmd + 4u) * 4u);
}
