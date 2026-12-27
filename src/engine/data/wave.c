/* wave.c - see wave.h */
#include "wave.h"

#include <stdlib.h>
#include <string.h>

static uint32_t dword(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int word(const uint8_t *p) { return p[0] | p[1] << 8; }

int ohb_wave_read(OhbWave *w, const uint8_t *file, size_t size) {
    int channels = 0, bits = 0;
    memset(w, 0, sizeof *w);
    if (size < 12 || memcmp(file, "RIFF", 4) || memcmp(file + 8, "WAVE", 4)) return 0;
    for (size_t at = 12; at + 8 <= size;) {
        const uint8_t *p = file + at + 8;
        size_t n = dword(file + at + 4);
        const size_t room = size - at - 8;
        if (n > room) n = room;                          /* one that ends early is heard as far as it goes */
        if (!memcmp(file + at, "fmt ", 4) && n >= 16) {
            const int kind = word(p);
            channels = word(p + 2), w->rate = (int)dword(p + 4), bits = word(p + 14);
            if ((kind != 1 && kind != 0xFFFE) || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) || w->rate < 100 || w->rate > 400000) return 0;
        } else if (!memcmp(file + at, "data", 4) && channels) {
            const size_t each = (size_t)(channels * bits / 8), count = n / each;
            if (count > 0x7FFFFFF || !(w->sample = (int16_t *)malloc((count + 1) * sizeof *w->sample))) return 0;
            for (size_t i = 0; i < count; i++, p += each) {
                int32_t sum = 0;
                for (int c = 0; c < channels; c++) sum += bits == 8 ? (p[c] - 128) * 256 : (int16_t)word(p + 2 * c);
                w->sample[i] = (int16_t)(sum / channels);
            }
            w->samples = (int)count;
            return 1;
        }
        at += 8 + n + (n & 1);
    }
    return 0;
}
int ohb_wave_load(OhbWave *w, const OhbPod *pod, const char *name) {
    char path[64];
    size_t size;
    memset(w, 0, sizeof *w);
    if (!name[0] || strlen(name) > 48) return 0;
    strcpy(path, "SOUND\\"), strcat(path, name);
    uint8_t *file = ohb_pod_read(pod, path, &size);
    if (!file) return 0;
    const int ok = ohb_wave_read(w, file, size);
    free(file);
    return ok;
}
/* An unrelated recording with the same name must not take its place. The
 * folder is FNV-1a of the original rate and mono samples, little endian,
 * as in tools/upscale_sound.py. This is a lookup key, not authentication. */
int ohb_wave_detail(OhbWave *w, const OhbPod *pack, const char *name) {
    if (!pack->file || !w->sample || w->hd || w->samples < 1 || w->rate < 8000 || w->rate > OHB_HD_RATE ||
        w->samples > 60 * w->rate || !name[0] || strlen(name) > 15) return 0;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int b = 0; b < 32; b += 8) hash = (hash ^ (uint8_t)(w->rate >> b)) * UINT64_C(1099511628211);
    for (int i = 0; i < w->samples; i++) {
        hash = (hash ^ (uint8_t)w->sample[i]) * UINT64_C(1099511628211);
        hash = (hash ^ ((uint16_t)w->sample[i] >> 8)) * UINT64_C(1099511628211);
    }
    char key[33];
    snprintf(key, sizeof key, "%016llx\\%s", (unsigned long long)hash, name);
    const OhbPodEntry *e = ohb_pod_find(pack, key);
    const int n = (int)(((int64_t)w->samples * OHB_HD_RATE + w->rate / 2) / w->rate);
    if (!e || e->size != 44 + 2 * (uint32_t)n) return 0;
    size_t bytes;
    uint8_t *file = ohb_pod_read(pack, key, &bytes);
    if (!file) return 0;
    /* Only the builder's canonical PCM header. No partial or oversized
     * replacement even where the ordinary RIFF reader would accept one. */
    if (bytes == e->size && !memcmp(file, "RIFF", 4) && dword(file + 4) == bytes - 8 &&
        !memcmp(file + 8, "WAVEfmt ", 8) && dword(file + 16) == 16 && word(file + 20) == 1 && word(file + 22) == 1 &&
        dword(file + 24) == OHB_HD_RATE && dword(file + 28) == 2 * OHB_HD_RATE && word(file + 32) == 2 &&
        word(file + 34) == 16 && !memcmp(file + 36, "data", 4) && dword(file + 40) == bytes - 44) {
        OhbWave hd;
        if (ohb_wave_read(&hd, file, bytes)) w->hd = hd.sample, w->hd_samples = hd.samples;
    }
    free(file);
    return w->hd != NULL;
}

void ohb_wave_free(OhbWave *w) { free(w->hd), free(w->sample), memset(w, 0, sizeof *w); }
