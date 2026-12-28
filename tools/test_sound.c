/*
 * test_sound.c - what one hears (src/engine/sound), without a device: sounds,
 * tunes and sentences out of made-up files.
 *
 *   test_sound                                     what CTest runs
 *   test_sound GAME.POD STARTUP.POD [HELLBEND.EXE [hd.pod]] every sound, tune and sentence of the game can be read
 *   test_sound --as-1996 ARCHIVE.POD NAME.MOD RECORD.wav
 *
 * The last one plays a tune's notes with the whole numbers that the original
 * reckoned in, and holds them against what the original itself played: a
 * record of the recompiled game's (--wav), in which nothing else is heard from
 * the tune's first note on.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "mixer.h"
#include "speech.h"
#include "../src/engine/sound/tune.c"                    /* its notes, for --as-1996 */

#include <stdio.h>

static int g_failed;
#define CHECK(ok) ((ok) ? (void)0 : (void)(g_failed = 1, printf("sound: line %d: %s\n", __LINE__, #ok)))
enum { UNIT = 0x10000, RATE = 48000, BLOCK = 480 };

/* ---- files */
static size_t put(uint8_t *f, size_t at, const char *bytes, size_t n) { return memcpy(f + at, bytes, n), at + n; }
static size_t put32(uint8_t *f, size_t at, uint32_t v) { return put(f, at, (char[4]){ (char)v, (char)(v >> 8), (char)(v >> 16), (char)(v >> 24) }, 4); }
static size_t made_wave(uint8_t *f, int channels, int bits, int rate, const uint8_t *data, uint32_t n) {
    size_t at = put(f, 0, "RIFF", 4);
    at = put32(f, at, 0), at = put(f, at, "WAVELIST\3\0\0\0abc\0fmt \20\0\0\0\1\0", 26);   /* another part before it, of odd length */
    f[at++] = (uint8_t)channels, f[at++] = 0, at = put32(f, at, (uint32_t)rate), at = put32(f, at, 0), at = put(f, at, "\0\0", 2);
    f[at++] = (uint8_t)bits, f[at++] = 0, at = put(f, at, "data", 4), at = put32(f, at, n);
    return put(f, at, (const char *)data, n);
}
static void waves(void) {
    static uint8_t f[512];
    const uint8_t eight[] = { 128, 255, 0, 192 }, two[] = { 0, 64, 0, 0, 0, 0xC0, 0, 0xC0 };
    OhbWave w = { 0 };
    size_t n = made_wave(f, 1, 8, 11025, eight, 4);
    CHECK(ohb_wave_read(&w, f, n) && w.samples == 4 && w.rate == 11025);
    CHECK(w.sample[0] == 0 && w.sample[1] > 32000 && w.sample[2] == -32768 && w.sample[3] == 16384);
    ohb_wave_free(&w);
    n = made_wave(f, 2, 16, 22050, two, 8);              /* both of its channels in one */
    CHECK(ohb_wave_read(&w, f, n) && w.samples == 2 && w.rate == 22050 && w.sample[0] == 8192 && w.sample[1] == -16384);
    ohb_wave_free(&w);
    for (size_t less = 0; less < n; less++) if (ohb_wave_read(&w, f, less)) ohb_wave_free(&w);   /* cut short anywhere: read as far as it goes, or not at all */
    f[0] = 'X';
    CHECK(!ohb_wave_read(&w, f, n) && !w.sample);
}

