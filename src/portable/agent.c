/*
 * agent.c - the game played from another program (docs/agent.md): the program
 * that started this one gives it the controls a step at a time, and reads its
 * state and its pictures while it waits.
 *
 * --agent takes this program's own standard input and output for the talk, so
 * there is no port or name to find: only the process that started this one
 * holds the other ends. When they close, the game ends. It goes with --run
 * --headless --replay: on the replay clock the game stands still between two
 * steps, for as long as the agent thinks, and the same steps give the same
 * game to the bit.
 *
 * Little-endian messages (tools/ohb_agent.py is the other end):
 *
 *   to the game     u32 what, u32 size, size bytes
 *   from the game   u32 refused, u32 size, size bytes (refused: they say why)
 *
 *   STEP      ms, frames       go on until either has passed (frames 0: ms alone)
 *             turn, pitch      the stick, -32767..32767: right, nose up
 *             buttons          its buttons, as joyGetPosEx's
 *             click, x, y      1 left, 2 right: pressed there for 100 ms
 *             keys, letters    how many follow:
 *               u32 keys[]     a virtual key, or'ed with ms << 16 for how long
 *                              it is held (0: until a step without it)
 *               char text[]    typed, a letter each 0.3 s
 *             is answered with the state, once the game waits again
 *   PICTURE   agent_picture_t  answered by main.c
 *   READ      {address, size}[]   the game's own data and heap, as they are
 *   SPANS                      how many textured rows were drawn by the port's
 *                              code, and by the lifted (docs/spans.md)
 *
 * The state is six u64: 2 (this protocol), virtual microseconds, frames, the
 * hash of the picture, the hash of the game's data (docs/traces.md), and 1 if
 * the game reads its stick (it is in flight; --no-pad gives it none) or'ed
 * with 2 if a dialog is open and 4 if the picture has the menu bar. The first is sent
 * unasked, where the game first waits.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifdef _WIN32
#include <io.h>
#endif

#include "win32hle.h"
#include "agent.h"
#include "pad.h"
#include "replay.h"

#ifndef WM_MOUSEMOVE
#define WM_MOUSEMOVE   0x0200u
#define WM_LBUTTONDOWN 0x0201u
#define WM_LBUTTONUP   0x0202u
#define WM_RBUTTONDOWN 0x0204u
#define WM_RBUTTONUP   0x0205u
#endif

enum { STEP = 1, PICTURE, READ, SPANS };
enum { VERSION = 2, MAX_MESSAGE = 1 << 16, MAX_READ = 1 << 24 };
#define DATA_LO 0x004EB000u           /* HELLBEND.EXE's constants (.rdata) ... */
#define DATA_HI 0x00878360u           /* ... to the end of its .bss */
#define CLICK_US    100000u
#define LETTER_US   300000u           /* as --type types (replay.c) */
#define LETTER_DOWN 120000u

static int g_in = -1, g_out = -1;
static uint64_t g_until_us, g_until_frame;
static uint64_t g_spans[2];                        /* the port's, the lifted (its fallbacks too) */
static uint8_t  g_down[256];                       /* the keys this agent holds */
static uint64_t g_up_at[256];                      /* and when each goes up, 0 for at a step without it */
static float    g_x, g_y;
static uint32_t g_buttons;
static struct { uint32_t button; int x, y; uint64_t until; } g_click;
static struct { char text[256]; unsigned done; uint64_t from; } g_type;   /* done: twice the letters, and one while one is down */

typedef struct {
    uint32_t ms, frames;
    int32_t  turn, pitch;
    uint32_t buttons, click;
    int32_t  x, y;
    uint32_t keys, letters;
} step_t;

