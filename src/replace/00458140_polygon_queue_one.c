#include "polygon_queue.h"

void sub_00458140(void) {
    OR_LIFTED(0x00458140u, sub_00458140_lifted);
    uint32_t n = MEM32(OHB_QUEUE_COUNT);
    if (n > OHB_QUEUE_LIMIT) {
        sub_00458140_lifted();
        return;
    }
    ENTER(0x00458140u);
    polygon_cmp(n, OHB_QUEUE_LIMIT);
    if (n >= OHB_QUEUE_LIMIT) RETURN(n);
    uint32_t addr = polygon_enqueue(ARG(0), ARG(1), ARG(2));
    if (!addr) RETURN(0);

    g_edx = MEM32(OHB_LIGHT + 4u);
    g_ecx = addr;
    g_flag_k = FK_ADD;
    g_flag_a = n * 32u;
    g_flag_b = OHB_QUEUE_DATA;
    g_flag_cf = 0;
    RETURN(n + 1u);
}