/* ---- tunes: four channels, one pattern, one sample of 40 bytes */
enum { MADE = 1084 + 64 * 16 + 40 };
static void made_tune(uint8_t *f) {
    memset(f, 0, MADE);
    f[20 + 23] = 20, f[20 + 25] = 64;                    /* the first sample: 20 words, as loud as it gets */
    f[950] = 1, memcpy(f + 1080, "M.K.", 4);
    memset(f + 1084 + 64 * 16, 64, 40);
}
static void note(uint8_t *f, int row, int channel, int sample, int period, int effect, int value) {
    uint8_t *c = f + 1084 + 16 * row + 4 * channel;
    c[0] = (uint8_t)((sample & 0xF0) | period >> 8), c[1] = (uint8_t)period, c[2] = (uint8_t)(sample << 4 | effect), c[3] = (uint8_t)value;
}
static float loudest(const float *s, int frames, int side) {
    float most = 0;
    for (int i = 0; i < frames; i++) if (fabsf(s[2 * i + side]) > most) most = fabsf(s[2 * i + side]);
    return most;
}
static void tunes(void) {
    static uint8_t f[MADE];
    static float out[2 * RATE];
    OhbTune t;
    made_tune(f), note(f, 0, 0, 1, 428, 0, 0), note(f, 4, 1, 1, 428, 0xC, 32), note(f, 8, 0, 0, 0, 0xB, 0);
    CHECK(ohb_tune_read(&t, f, sizeof f) && t.channels == 4 && t.orders == 1);
    const int row = RATE * 6 / 50;                       /* six ticks, of which there are 50 in a second */
    memset(out, 0, sizeof out), ohb_tune_mix(&t, out, RATE, RATE, 1);
    CHECK(fabsf(loudest(out, row, 0) - 0.25f) < 0.02f && fabsf(loudest(out, row, 1) - 0.125f) < 0.01f);               /* half as loud on the other side */
    const int lasts = (int)(40.0 / (3536900.0 / 428 / RATE));                                                          /* its 40 samples */
    CHECK(loudest(out + 2 * (lasts + 200), row, 0) < 1e-3f);
    CHECK(loudest(out + 2 * (4 * row - 20), 10, 1) < 1e-3f && fabsf(loudest(out + 2 * 4 * row, row, 1) - 0.125f) < 0.01f);   /* the fourth row's, half as loud, on the right */
    memset(out, 0, sizeof out), ohb_tune_begin(&t);
    for (int k = 0; k < 100; k++) ohb_tune_mix(&t, out + 2 * k * (RATE / 100), RATE / 100, RATE, 1);
    static float whole[2 * RATE];
    ohb_tune_begin(&t), ohb_tune_mix(&t, whole, RATE, RATE, 1);
    CHECK(!memcmp(out, whole, sizeof whole));            /* the same, however it is cut */
    ohb_tune_free(&t);
    made_tune(f), note(f, 0, 0, 1, 428, 0xF, 250);       /* twice as fast */
    CHECK(ohb_tune_read(&t, f, sizeof f));
    ohb_tune_mix(&t, out, row / 2 + 1, RATE, 1), CHECK(t.row == 2 && t.tempo == 250);
    ohb_tune_free(&t);
    for (size_t less = 0; less < sizeof f; less += 7) if (ohb_tune_read(&t, f, less)) ohb_tune_mix(&t, out, RATE, RATE, 1), ohb_tune_free(&t);
    for (unsigned seed = 1; seed < 60; seed++) {         /* whatever its notes are */
        unsigned r = seed;
        for (size_t i = 1084; i < sizeof f; i++) r = r * 1103515245u + 12345u, f[i] = (uint8_t)(r >> 16);
        f[950] = (uint8_t)(1 + seed % 3);
        if (!ohb_tune_read(&t, f, sizeof f)) continue;
        ohb_tune_mix(&t, out, RATE, RATE, 1);
        ohb_tune_free(&t);
    }
}

