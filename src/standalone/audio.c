/* audio.c - see audio.h */
#include "audio.h"
#include "replace.h"
#include "mixer.h"
#include "local_file.h"
#include "speech.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

enum { RATE = OHB_HD_RATE, WAVES = 512, WAITING = 2, PLAYED = 256, ABOUT = 8 /* steps */ };
typedef struct { char name[24]; OhbWave wave; } Kept;
typedef struct { char name[16]; int of; uint32_t step; int time; } Played;
struct OhbAudio {
    const OhbPod *game, *startup;
    SDL_AudioStream *stream;                             /* its lock keeps the mixer to one of the two threads */
    OhbReplacement recording;                           /* or this, in place of a device */
    Uint32   written;
    int      write_failed;
    OhbMixer mixer;
    OhbFilter filter;
    OhbPod    pack;
    int       prepared, configured;
    OhbTune  tune;
    OhbWave  film;
    char     playing[40], level[40];                     /* the tune now, and the level's own */
    Kept     kept[WAVES];
    int      keeps;
    OhbSpeech speech;
    struct { char file[20]; const char *words; double till; } next[WAITING];   /* sentences that wait for the one before; till then they still matter */
    int      nexts;
    const char *words;
    double   words_till, seconds;                        /* the flight's */
    int      speaks, last_second;
    Played   played[PLAYED];                             /* with several who fly: what was heard of the last steps */
    uint32_t plays;
};

static void lock(OhbAudio *a)   { if (a->stream) SDL_LockAudioStream(a->stream); }
static void unlock(OhbAudio *a) { if (a->stream) SDL_UnlockAudioStream(a->stream); }

/* ---- files */
static const OhbWave *wave(OhbAudio *a, const char *name) {
    for (int i = 0; i < a->keeps; i++) if (!SDL_strcasecmp(a->kept[i].name, name)) return a->kept[i].wave.samples ? &a->kept[i].wave : NULL;
    if (a->keeps == WAVES || !name[0]) return NULL;
    Kept *k = &a->kept[a->keeps++];
    SDL_strlcpy(k->name, name, sizeof k->name);
    if (!ohb_wave_load(&k->wave, a->game, name)) ohb_wave_load(&k->wave, a->startup, name);
    if (a->pack.file) ohb_wave_detail(&k->wave, &a->pack, name);
    return k->wave.samples ? &k->wave : NULL;            /* one that is not there is looked for once */
}
static void speech(OhbAudio *a, const char *folder) {
    static const char *const in[] = { "", "../", "../../" };
    char path[1200];
    ohb_speech_begin(&a->speech);
    for (size_t i = 0; i < SDL_arraysize(in) && folder && !a->speech.from_game; i++) for (int low = 0; low < 2 && !a->speech.from_game; low++) {
        size_t size = 0;
        SDL_snprintf(path, sizeof path, "%s/%s%s", folder, in[i], low ? "hellbend.exe" : "HELLBEND.EXE");
        void *exe = SDL_LoadFile(path, &size);
        if (exe) ohb_speech_read(&a->speech, (const uint8_t *)exe, size);
        SDL_free(exe);
    }
}
/* From its beginning, or on when it is the one already. */
static void tune(OhbAudio *a, const char *name) {
    char path[40];
    size_t size;
    if (!SDL_strcasecmp(a->playing, name)) return;
    SDL_snprintf(path, sizeof path, "MUSIC\\%s", name);
    uint8_t *file = name[0] ? ohb_pod_read(a->game, path, &size) : NULL;
    if (!file && name[0]) file = ohb_pod_read(a->startup, path, &size);
    OhbTune now = { 0 }, was;
    if (file) ohb_tune_read(&now, file, size);
    free(file);
    lock(a), was = a->tune, a->tune = now, unlock(a);
    ohb_tune_free(&was);
    SDL_strlcpy(a->playing, name, sizeof a->playing);
}

