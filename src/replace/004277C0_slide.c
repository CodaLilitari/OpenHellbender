/* 0x4277C0, slide(from, to, hit): a place behind what was hit goes back out of it. */
#include "replace.h"
#include "../engine/world/collide.h"

void sub_004277C0(void) {
    OR_LIFTED(0x004277C0u, sub_004277C0_lifted);
    ENTER(0x004277C0u);
    ohb_slide((int32_t *)ADDR(ARG(1)), (const OhbHit *)ADDR(ARG(2)));
    RETURN_VOID();
}
