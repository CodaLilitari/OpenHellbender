/* Build the camera basis from the game's two 257-sample tables. A turn
 * occupies 16 bits, with the high byte selecting the first sample. */
#include "projection_guest.h"

static OhbSinCos sample(unsigned index) {
    OhbSinCos s = {
        (int32_t)MEM32(0x66F320u + index * 4u),
        (int32_t)MEM32(0x66F730u + index * 4u)
    };
    return s;
}

static OhbSinCos angle(uint32_t value) {
    unsigned index = (value >> 8) & 255u;
    return ohb_interpolate(sample(index), sample(index + 1u), (uint8_t)value);
}

void sub_00429F00(void) {
    OR_LIFTED(0x00429F00u, sub_00429F00_lifted);
    ENTER(0x00429F00u);
    ohb_wide_scene();
    unsigned width = MEM32(0x512640u), height = MEM32(0x512644u);
    int32_t zoom = (int32_t)MEM32(0x512550u);
    OhbMatrix basis = ohb_camera_basis(angle(ARG(0)), angle(ARG(1)), angle(ARG(2)),
                                       guest_view(), width, height);
    OhbMatrix m = ohb_camera_zoom(basis, zoom);

    /* Separate mode-dependent value. Unknown 320-wide modes leave it alone. */
    if (width != 320 || height == 240) MEM32(0x66F1F8u) = 0x10000u;
    else if (height == 200) MEM32(0x66F1F8u) = 0x15555u;
    else if (height == 400) MEM32(0x66F1F8u) = 0xaaaau;

    MEM32(0x5B3678u) = (uint32_t)m.x.x;
    MEM32(0x5B3680u) = (uint32_t)m.y.x;
    MEM32(0x5B3684u) = (uint32_t)m.z.x;
    MEM32(0x5B3688u) = (uint32_t)m.x.y;
    MEM32(0x5B368Cu) = (uint32_t)m.y.y;
    MEM32(0x5B3690u) = (uint32_t)m.z.y;
    MEM32(0x5B3694u) = (uint32_t)m.x.z;
    MEM32(0x5B3698u) = (uint32_t)m.y.z;
    MEM32(0x5B369Cu) = (uint32_t)m.z.z;
    g_eax = (uint32_t)m.y.z;
    g_ecx = (uint32_t)basis.x.z;
    g_edx = zoom ? (uint32_t)((int64_t)basis.y.z * 65536 % zoom) : 0;
    guest_return(0xf8u);
}
