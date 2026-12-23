/* mixer.c - see mixer.h */
#include "mixer.h"
#include "wave_at.h"
#include "../math/way.h"

#include <math.h>
#include <string.h>

void ohb_mixer_begin(OhbMixer *m, int rate) {
    memset(m, 0, sizeof *m);
    m->rate = rate, m->sounds = m->music = m->ducked = 1.0f;
}
static float held(float v, float least, float most) { return v < least ? least : v > most ? most : v; }
/* Straight ahead both ears have half of it, and 16 units to a side one ear has nearly all; the farther, the less, till nothing is left at 64. */
static void from_there(const OhbMixer *m, OhbVoice *v) {
    double far = 0, side = 0;
    for (int i = 0; i < 3; i++) {
        const double way = ohb_less(v->place[i], m->ear.at[i]) / 65536.0;
        far += way * way, side += way * m->ear.right[i];
    }
    const float loud = held(1.0f - (float)sqrt(far) / 64.0f, 0, 1), to = m->mono ? 0 : held((float)side * 4.0f, -63, 63) / 2.0f;
    v->left = held(32.0f - to, 0, 63) / 63.0f * loud, v->right = held(32.0f + to, 0, 63) / 63.0f * loud;
}
int ohb_mixer_play(OhbMixer *m, const OhbWave *w, int of, const int32_t place[3]) {
    OhbVoice *v = NULL;
    if (!w || !w->samples) return -1;
    for (int i = 0; i < OHB_VOICES && !v; i++)
        if (m->voice[i].wave == w && !place && !m->voice[i].placed && !m->voice[i].ends && (m->voice[i].of == OHB_SOUND_MENU) == (of == OHB_SOUND_MENU)) v = &m->voice[i];
    if (place && (of == OHB_SOUND_FIRED || of == OHB_SOUND_THEIRS))
        for (int i = 0; i < OHB_VOICES && !v; i++) if (m->voice[i].wave && m->voice[i].of == of && !m->voice[i].ends) v = &m->voice[i];
    const int again = v != NULL;
    for (int i = 0; i < OHB_VOICES && !v; i++) if (!m->voice[i].wave) v = &m->voice[i];
    if (!v) return -1;
    if (!again) memset(v, 0, sizeof *v);
    v->wave = w, v->at = 0, v->step = (double)w->rate / m->rate, v->of = of, v->placed = place != NULL, v->ends = 0;
    if (place) memcpy(v->place, place, sizeof v->place), from_there(m, v);
    else v->left = v->right = 1.0f;
    return (int)(v - m->voice);
}
void ohb_mixer_stop(OhbMixer *m, int of) {
    for (OhbVoice *v = m->voice; v < m->voice + OHB_VOICES; v++) if (v->wave && (of < 0 || v->of == of)) v->ends = 1;
}
int ohb_mixer_has(const OhbMixer *m, int of) {
    for (const OhbVoice *v = m->voice; v < m->voice + OHB_VOICES; v++) if (v->wave && v->of == of && !v->ends) return 1;
    return 0;
}

void ohb_mixer_hear(OhbMixer *m, const OhbFrame *ear) {
    m->ear = *ear;
    for (OhbVoice *v = m->voice; v < m->voice + OHB_VOICES; v++) if (v->wave && v->placed) from_there(m, v);
}

static float toward(float v, float to, float by) { return to > v ? (to - v < by ? to : v + by) : v - to < by ? to : v - by; }
static void voice(OhbVoice *v, float *out, int frames, float loud, float slow, int waits) {
    const int n = v->wave->samples;
    const float left = v->ends || waits ? 0 : v->left * loud, right = v->ends || waits ? 0 : v->right * loud;
    if (!v->begun) v->begun = 1, v->l = left, v->r = right;   /* a sound begins as loud as it is */
    for (int i = 0; i < frames; i++, out += 2) {
        if (v->at >= n) {
            if (!v->loops) { v->wave = NULL; return; }
            v->at = fmod(v->at, n);
        }
        if ((v->ends || waits) && v->l <= 0 && v->r <= 0) {
            if (v->ends) v->wave = NULL;
            return;
        }
        const int k = (int)v->at;
        #define AT(j) ((j) >= 0 && (j) < n ? (float)v->wave->sample[j] : v->loops ? (float)v->wave->sample[((j) + n) % n] : 0.0f)
        const float s[4] = { AT(k - 1), AT(k), AT(k + 1), AT(k + 2) };
        #undef AT
        const float x = ohb_between(s, (float)(v->at - k)) / 32768.0f;
        out[0] += x * (v->l = toward(v->l, left, slow)), out[1] += x * (v->r = toward(v->r, right, slow));
        v->at += v->step;
    }
}
/* Nothing below three quarters changes, and nothing above gets past 1. */
static float soft(float v) {
    const float a = fabsf(v), knee = 0.75f;
    if (a <= knee) return v;
    const float over = (a - knee) / (1 - knee), s = knee + (1 - knee) * over / (1 + over);
    return v < 0 ? -s : s;
}
void ohb_mixer_mix(OhbMixer *m, float *out, int frames) {
    const float slow = 100.0f / (float)m->rate;          /* from nothing to all of it in 10 ms */
    const float duck = ohb_mixer_has(m, OHB_SOUND_SPEECH) ? 0.5f : 1.0f;
    memset(out, 0, (size_t)frames * 2 * sizeof *out);
    m->ducked = toward(m->ducked, duck, (float)frames * 5.0f / (float)m->rate);
    if (m->tune && m->music > 0) ohb_tune_mix(m->tune, out, frames, m->rate, m->music);
    for (OhbVoice *v = m->voice; v < m->voice + OHB_VOICES; v++)
        if (v->wave) voice(v, out, frames, m->sounds * 0.5f * (v->of == OHB_SOUND_SPEECH || v->of == OHB_SOUND_FILM ? 2.0f : m->ducked), slow, m->held && v->of != OHB_SOUND_MENU);
    for (int i = 0; i < 2 * frames; i++) out[i] = soft(out[i]);
    if (m->swapped) for (int i = 0; i < frames; i++) { const float t = out[2 * i]; out[2 * i] = out[2 * i + 1], out[2 * i + 1] = t; }
}
