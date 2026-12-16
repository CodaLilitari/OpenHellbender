/*
 * d3d_record.c - --d3d-record F FILE (up to 8): record frame F's Direct3D
 * batches (IDirect3DDevice::Execute, through pcrecomp's execute hooks) so
 * a tool can draw them off screen and compare, batch by batch, with the
 * runtime's picture (worklist item 8c; docs/direct3d.md is the map).
 *
 * Frames are frame-log frames (replay.c): the batches drawn before the
 * Flip that ends frame F. (The --d3d-log counts the same batches one
 * lower: its counter moves at the Flip.)
 *
 * Two files a record: FILE, a text manifest like the frame log's, and its
 * blob (FILE's .d3dframes ending as .d3dblob, else FILE with .d3dblob
 * added) holding the bytes the manifest names by offset, length and
 * FNV-1a 64 hash. In order:
 *
 *   # ...                        what this is; the target's size and format
 *   # viewport ...               the device's viewport as the frame starts
 *   # initial OFF LEN HASH       the target's pixels before the first batch
 *   V COUNT OFF LEN HASH         the processed vertices as the frame starts
 *   T ORD SURFACE GEN ...        a texture's snapshot (pixels in the blob):
 *                                size, pitch, format, masks, colour key
 *   H HANDLE ORD                 the snapshot a guest texture handle names
 *                                from here on (ORD -1: none could be taken)
 *   R STATE VALUE                the render states as the frame starts
 *                                (state 1's value is a texture ordinal)
 *   G STAGE TYPE VALUE           the texture stage states, likewise
 *   X STAGE ORD                  the texture bound to a stage (-1: none)
 *   B FRAME BATCH SIZE VOFF VCOUNT IOFF ILEN COPIED TRIS OFF LEN HASH
 *     REFHASH REFOFF REFLEN BASEOFF BASELEN BASEHASH
 *                                a batch: the execute buffer as written,
 *                                the target just after it ran, and the
 *                                target as it found it (the CPU's 2D since
 *                                the last batch included: blending reads it)
 *   F FRAME BATCHES              the frame is done
 *
 * Mid-frame T and H lines appear as new textures are named. Lines that
 * locate pixels name (surface, gen) snapshots, never a bare handle:
 * handles are host addresses.
 *
 * Recording never clocks anything: host memory and stdio only, and the
 * helpers' flushes finish drawing already queued, so a replay's trace is
 * the same with --d3d-record as without.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32hle.h"
#include "d3d_record.h"

#define MAX_REC   8
#define MAX_TEX   512
#define MAX_HMAP  512

typedef struct {
    uint32_t want;                               /* the frame (frame-log numbering) */
    FILE *mf, *bf;
    uint64_t blob_pos;
    int started, done;
    uint32_t batch;                              /* batches written */
    struct { uint32_t surface, gen; } tex[MAX_TEX];
    int ntex;
    struct { uint32_t handle; int ord; } hmap[MAX_HMAP];
    int nhmap;
    uint64_t init_off, init_len, init_hash;      /* the first batch's base picture */
    int pending;                                 /* a batch in the blob, its B line not yet */
    uint32_t p_size, p_voff, p_vcount, p_ioff, p_ilen, p_copied, p_tris;
    uint64_t p_off, p_len, p_hash;
    uint64_t p_base_off, p_base_len, p_base_hash;   /* the target as this batch found it */
} rec_t;

static rec_t g_rec[MAX_REC];
static int g_nrec;
static uint32_t g_frame = 1;                     /* batches belong to the frame the next Flip ends */
static void (*g_prev_execute)(uint32_t, const uint8_t *, uint32_t, const uint32_t *);
static void (*g_prev_done)(uint32_t);