/* ---- optional 48 kHz path, without any files */
static void detail(void) {
    static OhbFilter filter;
    static float a[2 * RATE], b[2 * RATE];
    static int16_t sine[441];                            /* 40 ms, exactly 150 cycles */
    OhbMixer m, copy;
    ohb_filter_begin(&filter);
    for (int i = 0; i < 441; i++) sine[i] = (int16_t)(16384 * sin(6.283185307179586 * 150 * i / 441));
    OhbWave w = { sine, 441, 11025, NULL, 0 };
    ohb_mixer_begin(&m, RATE);
    const int voice = ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, NULL);
    CHECK(voice == 0);
    m.voice[0].loops = 1;
    copy = m;
    m.quality = (OhbQuality){ &filter, 1, OHB_FADE };
    ohb_mixer_mix(&m, a, RATE), ohb_mixer_mix(&copy, b, RATE);
    double smooth = 0, original = 0;
    for (int i = 0; i < RATE; i++) {
        double exact = 0.25 * sin(6.283185307179586 * 3750 * i / RATE);
        smooth += (a[2*i] - exact) * (a[2*i] - exact);
        original += (b[2*i] - exact) * (b[2*i] - exact);
    }
    CHECK(smooth < 0.0001 * original);
    CHECK(m.voice[0].at == copy.voice[0].at);

    /* A short, non-integral loop. The original clock, both ways through
     * a switch, and the same samples no matter where the callback ends. */
    int16_t plain[3] = { 8192, 8192, 8192 }, hd[13];
    for (int i = 0; i < 13; i++) hd[i] = 16384;
    OhbWave tiny = { plain, 3, 11025, hd, 13 };
    ohb_mixer_begin(&m, RATE);
    CHECK(ohb_mixer_play(&m, &tiny, OHB_SOUND_TURBO, NULL) == 0);
    m.voice[0].loops = 1;
    m.quality = (OhbQuality){ &filter, 1, 0 }, copy = m;
    for (int direction = 1; direction >= 0; direction--) {
        m.quality.on = copy.quality.on = direction;
        ohb_mixer_mix(&m, a, 1000);
        for (int i = 0; i < 1000; i += 20) ohb_mixer_mix(&copy, b + 2 * i, 20);
        CHECK(!memcmp(a, b, 2000 * sizeof(float)));
        CHECK(m.voice[0].at == copy.voice[0].at);
        CHECK(a[0] == (direction ? 0.125f : 0.25f) && a[1999] == (direction ? 0.25f : 0.125f));
        for (int i = 1; i < 1000; i++) CHECK(fabsf(a[2*i] - a[2*i-2]) < 0.0004f);
    }
    CHECK(fabsf(ohb_filtered(&filter, plain, NULL, 0.5, 3, 3, 1) - 0.25f) < 1.e-6f);
    m.quality.on = 1;
    m.held = 1, ohb_mixer_mix(&m, a, BLOCK);
    double at = m.voice[0].at;
    ohb_mixer_mix(&m, a, BLOCK);
    CHECK(m.voice[0].at == at && loudest(a, BLOCK, 0) == 0);
    m.held = 0, ohb_mixer_mix(&m, a, BLOCK);
    CHECK(loudest(a, BLOCK, 0) > 0.24f);

    /* The film path has no pack. Neither its end nor the tune's tick moves. */
    ohb_mixer_begin(&m, RATE);
    ohb_mixer_play(&m, &w, OHB_SOUND_FILM, NULL);
    copy = m, m.quality = (OhbQuality){ &filter, 1, OHB_FADE };
    ohb_mixer_mix(&m, a, 2400), ohb_mixer_mix(&copy, b, 2400);
    CHECK(!m.voice[0].wave && !copy.voice[0].wave && m.voice[0].at == copy.voice[0].at);
    CHECK(memcmp(a, b, 4800 * sizeof(float)) != 0 && loudest(a, 2400, 0) > 0.48f);
    uint8_t f[MADE];
    made_tune(f), note(f, 0, 0, 1, 428, 0, 0);
    OhbTune t;
    CHECK(ohb_tune_read(&t, f, sizeof f));
    m.tune = &t;
    ohb_mixer_mix(&m, a, 2500);
    const int tick = t.tick;
    const double place = t.left;
    CHECK(loudest(a, 2500, 0) == 2 * loudest(a, 2500, 1));
    ohb_tune_begin(&t), copy.tune = &t, ohb_mixer_mix(&copy, b, 2500);
    CHECK(t.tick == tick && t.left == place && memcmp(a, b, 5000 * sizeof(float)) != 0);
    ohb_tune_free(&t);
}

