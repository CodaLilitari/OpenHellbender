/*
 * What the replacements share (replace.h): OHB_LIFTED=VA[,VA...] (hex) runs
 * those lifted bodies in place of their replacements, so one build can be
 * traced both ways (docs/replacements.md).
 */
#include <stdlib.h>
#include "replace.h"

int ohb_use_lifted(uint32_t va) {
    static uint32_t set[32];
    static int n = -1;
    if (n < 0) {
        const char *s = getenv("OHB_LIFTED");
        char *e;
        n = 0;
        while (s && *s && n < 32) {
            uint32_t v = (uint32_t)strtoul(s, &e, 16);
            if (e == s) break;
            set[n++] = v;
            s = *e == ',' ? e + 1 : e;
        }
    }
    for (int i = 0; i < n; i++)
        if (set[i] == 1u || set[i] == va) return 1;
    return 0;
}