/* ---- the device */
static void SDLCALL more(void *who, SDL_AudioStream *stream, int bytes, int total) {
    OhbAudio *a = (OhbAudio *)who;
    float out[2 * 512];
    (void)total;
    for (int frames = bytes / (int)(2 * sizeof(float)); frames > 0; frames -= 512) {
        const int n = SDL_min(frames, 512);
        ohb_mixer_mix(&a->mixer, out, n);
        SDL_PutAudioStreamData(stream, out, n * (int)(2 * sizeof(float)));
    }
}
static int header(OhbAudio *a) {
    const Uint32 bytes = a->written;
    return SDL_SeekIO(a->recording.file, 0, SDL_IO_SEEK_SET) == 0 &&
           SDL_WriteIO(a->recording.file, "RIFF", 4) == 4 && SDL_WriteU32LE(a->recording.file, 36 + bytes) &&
           SDL_WriteIO(a->recording.file, "WAVEfmt ", 8) == 8 && SDL_WriteU32LE(a->recording.file, 16) &&
           SDL_WriteU16LE(a->recording.file, 1) && SDL_WriteU16LE(a->recording.file, 2) && SDL_WriteU32LE(a->recording.file, RATE) &&
           SDL_WriteU32LE(a->recording.file, RATE * 4) && SDL_WriteU16LE(a->recording.file, 4) && SDL_WriteU16LE(a->recording.file, 16) &&
           SDL_WriteIO(a->recording.file, "data", 4) == 4 && SDL_WriteU32LE(a->recording.file, bytes);
}
static void write_step(OhbAudio *a) {                    /* a 60th of a second */
    float out[2 * RATE / 60];
    Sint16 s[2 * RATE / 60];
    ohb_mixer_mix(&a->mixer, out, RATE / 60);
    for (size_t i = 0; i < SDL_arraysize(s); i++) s[i] = SDL_Swap16LE((Sint16)(out[i] * 32767.0f));
    if (a->written > SDL_MAX_UINT32 - 36 - sizeof s || SDL_WriteIO(a->recording.file, s, sizeof s) != sizeof s) a->write_failed = 1;
    else a->written += (Uint32)sizeof s;
}

void ohb_audio_write(OhbAudio *a) { if (a && a->recording.file && !a->write_failed) write_step(a); }

OhbAudio *ohb_audio_open(const OhbPod *game, const OhbPod *startup, const char *folder, const char *file) {
    OhbAudio *a = (OhbAudio *)SDL_calloc(1, sizeof *a);
    if (!a) return NULL;
    a->game = game, a->startup = startup, a->speaks = 1;
    ohb_mixer_begin(&a->mixer, RATE), a->mixer.tune = &a->tune;
    if (file) {
        if (ohb_replace_begin(&a->recording, file) && !header(a)) ohb_replace_end(&a->recording, 0);
    } else {
        const SDL_AudioSpec spec = { SDL_AUDIO_F32, 2, RATE };
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) && (a->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, more, a))) SDL_ResumeAudioStreamDevice(a->stream);
    }
    if (!a->recording.file && !a->stream) { SDL_Log("no sound: %s", SDL_GetError()); SDL_free(a); return NULL; }
    speech(a, folder);
    return a;
}
int ohb_audio_close(OhbAudio *a, int keep) {
    int ok = 1;
    if (!a) return 1;
    if (a->stream) SDL_DestroyAudioStream(a->stream);
    if (a->recording.file) {
        ok = ohb_replace_end(&a->recording, keep && !a->write_failed && header(a));
        if (keep && !ok) SDL_Log("Could not finish the WAV recording");
    }
    ohb_tune_free(&a->tune), ohb_wave_free(&a->film), ohb_pod_close(&a->pack);
    for (int i = 0; i < a->keeps; i++) ohb_wave_free(&a->kept[i].wave);
    SDL_free(a);
    return ok;
}
void ohb_audio_set(OhbAudio *a, float sounds, float music, int speaks) {
    if (!a) return;
    lock(a), a->mixer.sounds = sounds, a->mixer.music = music, unlock(a);
    a->speaks = speaks;
}
/* The ordinary archive reader checks the table and extents. Bound the extra
 * cache and distinguish a sound pack from one of the original archives. */
