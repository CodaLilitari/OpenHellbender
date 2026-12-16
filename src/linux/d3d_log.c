/*
 * d3d_log.c - --d3d-log FILE: a line for each batch the Direct3D renderer
 * runs (IDirect3DDevice::Execute, through pcrecomp's hle_d3d_execute_hook),
 * and a summary of the render states at the end: what a frame's execute
 * buffers hold (docs/direct3d.md).
 *
 * A line: the frame (counted at each Flip), the batch in that frame, the
 * vertices it copies, its triangles, the ranges of its vertices' depth (sz),
 * rhw, fog (the specular colour's alpha) and texture coordinates, then the
 * render states it sets: name=value when set once, name*count when more.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "win32hle.h"
#include "d3d_log.h"

#define NSTATES  42
#define NVALUES  64              /* distinct values kept a state, for the summary */

static FILE *g_log;
static uint32_t g_frame, g_batch;
static uint64_t g_sets[NSTATES];
static uint32_t g_values[NSTATES][NVALUES], g_nvalues[NSTATES];
static int g_more_values[NSTATES];

/* D3DRENDERSTATETYPE, as DirectX 3 numbers them (40 and 41 came with 5) */
static const char *const k_names[NSTATES] = {
    NULL, "TEXTUREHANDLE", "ANTIALIAS", "TEXTUREADDRESS", "TEXTUREPERSPECTIVE", "WRAPU", "WRAPV",
    "ZENABLE", "FILLMODE", "SHADEMODE", "LINEPATTERN", "MONOENABLE", "ROP2", "PLANEMASK",
    "ZWRITEENABLE", "ALPHATESTENABLE", "LASTPIXEL", "TEXTUREMAG", "TEXTUREMIN", "SRCBLEND",
    "DESTBLEND", "TEXTUREMAPBLEND", "CULLMODE", "ZFUNC", "ALPHAREF", "ALPHAFUNC", "DITHERENABLE",
    "BLENDENABLE", "FOGENABLE", "SPECULARENABLE", "ZVISIBLE", "SUBPIXEL", "SUBPIXELX",
    "STIPPLEDALPHA", "FOGCOLOR", "FOGTABLEMODE", "FOGTABLESTART", "FOGTABLEEND", "FOGTABLEDENSITY",
    "STIPPLEENABLE", "EDGEANTIALIAS", "COLORKEYENABLE",
};
static void name_of(uint32_t s, char *out, size_t n) {
    if (s < NSTATES && k_names[s]) snprintf(out, n, "%s", k_names[s]);
    else snprintf(out, n, "STATE%u", s);
}

static void keep_value(uint32_t s, uint32_t v) {
    if (s >= NSTATES) return;
    g_sets[s]++;
    for (uint32_t k = 0; k < g_nvalues[s]; k++) if (g_values[s][k] == v) return;
    if (g_nvalues[s] < NVALUES) g_values[s][g_nvalues[s]++] = v;
    else g_more_values[s] = 1;
}