/* ---- everything together */
static void both(OhbMixer *m, float loud[2]) {
    static float out[2 * BLOCK];
    ohb_mixer_mix(m, out, BLOCK), loud[0] = loudest(out, BLOCK, 0), loud[1] = loudest(out, BLOCK, 1);
}
static void mixer(void) {
    static OhbMixer m;
    static int16_t even[RATE / 4];
    for (int i = 0; i < RATE / 4; i++) even[i] = 16384;
    const OhbWave w = { even, RATE / 4, RATE, NULL, 0 }, other = { even, 200, RATE, NULL, 0 };
    OhbFrame ear = { .right = { 1, 0, 0 }, .up = { 0, 1, 0 }, .ahead = { 0, 0, 1 } };
    float loud[2], far[2];
    ohb_mixer_begin(&m, RATE), ohb_mixer_hear(&m, &ear);
    both(&m, loud), CHECK(loud[0] == 0 && loud[1] == 0);
    CHECK(ohb_mixer_play(&m, NULL, OHB_SOUND_NEAR, NULL) == -1);
    const int v = ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, NULL);
    both(&m, loud), CHECK(fabsf(loud[0] - 0.25f) < 0.01f && loud[0] == loud[1]);
    CHECK(ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, NULL) == v && m.voice[v].at == 0);   /* in the cockpit it begins again */
    for (int i = 0; i < 26; i++) both(&m, loud);
    CHECK(loud[0] == 0 && !m.voice[v].wave);             /* it is over */
    /* To the right, and on the other side of the world's edge to the left. */
    ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, (const int32_t[3]){ 10 * UNIT, 0, 0 }), both(&m, loud), CHECK(loud[1] > 3 * loud[0]);
    ear.at[0] = -500 * UNIT, ohb_mixer_hear(&m, &ear), both(&m, loud), both(&m, loud), CHECK(loud[0] < 0.001f && loud[1] < 0.001f);
    ohb_mixer_stop(&m, -1), both(&m, loud), both(&m, loud), CHECK(!ohb_mixer_has(&m, OHB_SOUND_NEAR));
    ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, (const int32_t[3]){ 510 * UNIT, 0, 0 }), both(&m, loud), CHECK(loud[0] > 3 * loud[1]);
    ohb_mixer_begin(&m, RATE), ear.at[0] = 0, ohb_mixer_hear(&m, &ear);
    ohb_mixer_play(&m, &w, OHB_SOUND_BLAST, (const int32_t[3]){ 0, 0, 5 * UNIT }), both(&m, loud);
    ohb_mixer_begin(&m, RATE), ohb_mixer_hear(&m, &ear);
    ohb_mixer_play(&m, &w, OHB_SOUND_BLAST, (const int32_t[3]){ 0, 0, 50 * UNIT }), both(&m, far), CHECK(far[0] > 0 && far[0] < loud[0] / 3 && far[0] < far[1] * 1.1f);
    /* Of his shots there is one, of blasts as many as there are voices. */
    ohb_mixer_begin(&m, RATE);
    const int32_t here[3] = { 0, 0, UNIT };
    const int shot = ohb_mixer_play(&m, &w, OHB_SOUND_FIRED, here);
    CHECK(ohb_mixer_play(&m, &other, OHB_SOUND_FIRED, here) == shot && m.voice[shot].wave == &other);
    for (int i = 1; i < OHB_VOICES; i++) CHECK(ohb_mixer_play(&m, &w, OHB_SOUND_BLAST, here) >= 0);
    CHECK(ohb_mixer_play(&m, &w, OHB_SOUND_BLAST, here) == -1);
    both(&m, loud), CHECK(loud[0] > 0.9f && loud[0] < 1.0f);   /* ever so loud, and not past what there is */
    /* Round and round, till it is told to stop; then softly. */
    ohb_mixer_begin(&m, RATE);
    const int turbo = ohb_mixer_play(&m, &other, OHB_SOUND_TURBO, NULL);
    m.voice[turbo].loops = 1;
    for (int i = 0; i < 20; i++) both(&m, loud);
    CHECK(loud[0] > 0.2f && ohb_mixer_has(&m, OHB_SOUND_TURBO));
    ohb_mixer_stop(&m, OHB_SOUND_TURBO), CHECK(!ohb_mixer_has(&m, OHB_SOUND_TURBO));
    both(&m, loud), CHECK(loud[0] > 0), both(&m, loud), both(&m, loud), CHECK(loud[0] == 0 && !m.voice[turbo].wave);
    /* While she speaks all others are half as loud. */
    ohb_mixer_begin(&m, RATE);
    const OhbWave still = { (int16_t[RATE / 5]){ 0 }, RATE / 5, RATE, NULL, 0 };
    m.voice[ohb_mixer_play(&m, &w, OHB_SOUND_NEAR, NULL)].loops = 1, ohb_mixer_play(&m, &still, OHB_SOUND_SPEECH, NULL);
    for (int i = 0; i < 21; i++) both(&m, i < 20 ? loud : far);
    CHECK(fabsf(loud[0] - 0.125f) < 0.01f && ohb_mixer_has(&m, OHB_SOUND_NEAR) && !ohb_mixer_has(&m, OHB_SOUND_SPEECH));
    for (int i = 0; i < 10; i++) both(&m, far);
    CHECK(fabsf(far[0] - 0.25f) < 0.01f);
    /* The flight stands still: it is quiet but for the menus, and goes on where it was. */
    const double was = m.voice[0].at;
    m.held = 1, both(&m, far), both(&m, far), both(&m, far), CHECK(far[0] == 0 && m.voice[0].at > was && m.voice[0].at < was + 2 * BLOCK);
    ohb_mixer_play(&m, &w, OHB_SOUND_MENU, NULL), both(&m, far), CHECK(far[0] > 0.2f);
    ohb_mixer_stop(&m, OHB_SOUND_MENU), m.held = 0, both(&m, far), both(&m, far), both(&m, far), CHECK(fabsf(far[0] - 0.25f) < 0.01f);
    m.sounds = 0, both(&m, far), both(&m, far), CHECK(far[0] == 0);
    /* A film is as loud as it was made. */
    ohb_mixer_begin(&m, RATE), ohb_mixer_play(&m, &w, OHB_SOUND_FILM, NULL), both(&m, loud), CHECK(fabsf(loud[0] - 0.5f) < 0.01f);
}