static int sound_pack(OhbPod *pack, const char *path) {
    if (!ohb_pod_open_file(pack, ohb_open_local(path))) return 0;
    uint64_t total = 0;
    for (uint32_t i = 0; i < pack->count; i++) total += pack->entries[i].size;
    char id[sizeof "OpenHellbender HD Sound 1"];
    if (pack->count && pack->count <= WAVES && total <= 96 * 1024 * 1024 &&
        !fseek(pack->file, 4, SEEK_SET) && fread(id, 1, sizeof id, pack->file) == sizeof id &&
        !SDL_memcmp(id, "OpenHellbender HD Sound 1", sizeof id)) return 1;
    ohb_pod_close(pack);
    return 0;
}
int ohb_audio_hd(OhbAudio *a, int on, const char *path) {
    if (!a) return 0;
    if (on && !a->prepared) {
        /* Until the filter is published under the lock the callback only
         * reads the native samples. Never wait for disk with that lock held. */
        const char *base = SDL_GetBasePath();
        char file[1200];
        const int n = SDL_snprintf(file, sizeof file, "%ssounds/hd.pod", base ? base : "./");
        ohb_filter_begin(&a->filter);
        if (path || (n > 0 && (size_t)n < sizeof file)) sound_pack(&a->pack, path ? path : file);
        if (path && !a->pack.file) { SDL_Log("Cannot read sound pack: %s", path); return -1; }
        if (a->pack.file) {
            for (int i = 0; i < a->keeps; i++) ohb_wave_detail(&a->kept[i].wave, &a->pack, a->kept[i].name);
            SDL_Log("HD audio: %u sound pack entries", (unsigned)a->pack.count);
        } else SDL_Log("HD audio: built-in filter");
        a->prepared = 1;
    }
    lock(a);
    OhbQuality *q = &a->mixer.quality;
    q->filter = a->prepared ? &a->filter : NULL, q->on = on;
    if (!a->configured) q->blend = on ? OHB_FADE : 0;
    a->configured = 1;
    unlock(a);
    return a->pack.file != NULL;
}
void ohb_audio_pause(OhbAudio *a, int on) { if (a) lock(a), a->mixer.held = on, unlock(a); }
void ohb_audio_away(OhbAudio *a, int on) {
    if (!a || !a->stream) return;
    if (on) SDL_PauseAudioStreamDevice(a->stream); else SDL_ResumeAudioStreamDevice(a->stream);
}

/* ---- what is heard */
static void quiet(OhbAudio *a) {
    lock(a), a->mixer.held = 0, ohb_mixer_stop(&a->mixer, -1), unlock(a);
    a->nexts = 0, a->words = NULL, a->last_second = -1;
}
void ohb_audio_title(OhbAudio *a) {
    if (!a) return;
    quiet(a), a->playing[0] = 0;
    for (uint32_t i = 0; i < a->startup->count; i++)     /* the only one there */
        if (!SDL_strncasecmp(a->startup->entries[i].name, "MUSIC\\", 6)) { tune(a, a->startup->entries[i].name + 6); return; }
    tune(a, "");
}
void ohb_audio_level(OhbAudio *a, const OhbWorld *w) {
    if (!a) return;
    quiet(a), a->seconds = 0, SDL_zeroa(a->played);
    SDL_strlcpy(a->level, w->file.music, sizeof a->level);
    a->playing[0] = 0, tune(a, a->level);
}
void ohb_audio_film(OhbAudio *a, int16_t *sample, int samples, int rate) {
    if (!a) { free(sample); return; }
    OhbWave was = a->film;
    quiet(a), tune(a, "");
    lock(a);
    for (OhbVoice *v = a->mixer.voice; v < a->mixer.voice + OHB_VOICES; v++) if (v->wave == &a->film) v->wave = NULL;
    a->film = (OhbWave){ sample, samples, rate, NULL, 0 };
    ohb_mixer_play(&a->mixer, &a->film, OHB_SOUND_FILM, NULL);
    unlock(a);
    ohb_wave_free(&was);
}
void ohb_audio_film_over(OhbAudio *a) { if (a) lock(a), ohb_mixer_stop(&a->mixer, OHB_SOUND_FILM), unlock(a); }
void ohb_audio_play(OhbAudio *a, const char *name, int menu) {
    if (!a) return;
    const OhbWave *w = wave(a, name);
    lock(a), ohb_mixer_play(&a->mixer, w, menu ? OHB_SOUND_MENU : OHB_SOUND_NEAR, NULL), unlock(a);
}
void ohb_audio_hear(OhbAudio *a, const OhbFrame *eye) { if (a) lock(a), ohb_mixer_hear(&a->mixer, eye), unlock(a); }

