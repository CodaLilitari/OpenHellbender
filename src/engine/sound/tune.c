/* tune.c - see tune.h */
#include "tune.h"
#include "wave_at.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HEAD = 1084, NAMES = 20, SAMPLE = 30, ORDER = 950, CLOCK = 3536900 /* what a period is a part of: 0x4537F0 has 0x35F80400 / 256; an Amiga had 3546895 */ };

int ohb_tune_read(OhbTune *t, const void *file, size_t size) {
    memset(t, 0, sizeof *t);
    if (size < HEAD || !(t->file = (uint8_t *)malloc(size))) return 0;
    const uint8_t *f = (const uint8_t *)memcpy(t->file, file, size), *tag = f + HEAD - 4;
    if (!memcmp(tag, "M.K.", 4)) t->channels = 4;
    else if (tag[0] >= '1' && tag[0] <= '8' && !memcmp(tag + 1, "CHN", 3)) t->channels = tag[0] - '0';
    t->order = f + ORDER + 2, t->orders = f[ORDER], t->pattern = f + HEAD;
    for (int i = 0; i < 128; i++) if (t->order[i] >= t->patterns) t->patterns = t->order[i] + 1;
    size_t at = HEAD + (size_t)t->patterns * OHB_TUNE_ROWS * (size_t)t->channels * 4;
    if (!t->channels || t->orders < 1 || t->orders > 128 || at > size) { ohb_tune_free(t); return 0; }
    for (int i = 1; i < OHB_TUNE_SAMPLES; i++) {
        const uint8_t *s = f + NAMES + SAMPLE * (i - 1) + 22;
        size_t n = (size_t)(s[0] << 8 | s[1]) * 2;
        if (n > size - at) n = size - at;
        t->sample[i].data = (const int8_t *)f + at, t->sample[i].samples = (int)n, t->sample[i].volume = s[3] > 64 ? 64 : s[3], at += n;
        const int again = (s[4] << 8 | s[5]) * 2, round = (s[6] << 8 | s[7]) * 2;
        if (round > 2 && again + round <= (int)n) t->sample[i].again = again, t->sample[i].round = round;
    }
    ohb_tune_begin(t);
    return 1;
}
void ohb_tune_free(OhbTune *t) { free(t->file), memset(t, 0, sizeof *t); }
void ohb_tune_begin(OhbTune *t) {
    memset(t->channel, 0, sizeof t->channel);
    t->place = t->row = t->tick = 0, t->speed = 6, t->tempo = 125, t->left = 0;
}

