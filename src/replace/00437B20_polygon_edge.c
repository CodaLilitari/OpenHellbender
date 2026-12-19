/* Append one non-horizontal edge to the software scan table. */
#include "scan_guest.h"

void sub_00437B20(void) {
    OR_LIFTED(0x00437B20u, sub_00437B20_lifted);
    uint32_t index = MEM32(OHB_EDGE_COUNT);
    if (index >= OHB_EDGE_SLOTS) {
        sub_00437B20_lifted();
        return;
    }
    ENTER(0x00437B20u);
    OhbVertex a, b;
    memcpy(&a, (const void *)ADDR(ARG(0)), sizeof a);
    memcpy(&b, (const void *)ADDR(ARG(1)), sizeof b);
    OhbScanEdge edge;
    if (ohb_build_edge(&edge, &a, &b)) {
        memcpy((void *)ADDR(guest_edge(index)), &edge, sizeof edge);
        if (ohb_signed32(MEM32(OHB_FIRST_ROW)) > edge.first)
            MEM32(OHB_FIRST_ROW) = (uint32_t)edge.first;
        if (ohb_signed32(MEM32(OHB_LAST_ROW)) < edge.last)
            MEM32(OHB_LAST_ROW) = (uint32_t)edge.last;
        MEM32(OHB_EDGE_COUNT) = g_ecx = index + 1u;
        g_edx = edge.field[OHB_EDGE_Z].value;
        g_eax = g_edx - (uint32_t)(ohb_scan_row(a.screen_y) == edge.first ?
                                   a.position.z : b.position.z);
    } else {
        g_eax = b.screen_y;
        g_ecx = a.screen_y;
        g_edx = (uint32_t)ohb_scan_row(a.screen_y);
    }
    guest_return(0x60u);
}