static void says(OhbAudio *a, const OhbSaid *said) {
    const OhbSentence *s = said->number >= 0 && said->number < OHB_SENTENCES ? &a->speech.sentence[said->number] : ohb_speech_of(&a->speech, said->file);
    if (a->nexts == WAITING) return;
    SDL_strlcpy(a->next[a->nexts].file, s ? s->file : said->file, sizeof a->next[0].file);
    a->next[a->nexts].words = s && s->words[0] ? s->words : NULL, a->next[a->nexts++].till = a->seconds + 4.0;
}
/* One sentence after the other; what has waited for too long is not worth saying any more. */
static void speak(OhbAudio *a) {
    while (a->nexts && !ohb_mixer_has(&a->mixer, OHB_SOUND_SPEECH)) {
        const OhbWave *w = a->next[0].file[0] && a->speaks && a->next[0].till > a->seconds ? wave(a, a->next[0].file) : NULL;
        if (a->next[0].till > a->seconds && a->next[0].words) a->words = a->next[0].words, a->words_till = a->seconds + ohb_speech_seconds(a->words);
        if (w) ohb_mixer_play(&a->mixer, w, OHB_SOUND_SPEECH, NULL);
        SDL_memmove(a->next, a->next + 1, (size_t)--a->nexts * sizeof *a->next);
    }
    if (a->words && a->seconds > a->words_till) a->words = NULL;
}
static void round_and_round(OhbAudio *a, int of, const char *name, int on) {
    if (!on) { ohb_mixer_stop(&a->mixer, of); return; }
    if (ohb_mixer_has(&a->mixer, of)) return;
    const int v = ohb_mixer_play(&a->mixer, wave(a, name), of, NULL);
    if (v >= 0) a->mixer.voice[v].loops = 1;
}
/* ---- several who fly: a step that is flown once more has much the same noises as before, a little earlier or later */
static void remember(OhbAudio *a, const char *name, int of, uint32_t step, int time) {
    Played *p = &a->played[a->plays++ % PLAYED];
    SDL_strlcpy(p->name, name, sizeof p->name), p->of = of, p->step = step, p->time = time;
}
static int is_new(OhbAudio *a, const char *name, int of, uint32_t step, int time, uint32_t about) {   /* each that was heard stands for one of them */
    for (int i = 0; i < PLAYED; i++) {
        Played *p = &a->played[i];
        if (!p->name[0] || p->time == time || p->of != of || step - p->step + about > 2 * about || SDL_strcasecmp(p->name, name)) continue;
        p->time = time;
        return 0;
    }
    remember(a, name, of, step, time);
    return 1;
}
static const char *sentence(const OhbSaid *s, char name[16]) {
    if (s->number >= 0) SDL_snprintf(name, 16, "#%d", s->number); else SDL_strlcpy(name, s->file, 16);
    return name;
}
void ohb_audio_again(OhbAudio *a, const OhbFlight *f, int time) {
    if (!a) return;
    const OhbScene *s = f->scene;
    const OhbWorld *w = f->world;
    const uint32_t step = f->several.steps;
    char name[16];
    for (int i = 0; i < s->noises; i++) wave(a, s->noise[i].name);
    for (int i = 0; i < w->hears; i++) wave(a, w->heard[i].name);
    lock(a);
    for (int i = 0; i < s->noises; i++) if (is_new(a, s->noise[i].name, s->noise[i].of, step, time, ABOUT))
        ohb_mixer_play(&a->mixer, wave(a, s->noise[i].name), s->noise[i].of, s->noise[i].here ? NULL : s->noise[i].at);
    for (int i = 0; i < w->hears; i++) if (is_new(a, w->heard[i].name, OHB_SOUND_NEAR, step, time, ABOUT)) ohb_mixer_play(&a->mixer, wave(a, w->heard[i].name), OHB_SOUND_NEAR, w->heard[i].at);
    for (int i = 0; i < s->says; i++) if (is_new(a, sentence(&s->said[i], name), OHB_SOUND_SPEECH, step, time, 60)) says(a, &s->said[i]);
    unlock(a);
}
void ohb_audio_step(OhbAudio *a, const OhbFlight *f) {
    if (!a) return;
    const OhbScene *s = f->scene;
    const OhbWorld *w = f->world;
    const OhbGoal *g = &s->battle.goal[s->battle.now];
    a->seconds = w->seconds;
    tune(a, s->music[0] ? s->music : a->level);          /* a guardian has one of its own */
    for (int i = 0; i < s->noises; i++) wave(a, s->noise[i].name);   /* read before the device has to wait */
    for (int i = 0; i < w->hears; i++) wave(a, w->heard[i].name);
    if (s->turbo) wave(a, "engine4.wav");
    if (s->hunted) wave(a, "m-lock7.wav");
    const int second = g->time > 0 ? g->time >> 16 : -1; /* the time for what there is to do runs out */
    if (second >= 0 && a->last_second >= 0 && second != a->last_second) wave(a, "beep.wav");
    for (int i = 0; i < s->says; i++) says(a, &s->said[i]);
    for (int i = 0; a->speaks && i < a->nexts; i++) if (a->next[i].file[0]) wave(a, a->next[i].file);
    lock(a);
    for (int i = 0; i < s->noises; i++) ohb_mixer_play(&a->mixer, wave(a, s->noise[i].name), s->noise[i].of, s->noise[i].here ? NULL : s->noise[i].at);
    for (int i = 0; i < w->hears; i++) ohb_mixer_play(&a->mixer, wave(a, w->heard[i].name), OHB_SOUND_NEAR, w->heard[i].at);
    round_and_round(a, OHB_SOUND_TURBO, "engine4.wav", s->turbo);
    round_and_round(a, OHB_SOUND_WARNING, "m-lock7.wav", s->hunted);
    if (second >= 0 && a->last_second >= 0 && second != a->last_second) ohb_mixer_play(&a->mixer, wave(a, "beep.wav"), OHB_SOUND_NEAR, NULL);
    a->last_second = second;
    for (int i = 0; i < s->noises && s->battle.pilot; i++) remember(a, s->noise[i].name, s->noise[i].of, f->several.steps, 0);
    for (int i = 0; i < w->hears && s->battle.pilot; i++) remember(a, w->heard[i].name, OHB_SOUND_NEAR, f->several.steps, 0);
    for (int i = 0; i < s->says && s->battle.pilot; i++) remember(a, sentence(&s->said[i], (char[16]){ 0 }), OHB_SOUND_SPEECH, f->several.steps, 0);
    speak(a);
    if (a->recording.file && !a->write_failed) {
        const OhbFrame ear = ohb_flight_eye(f, 1.0f);
        ohb_mixer_hear(&a->mixer, &ear), write_step(a);
    }
    unlock(a);
}
const char *ohb_audio_words(const OhbAudio *a) { return a ? a->words : NULL; }