/* What stands in a row, at its first tick; and at the last one it goes on. */
static void notes(OhbTune *t, int rate) {
    int next = t->row + 1, place = t->place;
    const uint8_t *cell = t->pattern + ((size_t)t->order[t->place] * OHB_TUNE_ROWS + (size_t)t->row) * (size_t)t->channels * 4;
    for (int c = 0; c < t->channels; c++, cell += 4) {
        OhbTuneChannel *ch = &t->channel[c];
        const int period = (cell[0] & 15) << 8 | cell[1], sample = (cell[0] & 0xF0) | cell[2] >> 4, value = cell[3];
        if (sample && sample < OHB_TUNE_SAMPLES) ch->sample = sample;
        if (period) ch->period = period;
        /* A note without a sample is the last one's, and a sample without a note begins again, both as loud as it is by itself: not as others play them. */
        if ((period || sample) && ch->sample && ch->period) ch->at = 0, ch->begins = 1, ch->wrapped = 0, ch->step = (double)CLOCK / ch->period / rate, ch->volume = t->sample[ch->sample].volume;
        switch (cell[2] & 15) {
        case 0xB: place = value - 1, next = OHB_TUNE_ROWS; break;
        case 0xC: ch->volume = value > 64 ? 64 : value; break;
        case 0xD: next = OHB_TUNE_ROWS; break;
        case 0xF: if (value >= 32) t->tempo = value; else if (value) t->speed = value; break;
        default: break;
        }
    }
    if (next >= OHB_TUNE_ROWS) next = 0, place++;
    if (place >= t->orders || place < 0) place = 0;
    t->row = next, t->place = place;
}
/* A channel's sample from here on; the odd ones are on the right, the even ones on the left, and half as loud on the other side. */
static void channel(const OhbTune *t, OhbTuneChannel *ch, int side, float *out, int frames, int rate, float volume, const OhbQuality *q, int offset) {
    const int samples = ch->sample ? t->sample[ch->sample].samples : 0, again = t->sample[ch->sample].again, round = t->sample[ch->sample].round;
    const int8_t *data = t->sample[ch->sample].data;
    const float loud = (float)ch->volume / 64.0f * volume * 0.5f, slow = 200.0f / (float)rate;   /* it gets louder or softer within 5 ms */
    const float to[2] = { side ? loud / 2 : loud, side ? loud : loud / 2 }, fade = 1.0f - 1000.0f / (float)rate;
    if (ch->begins) {
        ch->begins = 0, ch->left = to[0], ch->right = to[1];
        for (int k = 0; k < 2; k++) ch->rest[k] += ch->last[k], ch->last[k] = 0;
    }
    for (int i = 0; i < frames; i++, out += 2) {
        for (int k = 0; k < 2; k++) out[k] += ch->rest[k], ch->rest[k] = fabsf(ch->rest[k]) < 1e-5f ? 0 : ch->rest[k] * fade;
        if (round && ch->at >= again + round) {
            ch->at -= round;
            ch->wrapped = 1;
        }
        if (ch->at >= samples) {                         /* it is over */
            if (ch->last[0] == 0 && ch->last[1] == 0 && ch->rest[0] == 0 && ch->rest[1] == 0) return;
            for (int k = 0; k < 2; k++) ch->rest[k] += ch->last[k], ch->last[k] = 0;
            continue;
        }
        const int n = (int)ch->at;
        const float s[4] = { n ? data[n - 1] : 0, data[n], n + 1 < samples ? data[n + 1] : 0, n + 2 < samples ? data[n + 2] : 0 };
        float v = ohb_between(s, (float)(ch->at - n)) / 128.0f;
        if (q && ch->step < 1.0) {
            const float hd = ohb_filtered(q->filter, NULL, data, ch->at, round ? again + round : samples, round, ch->wrapped);
            const int blend = ohb_blend(q, offset + i);
            v = blend == OHB_FADE ? hd : v + (hd - v) * ((float)blend / OHB_FADE);
        }
        ch->left += to[0] > ch->left ? (to[0] - ch->left < slow ? to[0] - ch->left : slow) : (ch->left - to[0] < slow ? to[0] - ch->left : -slow);
        ch->right += to[1] > ch->right ? (to[1] - ch->right < slow ? to[1] - ch->right : slow) : (ch->right - to[1] < slow ? to[1] - ch->right : -slow);
        ch->last[0] = v * ch->left, ch->last[1] = v * ch->right;
        out[0] += ch->last[0], out[1] += ch->last[1];
        ch->at += ch->step;
    }
}
void ohb_tune_mix(OhbTune *t, float *out, int frames, int rate, float volume) {
    ohb_tune_mix_quality(t, out, frames, rate, volume, NULL);
}
void ohb_tune_mix_quality(OhbTune *t, float *out, int frames, int rate, float volume, const OhbQuality *q) {
    if (!t->file) return;
    int offset = 0;
    while (frames > 0) {
        if (t->left < 1) {                               /* the next tick */
            if (!t->tick) notes(t, rate);
            if (++t->tick >= t->speed) t->tick = 0;
            t->left += (double)rate * 2.5 / t->tempo;
        }
        const int n = t->left < frames ? (int)t->left : frames;
        for (int c = 0; c < t->channels; c++) channel(t, &t->channel[c], c & 1, out, n, rate, volume, q, offset);
        t->left -= n, out += 2 * n, frames -= n, offset += n;
    }
}
