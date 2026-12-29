/* hel.c - see hel.h */
#include "hel.h"

#include <string.h>

/* In this order, each where it was in the original's memory and how long it is (0x41E420). */
static const struct { uint32_t at, size; } k_part[] = {
    { 0x782030, 202000 }, { 0x614570, 26624 }, { 0x612230, 512 }, { 0x613700, 1408 }, { 0x61AE60, 3584 }, { 0x61BCE0, 256 }, { 0x6144D0, 160 }, { 0x613CD0, 2048 },
    { 0x66FD60, 7200 }, { 0x5B3830, 64 }, { 0x512568, 4 }, { 0x612220, 4 }, { 0x5B39EC, 4 }, { 0x6283BC, 4 }, { 0x51255C, 4 }, { 0x512560, 4 }, { 0x512564, 4 }, { 0x512558, 4 },
    { 0x512588, 4 }, { 0x512628, 4 }, { 0x781848, 4 }, { 0x671980, 4 }, { 0x50CC6C, 4 }, { 0x62D630, 4 }, { 0x512618, 4 }, { 0x51262C, 4 }, { 0x666CB0, 1072 }, { 0x628390, 20 },
    { 0x5125E4, 4 }, { 0x5B3664, 4 }, { 0x5B39BC, 4 }, { 0x5B39F0, 4 }, { 0x5B3A1C, 4 }, { 0x5B3348, 4 }, { 0x5B3670, 4 }, { 0x6499B0, 40 }, { 0x5126A0, 4 }, { 0x5125D4, 4 },
    { 0x611C18, 4 }, { 0x51261C, 4 }, { 0x512620, 4 }, { 0x5C13A0, 40000 }, { 0x5B3A20, 36240 }, { 0x612430, 4800 }, { 0x61BDE0, 4800 }, { 0x7B3550, 802000 }, { 0x62D678, 4 },
    { 0x62D63C, 4 }, { 0x62D6E0, 4 }, { 0x62D6E4, 4 }, { 0x50E6FC, 4 }, { 0x62D634, 4 }, { 0x512724, 4 }, { 0x61D0C0, 16384 }, { 0x654664, 4 }, { 0x654668, 4 }, { 0x654660, 4 },
    { 0x512624, 4 }, { 0x674D68, 4 }, { 0x674D74, 4 }, { 0x5C00D0, 4 }, { 0x674D70, 4 }, { 0x674D6C, 4 }, { 0x75B0E0, 36000 }, { 0x763D90, 46000 }, { 0x6283AC, 4 },
    { 0x625140, 12800 }, { 0x505390, 4 }, { 0x505394, 4 }
};

enum { PARTS = sizeof k_part / sizeof *k_part };

size_t ohb_hel_part(int part, uint32_t *address) {
    if (part < 0 || part >= PARTS) return 0;
    *address = k_part[part].at;
    return k_part[part].size;
}
size_t ohb_hel_at(uint32_t address, size_t size) {
    size_t from = OHB_HEL_HEAD;
    for (int i = 0; i < PARTS; from += k_part[i++].size)
        if (address >= k_part[i].at && address + size <= k_part[i].at + k_part[i].size) return from + (address - k_part[i].at);
    return 0;
}
int ohb_hel_read(OhbHel *out, const uint8_t head[OHB_HEL_HEAD]) {
    const char *const name = (const char *)head;         /* the pilot's, his callsign's, the campaign's and the voice's */
    memset(out, 0, sizeof *out);
    if (!memchr(name, 0, 20) || !memchr(name + 20, 0, 20) || memcmp(name + 40, "hellbender", 11) || !memchr(name + 60, 0, 40)) return 0;
    strcpy(out->pilot, name), strcpy(out->callsign, name + 20), strcpy(out->voice, name + 60);
    memcpy(&out->mission, head + 100, 4), memcpy(&out->place, head + 104, 4), memcpy(&out->part, head + 108, 4);
    return out->mission >= 0 && out->mission < 23;
}