int agent_open(void) {
    if (g_in >= 0) return 1;
    if (isatty(0) || isatty(1)) return 0;
    g_in = dup(0), g_out = dup(1);
    if (g_in < 0 || g_out < 0) return 0;
#ifdef _WIN32
    _setmode(g_in, _O_BINARY), _setmode(g_out, _O_BINARY);
    int nothing = open("NUL", O_RDWR);
#else
    int nothing = open("/dev/null", O_RDWR);
#endif
    dup2(nothing, 0);
    if (dup2(2, 1) < 0) dup2(nothing, 1);          /* what the program prints goes to the log, if it has one */
    close(nothing);
    return 1;
}
int  agent_active(void) { return g_in >= 0; }
void agent_record_span(int lifted) { if (g_in >= 0) g_spans[lifted != 0]++; }
int  agent_stick(float *x, float *y, uint32_t *buttons) {
    *x = g_x, *y = g_y, *buttons = g_buttons;
    return g_in >= 0;
}

int agent_write(const void *data, unsigned size) {
    const uint8_t *p = data;
    while (size) {
        ssize_t n = write(g_out, p, size > 1u << 20 ? 1u << 20 : size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        p += n, size -= (unsigned)n;
    }
    return 1;
}
void agent_send(uint32_t refused, uint32_t size) {
    uint32_t head[2] = { refused, size };
    agent_write(head, sizeof head);
}
static void refuse(const char *why) {
    fprintf(stderr, "[agent] refused: %s\n", why);
    agent_send(1, (uint32_t)strlen(why));
    agent_write(why, (unsigned)strlen(why));
}
/* 1; 0 when the channel closed before a byte of it; -1 in the middle. */
static int receive(void *to, unsigned size) {
    unsigned done = 0;
    while (done < size) {
        ssize_t n = read(g_in, (uint8_t *)to + done, size - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return done ? -1 : 0;
        done += (unsigned)n;
    }
    return 1;
}

static int readable(uint32_t va, uint32_t n) {
    return (va >= DATA_LO && va <= DATA_HI && n <= DATA_HI - va) || replay_heap_holds(va, n);
}
static void read_memory(const uint32_t *ask, unsigned n) {
    uint32_t total = 0;
    for (unsigned i = 0; i < n; i++) {
        if (ask[2 * i + 1] > MAX_READ - total || !readable(ask[2 * i], ask[2 * i + 1])) {
            char why[80];
            snprintf(why, sizeof why, "not the game's: %u bytes at 0x%08X", ask[2 * i + 1], ask[2 * i]);
            refuse(why);
            return;
        }
        total += ask[2 * i + 1];
    }
    agent_send(0, total);
    for (unsigned i = 0; i < n; i++) if (ask[2 * i + 1]) agent_write(hle_ptr(ask[2 * i]), ask[2 * i + 1]);
}

static void mouse(uint32_t message) {
    mach_enter();
    hle_input_mouse(message, g_click.x, g_click.y);
    mach_leave();
}
static void click_over(void) {
    if (g_click.button) mouse(g_click.button == 2 ? WM_RBUTTONUP : WM_LBUTTONUP);
    g_click.button = 0;
}
/* What ends or goes on inside a step: keys held for a time, a click, text. */
static void go_on(uint64_t us, void (*key)(uint32_t, int)) {
    for (unsigned vk = 0; vk < 256; vk++)
        if (g_down[vk] && g_up_at[vk] && us >= g_up_at[vk]) key(vk, 0), g_down[vk] = 0;
    if (us >= g_click.until) click_over();
    while (g_type.text[g_type.done / 2]) {
        if (us < g_type.from + g_type.done / 2 * (uint64_t)LETTER_US + (g_type.done & 1) * (uint64_t)LETTER_DOWN) return;
        key((uint8_t)g_type.text[g_type.done / 2], !(g_type.done & 1));
        g_type.done++;
    }
    g_type.text[0] = 0, g_type.done = 0;
}

static const char *step(const uint8_t *message, uint32_t size, uint64_t us, uint64_t frames, void (*key)(uint32_t, int)) {
    step_t s;
    uint32_t keys[64];
    uint8_t want[256] = { 0 };
    if (size < sizeof s) return "a step is ten words, then its keys and letters";
    memcpy(&s, message, sizeof s);
    if (s.keys > 64 || s.letters >= sizeof g_type.text || size != sizeof s + 4u * s.keys + s.letters)
        return "a step's keys or letters do not add up";
    if (!s.ms || s.ms > 60000 || s.frames > 3600) return "a step is 1 to 60000 ms, and at most 3600 frames";
    if (s.click > 2) return "no such mouse button";
    if (s.letters && g_type.text[0]) return "the last text is still being typed";
    memcpy(keys, message + sizeof s, 4u * s.keys);
    for (unsigned i = 0; i < s.keys; i++) {
        if (!(keys[i] & 0xFFu) || (keys[i] & 0xFF00u)) return "no such key";
        want[keys[i] & 0xFFu] = 1;
    }
    click_over();                                  /* a click ends with its step, whatever is left of it; so does a tap */
    for (unsigned vk = 0; vk < 256; vk++) if (g_down[vk] && !want[vk]) key(vk, 0), g_down[vk] = 0;
    for (unsigned i = 0; i < s.keys; i++) {
        uint32_t vk = keys[i] & 0xFFu, ms = keys[i] >> 16;
        if (g_down[vk] && ms) key(vk, 0), g_down[vk] = 0;                 /* pressed anew */
        if (!g_down[vk]) key(vk, 1), g_down[vk] = 1;                      /* held on: no second press */
        g_up_at[vk] = ms ? us + ms * 1000ull : 0;
    }
    g_x = (float)s.turn / 32767.0f, g_y = (float)s.pitch / 32767.0f, g_buttons = s.buttons;
    if (s.click) {
        int bar;
        agent_menu_bar(&bar);                      /* in the picture, it is the top */
        g_click.button = s.click, g_click.until = us + CLICK_US;
        g_click.x = s.x, g_click.y = s.y - bar;
        mouse(WM_MOUSEMOVE);
        mouse(s.click == 2 ? WM_RBUTTONDOWN : WM_LBUTTONDOWN);
    }
    if (s.letters) {
        memcpy(g_type.text, message + sizeof s + 4u * s.keys, s.letters);
        g_type.text[s.letters] = 0, g_type.done = 0, g_type.from = us;
    }
    g_until_us = us + s.ms * 1000ull;
    g_until_frame = s.frames ? frames + s.frames : 0;
    return NULL;
}

void agent_tick(uint64_t us, uint64_t frames, uint64_t (*picture_hash)(void),
                uint64_t (*data_hash)(void), void (*key)(uint32_t, int)) {
    static uint32_t message[MAX_MESSAGE / 4 + 1];
    go_on(us, key);
    if (us < g_until_us && (!g_until_frame || frames < g_until_frame)) return;
    int bar;
    agent_menu_bar(&bar);
    uint64_t state[6] = { VERSION, us, frames, picture_hash(), data_hash(),
                          (pad_read_lately() ? 1u : 0u) | (hle_ui_paint_has_dialog() ? 2u : 0u) |
                          (bar ? 4u : 0u) };
    agent_send(0, sizeof state);
    agent_write(state, sizeof state);
    for (;;) {
        uint32_t head[2];
        const char *why = NULL;
        int got = receive(head, sizeof head);
        if (got > 0 && head[1] > MAX_MESSAGE) got = -1;
        if (got > 0 && head[1] && receive(message, head[1]) <= 0) got = -1;
        if (got <= 0) {
            if (got) fprintf(stderr, "[agent] half a message\n");
            hle_exit(got < 0);
            return;
        }
        switch (head[0]) {
        case STEP:
            if (!(why = step((const uint8_t *)message, head[1], us, frames, key))) return;
            break;
        case PICTURE:
            why = head[1] == sizeof(agent_picture_t) ? agent_picture((const agent_picture_t *)message) : "a picture is six words";
            break;
        case READ:
            if (head[1] && !(head[1] & 7)) read_memory(message, head[1] / 8);
            else why = "a read is pairs of an address and a size";
            break;
        case SPANS:
            agent_send(0, sizeof g_spans);
            agent_write(g_spans, sizeof g_spans);
            break;
        default:
            why = "no such request";
        }
        if (why) refuse(why);
    }
}
