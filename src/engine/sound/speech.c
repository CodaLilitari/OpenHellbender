/* speech.c - see speech.h */
#include "speech.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const struct { short number; const char *file, *words; } k_mine[] = {
    { 13, "vul-sec.wav", "Valkyrie cannon on board" }, { 14, "dc-sec.wav", "Dispersion cannon on board" }, { 15, "skl-sec.wav", "Servo kinetic laser on board" },
    { 16, "rfl-sec.wav", "Rapid fire laser on board" }, { 17, "hmmr-sec.wav", "Sledgehammer rockets on board" }, { 18, "scor-sec.wav", "Scorcher missiles on board" },
    { 19, "vip-sec.wav", "Viper missiles on board" }, { 20, "legn-sec.wav", "Legion missiles on board" }, { 21, "indp-sec.wav", "Independence missile on board" },
    { 22, "hell-sed.wav", "Hellion missile on board" }, { 23, "doom-sec.wav", "Mines on board" },
    { 30, "", "No dispersion cannon on board" }, { 31, "", "No rapid fire laser on board" }, { 32, "", "No Sledgehammer rockets on board" },
    { 33, "", "No Scorcher missiles on board" }, { 34, "", "No Viper missiles on board" }, { 35, "", "No Legion missiles on board" },
    { 36, "", "No Independence missiles on board" }, { 37, "", "No Hellion missiles on board" }, { 38, "", "No mines on board" },
    { 39, "engy100.wav", "The energy is full" }, { 41, "hullrpr.wav", "The hull is mended" }, { 60, "objcomp.wav", "Objective done" },
    { 66, "hullrpr.wav", "The hull is whole" }, { 67, "BtechCap.wav", "A piece of Bion technology" }, { 68, "comptech.wav", "The weapon is complete" },
    { 72, "engy-sec.wav", "More energy" }, { 74, "hull-pr.wav", "Some of the hull is mended" }, { 75, "hull-fr.wav", "The hull is whole again" },
    { 76, "engy-max.wav", "The energy is full" }, { 77, "engy-nr.wav", "No energy needed" }, { 78, "hull-rnr.wav", "The hull needs no repair" },
    { 79, "warn-wel.wav", "Little energy for the weapons" }, { 80, "warn-sel.wav", "Little energy for the shield" }, { 81, "dang-hdc.wav", "The hull is badly damaged" },
    { 82, "dang-hil.wav", "Little is left of the hull" }, { 85, "messpod.wav", "The message pod is on board" }, { 87, "accpZone.wav", "All is done here. On to the jump zone" },
    { 88, "compZone.wav", "The mission is done. On to the jump zone" }, { 94, "beaklaun.wav", "Beacon dropped" }, { 299, "20-sec.wav", "20 seconds" },
};
static void put(char *out, size_t room, const char *from) { snprintf(out, room, "%s", from); }

void ohb_speech_begin(OhbSpeech *s) {
    memset(s, 0, sizeof *s);
    for (size_t i = 0; i < sizeof k_mine / sizeof *k_mine; i++) put(s->sentence[k_mine[i].number].file, 16, k_mine[i].file), put(s->sentence[k_mine[i].number].words, 232, k_mine[i].words);
    for (int n = 1; n <= 10; n++) snprintf(s->sentence[171 - n].file, 16, n == 10 ? "10-sec.wav" : "%d.wav", n), snprintf(s->sentence[171 - n].words, sizeof s->sentence[0].words, "%d", n);
}

/* ---- out of the game's program */
static uint32_t dword(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Where an address of the running program is in the file, with so much behind it; or NULL. */
static const uint8_t *at(const uint8_t *exe, size_t size, uint32_t va, size_t room) {
    const uint32_t pe = size > 0x40 && exe[0] == 'M' && exe[1] == 'Z' ? dword(exe + 0x3C) : 0;
    if (!pe || pe > size - 0x40 || memcmp(exe + pe, "PE\0\0", 4)) return NULL;
    const unsigned sections = exe[pe + 6] | exe[pe + 7] << 8, header = exe[pe + 20] | exe[pe + 21] << 8;
    const uint32_t base = dword(exe + pe + 24 + 28);
    for (unsigned i = 0; i < sections; i++) {
        const size_t h = pe + 24 + header + 40 * (size_t)i;
        if (h + 40 > size) return NULL;
        const uint32_t from = base + dword(exe + h + 12), n = dword(exe + h + 16), there = dword(exe + h + 20);
        if (va < from || va - from >= n) continue;
        return there + (size_t)(va - from) + room <= size && va - from + room <= n ? exe + there + (va - from) : NULL;
    }
    return NULL;
}
/* A text of the program's in one line. */
static void text(const uint8_t *exe, size_t size, uint32_t va, char *out, size_t room) {
    const uint8_t *p = at(exe, size, va, 1);
    size_t n = 0;
    for (; p && p < exe + size && *p && n + 1 < room; p++) if (*p >= ' ' && *p < 127) out[n++] = (char)*p; else if (n && out[n - 1] != ' ') out[n++] = ' ';
    out[n] = 0;
}
int ohb_speech_read(OhbSpeech *s, const uint8_t *exe, size_t size) {
    enum { TABLE = 0x505C20, EACH = 36, FILE_ = 0x20000, COMPLETE = 60 };
    const uint8_t *t = at(exe, size, TABLE, (size_t)OHB_SENTENCES * EACH);
    char name[16];
    if (!t) return 0;
    text(exe, size, dword(t + COMPLETE * EACH + 0x14), name, sizeof name);
    if (strcmp(name, "objcomp.wav")) return 0;           /* another edition: its table is somewhere else */
    for (int i = 0; i < OHB_SENTENCES; i++) {
        const uint8_t *r = t + i * EACH;
        if ((int32_t)dword(r) <= 0 || dword(r + 4) != FILE_) continue;
        text(exe, size, dword(r + 0x14), s->sentence[i].file, 16), text(exe, size, dword(r + 0x1C), s->sentence[i].words, 232);
        if (!strcmp(s->sentence[i].file, "pause.wav")) s->sentence[i].file[0] = 0;   /* a tenth of a second of nothing */
    }
    return s->from_game = 1;
}

static int same(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return *a == *b;
}
const OhbSentence *ohb_speech_of(const OhbSpeech *s, const char *file) {
    for (int i = 0; i < OHB_SENTENCES && file[0]; i++) if (same(s->sentence[i].file, file)) return &s->sentence[i];
    return NULL;
}
float ohb_speech_seconds(const char *words) { return 4.0f + (float)strlen(words) / 20.0f; }
