/*
 * Hor+ widescreen state and guest/host contract (widescreen.h).
 *
 * Keeps projection parameters, main-viewport detection, and the per-frame
 * cockpit-drawn latch shared between src/replace/ and the Linux host.
 */
#include <math.h>
#include "replace.h"
#include "widescreen.h"

static int g_wide_active;
static int g_wide_half_w = 319;
static int g_wide_cockpit_drawn;

int ohb_wide_compatible(void) {
    /* Projection, the sx bias and its removal, and the CPU drawing guards
     * share one coordinate system. Never switch just part of it to retail. */
    static const uint32_t hooks[] = {
        0x00404380u, 0x00404440u, 0x00420A60u, 0x00429F00u, 0x0042A690u, 0x0042A8C0u,
        0x00437F90u, 0x00451210u, 0x00484F00u, 0x00485760u, 0x00485910u
    };
    for (unsigned i = 0; i < sizeof hooks / sizeof hooks[0]; ++i)
        if (ohb_use_lifted(hooks[i])) return 0;
    return 1;
}

void ohb_wide_set(int active, double wide_w, double x_min, double x_max) {
    (void)x_min;
    (void)x_max;
    if (!active || wide_w <= 640.0) {
        g_wide_active = 0;
        g_wide_half_w = 319;
        g_wide_cockpit_drawn = 0;
        return;
    }
    /* +1 virtual pixel guard band so frustum clip planes x = +-z land strictly
     * outside [0, enh_w) on the enhanced target with zero 1px outer-edge gaps. */
    int hw = (int)ceil(wide_w * 0.5) + 1;
    if (hw < 320) hw = 320;
    if (hw > 1280) hw = 1280;
    g_wide_half_w = hw;
    g_wide_active = 1;
    g_wide_cockpit_drawn = 0;
}

int ohb_wide_active(void) {
    return g_wide_active;
}

void ohb_wide_scene(void) {
    if (!g_wide_active || MEM32(0x00512640u) != 640u || MEM32(0x00512644u) != 480u || MEM32(0x005B3874u) != 640u
        || MEM32(0x005029D4u) != 0u || MEM32(0x00512664u) != 0u) return;
    MEM32(0x005B3650u) = (uint32_t)(MEM32(0x00502268u) ? g_wide_half_w : 319) << 16;
}

int ohb_wide_half_w(void) {
    return g_wide_half_w;
}

/* True iff --wide is enabled, Direct3D is active, we are in the top-level 3D
 * camera (not a 0x42C9D0 radar/weapon sub-viewport and not 0x42FE50 64x64
 * offscreen shadow texture), and [0x5B3650] holds our widened half-width. */
int ohb_wide_main_3d(void) {
    return g_wide_active
        && MEM32(0x00502268u) != 0u
        && MEM32(0x005029D4u) == 0u
        && MEM32(0x00512664u) == 0u
        && MEM32(0x005B3650u) == (uint32_t)(g_wide_half_w << 16);
}

void ohb_wide_mark_cockpit_frame(void) {
    g_wide_cockpit_drawn = 1;
}

int ohb_wide_cockpit_visible(void) {
    return g_wide_active
        && g_wide_cockpit_drawn
        && MEM32(0x00502268u) != 0u
        && MEM32(0x005125D4u) == 2u
        && MEM32(0x00512568u) == 0u;
}

void ohb_wide_on_flip(void) {
    g_wide_cockpit_drawn = 0;
}

void ohb_wide_view_y(int *top, int *bottom) {
    if (top) *top = (int)(int32_t)MEM32(0x005B37F8u);
    if (bottom) *bottom = (int)(int32_t)MEM32(0x005B37FCu);
}