/* ---- E.V.E. */
static void speech(void) {
    static OhbSpeech s;
    ohb_speech_begin(&s);
    const OhbSentence *done = ohb_speech_of(&s, "OBJCOMP.WAV");
    CHECK(done == &s.sentence[60] && done->words[0] && !s.from_game && !ohb_speech_of(&s, "none.wav") && !ohb_speech_of(&s, ""));
    CHECK(!strcmp(s.sentence[161].file, "10-sec.wav") && !strcmp(s.sentence[170].file, "1.wav"));
    CHECK(ohb_speech_seconds("short") > 4 && ohb_speech_seconds("something that is a good deal longer than that") > 6);
    static uint8_t junk[4096];
    unsigned r = 7;
    for (size_t i = 0; i < sizeof junk; i++) r = r * 1103515245u + 12345u, junk[i] = (uint8_t)(r >> 16);
    junk[0] = 'M', junk[1] = 'Z', junk[0x3C] = 0x80, junk[0x3D] = junk[0x3E] = junk[0x3F] = 0, memcpy(junk + 0x80, "PE\0\0", 4);
    for (size_t n = 0; n <= sizeof junk; n += 61) CHECK(!ohb_speech_read(&s, junk, n));
    CHECK(s.sentence[60].words[0]);
}

/* ---- with the game's files */
static int game(int argc, char **argv) {
    static OhbSpeech s;
    OhbPod pod[2], pack = { 0 };
    int detailed = 0;
    static OhbFilter filter;
    ohb_filter_begin(&filter);
    if (argc > 4 && !ohb_pod_open(&pack, argv[4])) return printf("no sound pack %s\n", argv[4]), 2;
    int sounds = 0, music = 0, wrong = 0, sentences = 0;
    double seconds = 0;
    for (int i = 0; i < 2; i++) if (!ohb_pod_open(&pod[i], argv[1 + i])) return printf("no archive %s\n", argv[1 + i]), 2;
    for (int i = 0; i < 2; i++) for (uint32_t k = 0; k < pod[i].count; k++) {
        const char *name = pod[i].entries[k].name, *dot = strrchr(name, '.');
        if (!dot) continue;
        if ((dot[1] | 32) == 'w') {
            OhbWave w = { 0 };
            const char *own = strrchr(name, '\\');
            if (ohb_wave_load(&w, &pod[i], own ? own + 1 : name)) sounds++, seconds += (double)w.samples / w.rate; else wrong++, printf("not read: %s\n", name);
            if (pack.file && w.samples) {
                /* An identically named but different source must not match. */
                w.sample[0] ^= 1;
                if (ohb_wave_detail(&w, &pack, own ? own + 1 : name)) wrong++, printf("mismatched source: %s\n", name);
                w.sample[0] ^= 1;
                if (!ohb_wave_detail(&w, &pack, own ? own + 1 : name)) wrong++, printf("no matching detail: %s\n", name);
                else detailed++;
            }
            ohb_wave_free(&w);
        } else if ((dot[1] | 32) == 'm' && (dot[2] | 32) == 'o' && (dot[3] | 32) == 'd') {
            size_t n;
            uint8_t *f = ohb_pod_read(&pod[i], name, &n);
            OhbTune t;
            if (f && ohb_tune_read(&t, f, n)) {
                /* Both read the same instrument data. No audio files written. */
                OhbTune original = t;
                const OhbQuality hd = { &filter, 1, OHB_FADE };
                int changed = 0;
                for (int j = 0; j < 500; j++) {
                    float a[2 * BLOCK] = { 0 }, b[2 * BLOCK] = { 0 };
                    ohb_tune_mix(&original, a, BLOCK, RATE, 1);
                    ohb_tune_mix_quality(&t, b, BLOCK, RATE, 1, &hd);
                    if (memcmp(a, b, sizeof a)) changed = 1;
                    if (t.place != original.place || t.row != original.row || t.tick != original.tick || t.left != original.left) wrong++;
                    for (int c = 0; c < t.channels; c++) if (t.channel[c].at != original.channel[c].at) wrong++;
                }
                if (!changed) wrong++, printf("no change to tune: %s\n", name);
                music++, ohb_tune_free(&t);
            } else wrong++, printf("not read: %s\n", name);
            free(f);
        }
    }
    ohb_speech_begin(&s);
    if (argc > 3) {
        FILE *f = fopen(argv[3], "rb");
        static uint8_t exe[4 << 20];
        const size_t n = f ? fread(exe, 1, sizeof exe, f) : 0;
        if (f) fclose(f);
        if (!ohb_speech_read(&s, exe, n)) wrong++, printf("no sentences in %s\n", argv[3]);
    }
    for (int i = 0; i < OHB_SENTENCES; i++) {
        OhbWave w = { 0 };
        if (!s.sentence[i].file[0]) continue;
        sentences++;
        if (!ohb_wave_load(&w, &pod[0], s.sentence[i].file) && !ohb_wave_load(&w, &pod[1], s.sentence[i].file)) printf("sentence %d: no file %s\n", i, s.sentence[i].file);
        ohb_wave_free(&w);
    }
    printf("%d sounds (%.2f seconds), %d tunes, %d sentences with a file; %d not read\n", sounds, seconds, music, sentences, wrong);
    if (pack.file) printf("%d matching sounds from %u entries\n", detailed, (unsigned)pack.count);
    ohb_pod_close(&pod[0]), ohb_pod_close(&pod[1]), ohb_pod_close(&pack);
    return wrong != 0;
}

