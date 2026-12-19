/* Walk a model list, retaining commands 10 and 13 until another replaces
 * them. Command 24 can enqueue a face. A later call can flush the queue
 * with an empty list. Neither playback loop consults the third word. */
#include "polygon_queue.h"

static void collect_polygons(uint32_t list) {
    uint32_t p = list ? list : 0x50C568u;
    MEM32(g_ebp - 8u) = 0;
    /* Do not clear [ebp-12]. A list can reach command 24 before command
     * 10. The bytes then include the earlier 0x42A6E5 spill. */
    while (MEM32(p)) {
        uint32_t op = MEM32(p);
        if (op == 10) MEM32(g_ebp - 12u) = p;
        else if (op == 13) MEM32(g_ebp - 8u) = p;
        else if (op == 24 && MEM32(OHB_QUEUE_COUNT) < OHB_QUEUE_LIMIT) {
            MEM32(g_ebp - 16u) = p + 8u;
            uint32_t addr = polygon_enqueue(p, MEM32(g_ebp - 8u), MEM32(g_ebp - 12u));
            if (addr) {
                MEM32(g_ebp - 4u) = MEM32(addr + 12u);
                g_edx = MEM32(OHB_LIGHT + 8u);
            }
        }
        polygon_push(p);
        polygon_call(sub_00474360, 4u);
        p += g_eax & ~3u;
    }
}

static void draw_queued_polygons(void) {
    /* Keep the original sort's handling of equal keys and its indirect
     * comparison calls. A stable host sort can change submission order. */
    g_ecx = MEM32(OHB_QUEUE_COUNT);
    polygon_push(0x4580F0u);
    polygon_push(4);
    polygon_push(g_ecx);
    polygon_push(OHB_QUEUE_ORDER);
    polygon_call(sub_004AD4A0, 16u);

    uint32_t material = 0;
    uint32_t i = 0;
    while (i < MEM32(OHB_QUEUE_COUNT)) {
        uint32_t slot = OHB_QUEUE_ORDER + 4u * i;
        uint32_t next = MEM32(MEM32(slot) + 4u);
        if (next && next != material) {
            g_ebx = slot;
            g_esi = i;
            g_edi = material;
            polygon_push(next);
            polygon_call(sub_0048A150, 4u);
            material = MEM32(MEM32(slot) + 4u);
        }
        uint32_t addr = MEM32(slot);
        MEM32(OHB_BASE_INDEX) = MEM32(addr + 16u);
        guest_write_vec(OHB_LIGHT, guest_vec(addr + 20u));
        g_eax = MEM32(addr + 28u);
        g_ecx = MEM32(addr);
        /* 0x45847E advances EBX before the call. 0x457AF4 saves that
         * pointer in a slot later copied into 0x62D5E4 on a 4:3 transition. */
        g_ebx = slot + 4u;
        g_esi = i + 1u;
        g_edi = material;
        polygon_push(g_ecx);
        polygon_call(sub_00457AE0, 4u);
        ++i;
    }
    g_eax = MEM32(OHB_QUEUE_COUNT);
    polygon_cmp(g_eax, i);
}

static void draw_queued_shadows(void) {
    uint32_t i = 0;
    while (i < MEM32(OHB_QUEUE_COUNT)) {
        g_ecx = MEM32(OHB_QUEUE_ORDER + 4u * i);
        g_edx = MEM32(g_ecx);
        g_eax = MEM32(g_ecx + 16u);
        MEM32(OHB_BASE_INDEX) = g_eax;
        polygon_push(g_edx);
        polygon_call(sub_00458500, 4u);
        ++i;
    }
    g_eax = MEM32(OHB_QUEUE_COUNT);
    polygon_cmp(g_eax, i);
}

void sub_00458280(void) {
    OR_LIFTED(0x00458280u, sub_00458280_lifted);
    if (MEM32(OHB_QUEUE_COUNT) > OHB_QUEUE_LIMIT) {
        sub_00458280_lifted();
        return;
    }
    ENTER(0x00458280u);
    uint32_t list = ARG(0), saved_ebp = g_ebp;
    polygon_push(saved_ebp);
    g_ebp = g_esp;
    g_esp -= 16u;
    polygon_push(g_ebx);
    polygon_push(g_esi);
    polygon_push(g_edi);
    collect_polygons(list);

    g_eax = MEM32(0x50C43Cu);
    polygon_test(g_eax);
    if (g_eax) {
        if (MEM32(OHB_SHADOW)) draw_queued_shadows();
        else draw_queued_polygons();
    }
    g_edi = MEM32(g_esp);
    g_esi = MEM32(g_esp + 4u);
    g_ebx = MEM32(g_esp + 8u);
    g_esp += 32u;
    g_ebp = saved_ebp;
    RETURN_VOID();
}