/* FNV-1a 64 over bytes, as replay.c hashes (a 32-bit word at a time). */
static uint64_t hash_of(const uint8_t *p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    size_t i = 0;
    for (; i + 4 <= n; i += 4) { uint32_t v; memcpy(&v, p + i, 4); h = (h ^ v) * 1099511628211ull; }
    for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

/* Append to the blob; the offset and the bytes' hash come back. */
static uint64_t blob_put(rec_t *r, const uint8_t *p, size_t n, uint64_t *hash) {
    uint64_t off = r->blob_pos;
    if (n) fwrite(p, 1, n, r->bf);
    r->blob_pos += n;
    *hash = hash_of(p, n);
    return off;
}

static char *blob_name(const char *file) {
    static const char frames[] = ".d3dframes", blob[] = ".d3dblob";
    size_t n = strlen(file), nf = sizeof frames - 1, nb = sizeof blob - 1;
    char *out = (char *)malloc(n + nb + 1);
    if (!out) return NULL;
    if (n > nf && !strcmp(file + n - nf, frames)) {
        memcpy(out, file, n - nf);
        memcpy(out + n - nf, blob, nb + 1);
    } else {
        memcpy(out, file, n);
        memcpy(out + n, blob, nb + 1);
    }
    return out;
}

int d3d_record_arg(int argc, char **argv, int *i) {
    if (strcmp(argv[*i], "--d3d-record") != 0 || *i + 2 >= argc) return 0;
    if (g_nrec < MAX_REC) {
        rec_t *r = &g_rec[g_nrec];
        memset(r, 0, sizeof *r);
        r->want = (uint32_t)strtoul(argv[*i + 1], NULL, 0);
        char *bn = blob_name(argv[*i + 2]);
        r->mf = fopen(argv[*i + 2], "w");
        r->bf = bn ? fopen(bn, "wb") : NULL;
        if (r->mf && r->bf) {
            setvbuf(r->mf, NULL, _IOLBF, 0);
            g_nrec++;
        } else {
            fprintf(stderr, "[d3d-record] cannot write %s\n", argv[*i + 2]);
            if (r->mf) fclose(r->mf);
            if (r->bf) fclose(r->bf);
            r->mf = r->bf = NULL;
        }
        free(bn);
    }
    *i += 2;
    return 1;
}

/* The snapshot a handle names now: taken (a T line) the first time its
 * surface is seen at this generation, the mapping noted (an H line)
 * whenever it changes. -1: no snapshot could be taken. */
static int tex_ord(rec_t *r, uint32_t handle) {
    if (!handle) return -1;
    hle_d3d_pixels_t pi;
    int have = hle_d3d_texture_pixels(handle, &pi);
    int ord = -1;
    if (have) {
        for (int k = 0; k < r->ntex; k++)
            if (r->tex[k].surface == pi.surface && r->tex[k].gen == pi.gen) { ord = k; break; }
        if (ord < 0 && r->ntex < MAX_TEX) {
            size_t len = pi.pitch > 0 && pi.h > 0 ? (size_t)pi.pitch * (size_t)pi.h : 0;
            uint64_t hash, off = blob_put(r, pi.px, len, &hash);
            ord = r->ntex;
            r->tex[ord].surface = pi.surface, r->tex[ord].gen = pi.gen;
            r->ntex++;
            fprintf(r->mf, "T %d %#x %u %d %d %d %d %#x %#x %#x %#x %d %#x %#x %llu %llu %#llx\n",
                    ord, pi.surface, pi.gen, pi.w, pi.h, pi.pitch, pi.bpp,
                    pi.rmask, pi.gmask, pi.bmask, pi.amask, pi.ck_src, pi.ck_lo, pi.ck_hi,
                    (unsigned long long)off, (unsigned long long)len, (unsigned long long)hash);
        }
    }
    for (int k = 0; k < r->nhmap; k++)
        if (r->hmap[k].handle == handle) {
            if (r->hmap[k].ord != ord) { r->hmap[k].ord = ord; fprintf(r->mf, "H %#x %d\n", handle, ord); }
            return ord;
        }
    if (r->nhmap < MAX_HMAP) {
        r->hmap[r->nhmap].handle = handle, r->hmap[r->nhmap].ord = ord;
        r->nhmap++;
        fprintf(r->mf, "H %#x %d\n", handle, ord);
    }
    return ord;
}

/* The frame's opening state, at its first batch: the target as it stands,
 * the processed vertices, the states, the bound textures. */
static void record_snapshot(rec_t *r, uint32_t device) {
    hle_d3d_state_t st;
    hle_d3d_pixels_t tp;
    r->started = 1;
    if (!hle_d3d_state(device, &st) || !hle_d3d_target_pixels(device, &tp)) {
        fprintf(r->mf, "# frame %u: no device state could be read\n", r->want);
        r->done = 1;
        return;
    }
    fprintf(r->mf, "# OpenHellbender Direct3D record 1: frame %u (frame-log numbering), its batches in order (FNV-1a 64)\n", r->want);
    fprintf(r->mf, "# target %d %d %d %d %#x %#x %#x %#x\n", tp.w, tp.h, tp.bpp, tp.pitch,
            tp.rmask, tp.gmask, tp.bmask, tp.amask);
    fprintf(r->mf, "# viewport %d %d %d %d %.9g %.9g %.9g %.9g %.9g %.9g\n",
            st.vp_x, st.vp_y, st.vp_w, st.vp_h,
            (double)st.vp_cx, (double)st.vp_cy, (double)st.vp_cw, (double)st.vp_ch,
            (double)st.vp_minz, (double)st.vp_maxz);
    size_t tlen = tp.pitch > 0 && tp.h > 0 ? (size_t)tp.pitch * (size_t)tp.h : 0;
    uint64_t thash, toff = blob_put(r, tp.px, tlen, &thash);
    r->init_off = toff, r->init_len = tlen, r->init_hash = thash;
    fprintf(r->mf, "# initial %llu %llu %#llx\n", (unsigned long long)toff,
            (unsigned long long)tlen, (unsigned long long)thash);
    size_t vlen = (size_t)st.ntlv * 32u;
    uint64_t vhash, voff = blob_put(r, st.tlv, st.tlv ? vlen : 0, &vhash);
    fprintf(r->mf, "V %u %llu %llu %#llx\n", st.ntlv, (unsigned long long)voff,
            (unsigned long long)(st.tlv ? vlen : 0), (unsigned long long)vhash);
    int ord0 = tex_ord(r, st.tex[0]), ord1 = tex_ord(r, st.tex[1]);
    for (uint32_t s = 1; s < 256; s++) {
        if (s == 1) fprintf(r->mf, "R 1 %d\n", ord0);    /* TEXTUREHANDLE, as an ordinal */
        else fprintf(r->mf, "R %u %#x\n", s, st.rs[s]);
    }
    for (uint32_t stage = 0; stage < 2; stage++)
        for (uint32_t ty = 0; ty < 32; ty++)
            fprintf(r->mf, "G %u %u %#x\n", stage, ty, st.tss[stage][ty]);
    fprintf(r->mf, "X 0 %d\nX 1 %d\n", ord0, ord1);
}

static void on_execute(uint32_t device, const uint8_t *buf, uint32_t size, const uint32_t *ed) {
    if (g_prev_execute) g_prev_execute(device, buf, size, ed);
    uint32_t voff = ed[1], vcount = ed[2], ioff = ed[3], ilen = ed[4];
    if (ioff > size || ilen > size - ioff || voff > size || vcount > (size - voff) / 32u)
        return;                                          /* bounds wrong: the runtime clips it to nothing drawn from good parts;
                                                            d3d_log says so; a record of it would not redraw */
    for (int i = 0; i < g_nrec; i++) {
        rec_t *r = &g_rec[i];
        if (r->done || r->want != g_frame) continue;
        if (!r->started) {
            record_snapshot(r, device);
            if (r->done) continue;
            r->p_base_off = r->init_off, r->p_base_len = r->init_len, r->p_base_hash = r->init_hash;
        } else {
            /* The target as this batch finds it: the CPU's 2D since the
             * last batch is in it, and a blended batch reads it. */
            hle_d3d_pixels_t tp;
            r->p_base_len = 0, r->p_base_hash = 0, r->p_base_off = r->blob_pos;
            if (hle_d3d_target_pixels(device, &tp)) {
                size_t blen = tp.pitch > 0 && tp.h > 0 ? (size_t)tp.pitch * (size_t)tp.h : 0;
                r->p_base_off = blob_put(r, tp.px, blen, &r->p_base_hash);
                r->p_base_len = blen;
            }
        }
        uint32_t copied = 0, tris = 0;
        const uint8_t *p = buf + ioff, *end = p + ilen;
        while (p + 4 <= end) {
            uint8_t op = p[0], sz = p[1];
            uint16_t n = (uint16_t)(p[2] | p[3] << 8);
            const uint8_t *q = p + 4;
            p = q + (size_t)sz * n;
            if (p > end || op == 11) break;              /* past the end, or D3DOP_EXIT */
            if (op == 9) {                               /* PROCESSVERTICES */
                for (uint32_t k = 0; k < n; k++) { uint32_t c; memcpy(&c, q + (size_t)k * sz + 8, 4); copied += c; }
            } else if (op == 8) {                        /* STATERENDER: snapshot textures this batch names */
                for (uint32_t k = 0; k < n; k++) {
                    uint32_t s, v;
                    memcpy(&s, q + (size_t)k * sz, 4), memcpy(&v, q + (size_t)k * sz + 4, 4);
                    if (s == 1 && v) tex_ord(r, v);
                }
            } else if (op == 3) {
                tris += n;
            }
        }
        r->p_off = blob_put(r, buf, size, &r->p_hash);
        r->p_len = size;
        r->p_size = size, r->p_voff = voff, r->p_vcount = vcount, r->p_ioff = ioff, r->p_ilen = ilen;
        r->p_copied = copied, r->p_tris = tris;
        r->pending = 1;
    }
}

static void on_done(uint32_t device) {
    if (g_prev_done) g_prev_done(device);
    for (int i = 0; i < g_nrec; i++) {
        rec_t *r = &g_rec[i];
        if (!r->pending) continue;
        hle_d3d_pixels_t tp;
        uint64_t roff = r->blob_pos, rhash = 0;
        size_t rlen = 0;
        if (hle_d3d_target_pixels(device, &tp)) {
            rlen = tp.pitch > 0 && tp.h > 0 ? (size_t)tp.pitch * (size_t)tp.h : 0;
            roff = blob_put(r, tp.px, rlen, &rhash);
        }
        fprintf(r->mf, "B %u %u %u %u %u %u %u %u %u %llu %llu %#llx %#llx %llu %llu %llu %llu %#llx\n",
                g_frame, r->batch + 1, r->p_size, r->p_voff, r->p_vcount, r->p_ioff, r->p_ilen,
                r->p_copied, r->p_tris,
                (unsigned long long)r->p_off, (unsigned long long)r->p_len, (unsigned long long)r->p_hash,
                (unsigned long long)rhash, (unsigned long long)roff, (unsigned long long)rlen,
                (unsigned long long)r->p_base_off, (unsigned long long)r->p_base_len,
                (unsigned long long)r->p_base_hash);
        r->pending = 0;
        r->batch++;
    }
}

void d3d_record_start(void) {
    if (!g_nrec) return;
    g_prev_execute = hle_d3d_execute_hook;
    hle_d3d_execute_hook = on_execute;
    g_prev_done = hle_d3d_execute_done_hook;
    hle_d3d_execute_done_hook = on_done;
}

void d3d_record_frame(void) {
    for (int i = 0; i < g_nrec; i++) {
        rec_t *r = &g_rec[i];
        if (r->done || r->want != g_frame) continue;
        if (!r->started)
            fprintf(r->mf, "# OpenHellbender Direct3D record 1: frame %u (frame-log numbering)\n"
                           "# frame %u: no Direct3D batches\n", r->want, r->want);
        fprintf(r->mf, "F %u %u\n# the end: frame %u, %u batches\n", r->want, r->batch, r->want, r->batch);
        fflush(r->mf);
        if (r->bf) fflush(r->bf);
        r->done = 1;
    }
    g_frame++;
}

void d3d_record_close(void) {
    for (int i = 0; i < g_nrec; i++) {
        rec_t *r = &g_rec[i];
        if (!r->mf) continue;
        if (!r->done)
            fprintf(r->mf, "# frame %u never reached (the run ended in frame %u)\n", r->want, g_frame);
        fclose(r->mf);
        if (r->bf) fclose(r->bf);
        r->mf = r->bf = NULL;
    }
}