/* ---- as the original's mixer has it (0x4537F0): places and steps are 256ths, ticks whole samples, and what comes out has 8 bits */
static int as_1996(char **argv) {
    enum { MOST = 0x1FFF };
    OhbPod pod;
    size_t size;
    OhbTune t;
    char name[64];
    static uint8_t record[2 * 22050 * 600 + 4096];
    snprintf(name, sizeof name, "MUSIC\\%s", argv[1]);
    uint8_t *file = ohb_pod_open(&pod, argv[0]) ? ohb_pod_read(&pod, name, &size) : NULL;
    FILE *f = fopen(argv[2], "rb");
    const size_t read = f ? fread(record, 1, sizeof record, f) : 0;
    if (f) fclose(f);
    if (!file || !ohb_tune_read(&t, file, size) || read < 44 || record[22] != 2 || record[34] != 8) return printf("no tune, or no record of 8 bits in stereo\n"), 2;
    const int rate = record[24] | record[25] << 8;
    const size_t frames = (read - 44) / 2;
    const uint8_t *is = record + 44;
    int at[OHB_TUNE_CHANNELS] = { 0 }, step[OHB_TUNE_CHANNELS] = { 0 }, on[OHB_TUNE_CHANNELS] = { 0 };
    size_t same = 0, begins = 0, k = 0;
    while (begins < frames && is[2 * begins] == 128 && is[2 * begins + 1] == 128) begins++;   /* before its first note */
    for (size_t tick = 0; k < frames - begins; tick++) {
        if (!t.tick) {
            notes(&t, rate);
            for (int c = 0; c < t.channels; c++) if (t.channel[c].begins) t.channel[c].begins = 0, at[c] = 0, on[c] = 1;
        }
        if (++t.tick >= t.speed) t.tick = 0;
        for (int c = 0; c < t.channels; c++) step[c] = t.channel[c].period ? CLOCK * 256 / t.channel[c].period / rate : 0;
        for (int n = rate * 60 / (4 * t.tempo) / 6; n > 0 && k < frames - begins; n--, k++) {
            int side[2] = { 0, 0 }, out[2];
            for (int c = 0; c < t.channels; c++) if (on[c]) {
                const int loud = t.channel[c].volume > 63 ? 63 : t.channel[c].volume, s = t.channel[c].sample;
                side[c & 1] += (loud * t.sample[s].data[at[c] >> 8]) >> 1;
                if ((at[c] += step[c]) >= t.sample[s].samples * 256) on[c] = 0;
            }
            for (int e = 0; e < 2; e++) {
                const int v = side[e] + side[!e] / 2;
                out[e] = ((v > MOST ? MOST : v < -MOST ? -MOST : v) >> 6) + 128;
            }
            if (out[0] == is[2 * (begins + k)] && out[1] == is[2 * (begins + k) + 1]) same++;
            else if (same == k) printf("the first that differs: sample %zu after its first note, %.2f s\n", k, (double)k / rate);
        }
    }
    printf("%zu of %zu samples are the same (%.2f s)\n", same, k, (double)k / rate);
    ohb_tune_free(&t), free(file), ohb_pod_close(&pod);
    return same != k;
}

int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "--as-1996")) return as_1996(argv + 2);
    if (argc > 2) return game(argc, argv);
    waves(), tunes(), mixer(), speech(), detail();
    if (!g_failed) printf("sound: OK\n");
    return g_failed;
}
