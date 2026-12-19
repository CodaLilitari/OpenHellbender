/* 0x437F90, cdecl (vertices, count). Direct3D needs signed screen X.
 * Only the main Hor+ view biases previously projected X coordinates.
 * Software builds directed edge pairs for the selected span drawer. */
#include "scan_guest.h"

static void scan_software(uint32_t vertices, uint32_t n) {
    uint32_t mode = MEM32(0x6670FCu);
    if (mode == OHB_SCAN_PERSPECTIVE || mode == OHB_SCAN_SHADED_PERSPECTIVE) {
        polygon_push(n);
        polygon_push(vertices);
        polygon_call(sub_00437E10, 8u);
    }
    int32_t count = ohb_signed32(n);
    if (mode != OHB_SCAN_PERSPECTIVE) {
        for (int32_t i = 0; i < count; ++i) {
            OhbVertex v;
            uint32_t addr = vertices + (uint32_t)i * OHB_VERTEX_SIZE;
            memcpy(&v, (const void *)ADDR(addr), sizeof v);
            ohb_scan_attribute(&v, mode, MEM32(0x504280u));
            memcpy((void *)ADDR(addr), &v, sizeof v);
        }
    }
    MEM32(OHB_FIRST_ROW) = MEM32(0x512644u);
    MEM32(OHB_LAST_ROW) = MEM32(OHB_EDGE_COUNT) = 0;
    for (int32_t i = 0; i < count; ++i) {
        uint32_t next = i + 1 == count ? 0u : (uint32_t)i + 1u;
        polygon_push(vertices + next * OHB_VERTEX_SIZE);
        polygon_push(vertices + (uint32_t)i * OHB_VERTEX_SIZE);
        polygon_call(sub_00437B20, 8u);
    }
}

static void emit_spans(uint32_t n) {
    unsigned total = MEM32(OHB_EDGE_COUNT);
    OhbScanEdge edges[OHB_EDGE_SLOTS];
    memcpy(edges, (const void *)ADDR(OHB_EDGES), total * sizeof *edges);
    int32_t row = ohb_signed32(MEM32(OHB_FIRST_ROW));
    unsigned pair[2] = {total, total};
    for (;;) {
        unsigned a = pair[0], b = pair[1];
        int changed_a = a == total || edges[a].last <= row;
        int replace_b = b < total && edges[b].last <= row;
        int ready = ohb_scan_pair(edges, total, row, pair);
        if (a < total && changed_a) MEM32(guest_edge(a)) = (uint32_t)edges[a].first;
        if (replace_b) MEM32(guest_edge(b)) = (uint32_t)edges[b].first;
        if (!ready) break;
        a = pair[0];
        b = pair[1];
        /* The span trampoline saves these four registers at 0x513740.
         * On a replacement of the second edge EAX is the found index. */
        g_eax = replace_b ? b : (uint32_t)edges[b].last;
        g_ebx = (uint32_t)row;
        g_ecx = total;
        if (changed_a || replace_b) g_edx = (uint32_t)row;
        g_esi = guest_edge(a);
        g_edi = guest_edge(b);
        g_ebp = n;
        polygon_push(g_edi);
        polygon_push(g_esi);
        polygon_push(g_ebx);
        polygon_call(sub_004A9581, 12u);
        for (unsigned side = 0; side < 2; ++side) {
            OhbScanEdge *edge = &edges[pair[side]];
            uint32_t addr = guest_edge(pair[side]);
            memcpy(edge, (const void *)ADDR(addr), sizeof *edge);
            ohb_step_edge(edge);
            memcpy((void *)ADDR(addr), edge, sizeof *edge);
        }
        g_edx = edges[b].field[OHB_EDGE_EXTRA].step;
        ++row;
    }
    g_eax = g_ecx = total;
    if (total) g_edx = (uint32_t)edges[total - 1u].first;
}

void sub_00437F90(void) {
    OR_LIFTED(0x00437F90u, sub_00437F90_lifted);
    if (!MEM32(0x502268u) && ohb_signed32(ARG(1)) > OHB_EDGE_SLOTS) {
        sub_00437F90_lifted();
        return;
    }
    ENTER(0x00437F90u);
    uint32_t vertices = ARG(0), n = ARG(1);
    ++MEM32(0x6670F4u);
    uint32_t bias = ohb_wide_main_3d() ? OHB_WIDE_SX_BIAS : 0u;
    OhbViewport view = guest_view();
    for (int32_t i = 0; i < ohb_signed32(n); ++i) {
        uint32_t addr = vertices + (uint32_t)i * OHB_VERTEX_SIZE;
        if (!bias && !(MEM32(addr + 24u) & 0x80000000u)) continue;
        OhbVertex vertex;
        memcpy(&vertex, (const void *)ADDR(addr), sizeof vertex);
        OhbScreen point = ohb_polygon_screen(view, &vertex, bias);
        MEM32(addr + 24u) = (uint32_t)point.x;
        MEM32(addr + 28u) = (uint32_t)point.y;
        if (vertex.screen_x & 0x80000000u) g_edx = (uint32_t)point.y;
        if (!bias) {
            /* Ordinary projection leaves these operands at 0x437FC4..0x437FFC. */
            uint32_t operands[] = {
                (uint32_t)vertex.position.z, (uint32_t)view.neg_half_height,
                (uint32_t)vertex.position.y, (uint32_t)vertex.position.z,
                (uint32_t)view.half_width, (uint32_t)vertex.position.x
            };
            memcpy((void *)ADDR(g_esp - 24u), operands, sizeof operands);
        }
    }

    /* Hor+ has always submitted directly, leaving the dummy return at
     * entry ESP - 16. Camera matrix padding reuses this slot in flight.
     * Normal views instead use the generated 0x38-byte frame. */
    if (!bias) {
        g_esp -= 0x28u;
        polygon_save();
    }
    if (MEM32(0x502268u)) {
        g_eax = MEM32(0x667100u);
        g_ecx = vertices;
        polygon_push(g_eax);
        polygon_push(n);
        polygon_push(vertices);
        polygon_call(sub_004261F0, 12u);
        if (bias) RETURN_VOID();
    } else {
        scan_software(vertices, n);
        emit_spans(n);
        g_ebp = MEM32(g_esp);
        g_edi = MEM32(g_esp + 4u);
        g_esi = MEM32(g_esp + 8u);
        g_ebx = MEM32(g_esp + 12u);
    }
    g_esp += 0x38u;
    guest_return(0x28u);
}
