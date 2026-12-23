/*
 * What the replacements share (replace.h): OHB_LIFTED=VA[,VA...] (hex) runs
 * those lifted bodies in place of their replacements, so one build can be
 * traced both ways (docs/replacements.md). OHB_LIFTED=1 names them all.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replace.h"

/* From src/replace's file names (tools/replacements.py, in recomp_funcs.h). */
static const uint32_t replaced[] = { OHB_REPLACED };
enum { REPLACED = sizeof replaced / sizeof replaced[0] };

/* A name skipped here would compare the new code with itself and pass, so a
 * typo, or a function that is not replaced, ends the run instead. */
static int read_list(const char *s, uint32_t set[REPLACED + 1]) {
    int n = 0;
    while (s && *s) {
        char *e;
        unsigned long va = strtoul(s, &e, 16);
        int known = va == 1u, have = 0;
        for (int i = 0; i < REPLACED; i++) known |= replaced[i] == va;
        for (int i = 0; i < n; i++) have |= set[i] == va;
        if (e == s || (*e && *e != ',') || !known) {
            fprintf(stderr, "OHB_LIFTED: no replaced function at \"%.*s\" (hex addresses from "
                    "docs/replacements.md, comma-separated, or 1 for all)\n", (int)strcspn(s, ","), s);
            exit(1);
        }
        if (!have) set[n++] = (uint32_t)va;
        s = *e ? e + 1 : e;
    }
    return n;
}

#ifdef OHB_TEST_BOTH
int ohb_all_lifted;                                      /* while tools/test_both.c runs the original's */
#endif

int ohb_use_lifted(uint32_t va) {
#ifdef OHB_TEST_BOTH
    if (ohb_all_lifted) return 1;
#endif
    static uint32_t set[REPLACED + 1];
    static int n = -1;
    if (n < 0) n = read_list(getenv("OHB_LIFTED"), set);
    for (int i = 0; i < n; i++)
        if (set[i] == 1u || set[i] == va) return 1;
    return 0;
}
