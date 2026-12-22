/* Command 37, mode 5. Called with EBX=row, ESI/EDI=edges by 0x4A9581.
 * The caller reloads its registers, but the drawer also leaves persistent
 * interpolation scratch and writes below the return address. */
#include "scan_guest.h"
#include "../engine/renderer/span.h"
#ifdef OHB_AGENT
#include "../portable/agent.h"
#endif

static void lifted_span(void) {
#ifdef OHB_AGENT
    agent_record_span(1);
#endif
    sub_004A7C18_lifted();
}

static void store_point(uint32_t addr, OhbSpanPoint p) {
    MEM32(addr) = p.u;
    MEM32(addr + 4u) = p.v;
    MEM32(addr + 8u) = p.z;
}

static void store_uv(uint32_t addr, OhbSpanUV uv) {
    MEM32(addr) = uv.u;
    MEM32(addr + 4u) = uv.v;
}

static void flags(uint32_t kind, uint32_t a, uint32_t b, uint32_t carry) {
    g_flag_k = kind;
    g_flag_a = a;
    g_flag_b = b;
    g_flag_cf = carry;
}

void sub_004A7C18(void) {
    OR_LIFTED(0x004A7C18u, lifted_span);
    if (g_ebx >= MEM32(0x512644u)) {
        lifted_span();
        return;
    }
    uint32_t row = MEM32(0x5F1D70u + 4u * g_ebx);
    uint32_t page = MEM32(0x5B334Cu) & 0xffff0000u;
    /* Decreasing light can undershoot by almost one unit per pixel.
     * Supply the actual preceding bytes, including the palette ranges
     * at 0x606970. Four rows cover the maximum supported span. */
    OhbSpanMaterial m = {
        (const uint8_t *)ADDR(page), (const uint8_t *)ADDR(0x606A20u - OHB_MAX_PREFIX),
        (const uint8_t *)ADDR(0x604070u - OHB_MAX_PREFIX),
        (const uint8_t *)ADDR(0x605270u - OHB_MAX_PREFIX),
        (const uint32_t *)ADDR(0x603070u), MEM32(0x606370u), OHB_MAX_PREFIX
    };
    OhbScanEdge a, b;
    OhbSpanState s;
    memcpy(&a, (const void *)ADDR(g_esi), sizeof a);
    memcpy(&b, (const void *)ADDR(g_edi), sizeof b);
    if (!ohb_draw_span((uint8_t *)ADDR(row), MEM32(0x512640u), row & 3u, &a, &b, &m, &s)) {
        lifted_span();
        return;
    }

    ENTER(0x004A7C18u);
#ifdef OHB_AGENT
    agent_record_span(0);
#endif
    MEM32(g_esp - 4u) = g_esi;
    MEM32(g_esp - 8u) = g_edi;
    MEM32(g_esp - 12u) = g_ebp;
    g_ecx = 0;
    if (s.path == OHB_SPAN_EMPTY) {
        g_eax = s.x;
        g_ebx = row;
        flags(FK_CMP, s.x, s.x, 0);
        RETURN_VOID();
    }

    uint32_t dest = row + s.x;
    MEM32(g_esp - 16u) = dest;
    store_point(0x5132B4u, s.current);
    store_point(0x5132CCu, s.right);
    store_point(0x5132D8u, s.step);
    store_uv(0x5132E4u, s.uv);
    if (s.path == OHB_SPAN_FILL) {
        g_eax = m.fill;
        g_edx = 0xfffu;
        g_ebx = s.count;
        if (s.count < 3) {
            flags(FK_CMP, s.count, 3, 1);
        } else {
            g_ebx -= dest & 3u;
            flags(FK_TEST, g_ebx, 3, 0);
        }
        RETURN_VOID();
    }

    unsigned tail = s.count % OHB_SPAN_BLOCK;
    if (s.count >= OHB_SPAN_BLOCK) {
        MEM32(g_esp - 16u) = tail;
        store_point(0x5132C0u, s.current);
    }
    store_uv(0x5132ECu, s.end_uv);
    store_uv(0x5132FCu, s.duv);
    MEM32(0x513738u) = s.light;
    MEM32(0x51373Cu) = s.dlight;
    if (s.path == OHB_SPAN_DOUBLE) {
        MEM32(0x513308u) = s.extra;
        MEM32(0x513310u) = s.dextra;
        if (tail) MEM32(0x5132B0u) = 0;
    }
    if (!tail) {
        g_eax = s.current.u;
        g_ebx = s.current.v;
        g_edx = s.current.z;
        flags(FK_ADD, 0u - OHB_SPAN_BLOCK, OHB_SPAN_BLOCK, 1);
    } else {
        g_eax = s.lookup;
        g_ebx = page | (s.last.v & 0xff00u) | MEM8(dest + s.count - 1u);
        g_ecx = s.last.u;
        g_edx = s.last.v;
        /* DEC preserves carry from the V shift or the last color add. */
        uint32_t carry = (s.uv.v >> 7) & 1u;
        if (tail > 1) {
            uint32_t start = s.path == OHB_SPAN_DOUBLE ? s.extra : s.light;
            uint32_t delta = s.path == OHB_SPAN_DOUBLE ? s.dextra : s.dlight;
            uint32_t prev = start + (tail - 2u) * delta;
            carry = prev + delta < prev;
        }
        flags(FK_DEC, 1, 1, carry);
    }
    RETURN_VOID();
}