static float flt(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
#define WIDEN(lo, hi, v) do { if ((v) < (lo)) (lo) = (v); if ((v) > (hi)) (hi) = (v); } while (0)

static void on_execute(uint32_t device, const uint8_t *buf, uint32_t size, const uint32_t *ed) {
    (void)device;
    uint32_t voff = ed[1], vcount = ed[2], ioff = ed[3], ilen = ed[4];
    fprintf(g_log, "%u %u", g_frame, ++g_batch);
    if (ioff > size || ilen > size - ioff || voff > size || vcount > (size - voff) / 32u) {
        fprintf(g_log, " the buffer's bounds are wrong: vertices at %u (%u), instructions at %u (%u bytes), size %u\n",
                voff, vcount, ioff, ilen, size);
        return;
    }
    uint32_t copied = 0, tris = 0;
    uint32_t seen[NSTATES] = { 0 }, value[NSTATES] = { 0 }, other = 0;
    const uint8_t *p = buf + ioff, *end = p + ilen;
    while (p + 4 <= end) {
        uint8_t op = p[0], sz = p[1];
        uint16_t n = (uint16_t)(p[2] | p[3] << 8);
        const uint8_t *q = p + 4;
        p = q + (size_t)sz * n;
        if (p > end || op == 11) break;                  /* past the end, or D3DOP_EXIT */
        if (op == 9) {                                   /* PROCESSVERTICES: dwFlags, wStart, wDest, dwCount */
            for (uint32_t k = 0; k < n; k++) { uint32_t c; memcpy(&c, q + (size_t)k * sz + 8, 4); copied += c; }
        } else if (op == 8) {                            /* STATERENDER */
            for (uint32_t k = 0; k < n; k++) {
                uint32_t s, v;
                memcpy(&s, q + (size_t)k * sz, 4), memcpy(&v, q + (size_t)k * sz + 4, 4);
                keep_value(s, v);
                if (s < NSTATES) seen[s]++, value[s] = v; else other++;
            }
        } else if (op == 3) {
            tris += n;
        }
    }
    fprintf(g_log, " %u %u", copied, tris);
    if (vcount) {
        float zl = 1e30f, zh = -1e30f, rl = 1e30f, rh = -1e30f, ul = 1e30f, uh = -1e30f, wl = 1e30f, wh = -1e30f;
        uint32_t fl = 255, fh = 0;
        for (uint32_t k = 0; k < vcount; k++) {
            const uint8_t *v = buf + voff + (size_t)k * 32u;
            uint32_t spec;
            memcpy(&spec, v + 20, 4);
            WIDEN(zl, zh, flt(v + 8)); WIDEN(rl, rh, flt(v + 12));
            WIDEN(ul, uh, flt(v + 24)); WIDEN(wl, wh, flt(v + 28));
            WIDEN(fl, fh, spec >> 24);
        }
        fprintf(g_log, " | z %.4g..%.4g rhw %.4g..%.4g fog %u..%u uv %.3g..%.3g,%.3g..%.3g |",
                zl, zh, rl, rh, fl, fh, ul, uh, wl, wh);
    } else {
        fprintf(g_log, " | no vertices |");
    }
    for (uint32_t s = 0; s < NSTATES; s++) {
        if (!seen[s]) continue;
        char nm[32];
        name_of(s, nm, sizeof nm);
        if (seen[s] == 1) fprintf(g_log, " %s=%#x", nm, value[s]);
        else fprintf(g_log, " %s*%u", nm, seen[s]);
    }
    if (other) fprintf(g_log, " (and %u past the known states)", other);
    fputc('\n', g_log);
}

int d3d_log_arg(int argc, char **argv, int *i) {
    if (strcmp(argv[*i], "--d3d-log") != 0 || *i + 1 >= argc) return 0;
    g_log = fopen(argv[++*i], "w");
    if (!g_log) fprintf(stderr, "[d3d-log] cannot write %s\n", argv[*i]);
    return 1;
}

void d3d_log_start(void) {
    if (!g_log) return;
    hle_d3d_execute_hook = on_execute;
    fprintf(g_log, "# OpenHellbender Direct3D log 1: frame, batch, vertices copied, triangles"
                   " | depth, rhw, fog and texture coordinate ranges | render states set\n");
}

void d3d_log_frame(void) { g_frame++, g_batch = 0; }

void d3d_log_close(void) {
    if (!g_log) return;
    fprintf(g_log, "# render states over the run: times set, and the values seen\n");
    for (uint32_t s = 0; s < NSTATES; s++) {
        if (!g_sets[s]) continue;
        char nm[32];
        name_of(s, nm, sizeof nm);
        fprintf(g_log, "# %s: %llu, values", nm, (unsigned long long)g_sets[s]);
        uint32_t shown = s == 1 ? 0 : g_nvalues[s];     /* the texture handles are addresses: counted, not listed */
        for (uint32_t k = 0; k < shown; k++) fprintf(g_log, " %#x", g_values[s][k]);
        if (s == 1) fprintf(g_log, " %u%s distinct", g_nvalues[s], g_more_values[s] ? " or more" : "");
        else if (g_more_values[s]) fprintf(g_log, " ...");
        fputc('\n', g_log);
    }
    fclose(g_log);
    g_log = NULL;
}
