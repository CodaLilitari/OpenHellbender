/*
 * pad.c - the game's joystick, made of what the player has: a gamepad (SDL3)
 * and the mouse, through the game's own joystick code (win32hle's
 * hle_joy_set_provider answers joyGetPos and joyGetPosEx with one stick). The
 * 32-bit Windows host's src/runtime/pad.c does the same with XInput and
 * Windows' pointer.
 *
 * [Control] joystickActive, which main.c answers with JOYSTICK while there is
 * a stick, is the kind of controls the game flies by (its settings read the
 * names in this order):
 *
 *   0 Keyboard
 *   1 Gamepad       the stick presses the four arrow keys, on or off: nothing
 *                   up to half way, then the whole turn (0x40E861)
 *   2 Joystick      the turn is as far as the stick is (0x463E01)
 *   3 Joystick with Throttle    and the third axis is the speed (0x46439F)
 *   4 Microsoft SideWinder 3D Pro
 *
 * With JOYSTICK the arrow keys go on working beside the stick, with their own
 * way of growing (the whole turn after half a second, gone in a quarter,
 * 0x464A9B). So the stick is the sum, held to -1..1, of:
 *
 *   the pad      left stick pitch and yaw
 *   the mouse    in flight only: while the game reads the stick and the
 *                window has the focus, the pointer is held in the picture and
 *                steers (up is nose up, unless inverted)
 *
 * Their buttons do what a key does: each holds down the key that the game has
 * for one of its controls, as the game's own joystick buttons do (0x425BD0;
 * controls_hold below). So any button can do any of the 51 things, where the
 * game knew eight buttons, and what its settings give those (buttonFunction0
 * to 7) no longer matters here.
 *
 *   the pad      [pad] in hellbender-recomp.ini, or the menus' Keys page;
 *                k_pad_usual until then. The right stick rolls. Start is the
 *                pause. Out of flight A or Y is Enter (Begin Mission, past
 *                the briefings), B or Start Esc
 *   the mouse    left fires, right is the next weapon, the wheel moves the
 *                throttle, a while a notch
 *
 * The mouse steers two ways ([hellbender] mouse_look in hellbender-recomp.ini,
 * the settings' Controls page). By default the ship turns toward the pointer, a cross:
 * at the crosshair it flies straight, and the farther the pointer is from it
 * the faster it turns, at full rate 30% of the picture's height away; the
 * middle button puts it back on the crosshair. With mouse_look the pointer is
 * hidden and the ship turns as the mouse moves, faster the faster it moves
 * (full rate at half the picture's height a second), and stops when it stops.
 * [hellbender] mouse_speed is percent of those (200 is twice as quick).
 *
 *   --no-pad, --no-mouse
 *   --fake-pad S MS BUTTONS LX LY RX RY LT RT    from S seconds for MS
 *     milliseconds, in place of a controller; BUTTONS in XInput's bits
 *   --fake-mouse S MS VX VY BUTTONS    the mouse moves VX, VY pixels a second
 *     (down is +y) in a 640x480 window with BUTTONS held (1 left, 2 right,
 *     4 middle); it stays where it went, and no real mouse is used
 *
 * Headless runs and replays leave the real mouse alone, so a script's flight
 * is its own. An agent's stick (--agent, agent.c) is there unless --no-pad.
 */
#define _GNU_SOURCE
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <SDL3/SDL.h>

#include "win32hle.h"
#include "controls.h"
#include "pad.h"
#include "replay.h"
#include "agent.h"

/* XInput button bits (exact parity with pcrecomp/runtime/present/present.h) */
enum {
    HB_PAD_UP     = 0x0001u,
    HB_PAD_DOWN   = 0x0002u,
    HB_PAD_LEFT   = 0x0004u,
    HB_PAD_RIGHT  = 0x0008u,
    HB_PAD_START  = 0x0010u,
    HB_PAD_BACK   = 0x0020u,
    HB_PAD_LSTICK = 0x0040u,
    HB_PAD_RSTICK = 0x0080u,
    HB_PAD_LB     = 0x0100u,
    HB_PAD_RB     = 0x0200u,
    HB_PAD_A      = 0x1000u,
    HB_PAD_B      = 0x2000u,
    HB_PAD_X      = 0x4000u,
    HB_PAD_Y      = 0x8000u
};

#define VK_RETURN_HLE 0x0Du
#define VK_ESCAPE_HLE 0x1Bu

typedef struct {
    float    lx, ly, rx, ry, lt, rt;
    uint32_t buttons;
} hb_pad_state_t;

static struct {
    uint32_t       at, ms;
    hb_pad_state_t p;
} g_script[64];
static int                g_nscript;
static int                g_pad_on = 1;
static int                g_pad_cli_disabled;
static int                g_headless;
static uint32_t           g_t0;
static SDL_Gamepad       *g_gc;
static int                g_sdl_tried;
static int                g_was_key[3];

/* ---- what the buttons do ---- */
int8_t g_pad_does[PAD_BUTTONS];                          /* main.c gives it the settings' */
int g_pad_invert;
static const uint32_t k_pad_bit[PAD_BUTTONS + 1] = {     /* 0: a trigger, not one of XInput's buttons */
    HB_PAD_A, HB_PAD_B, HB_PAD_X, HB_PAD_Y, HB_PAD_LB, HB_PAD_RB, 0, 0, HB_PAD_LSTICK, HB_PAD_RSTICK,
    HB_PAD_UP, HB_PAD_DOWN, HB_PAD_LEFT, HB_PAD_RIGHT, HB_PAD_BACK, HB_PAD_START
};
static uint32_t held_all(const hb_pad_state_t *p) {      /* 1 << PAD_... */
    uint32_t h = (p->lt > 0.5f ? 1u << PAD_LT : 0) | (p->rt > 0.5f ? 1u << PAD_RT : 0);
    for (int b = 0; b <= PAD_BUTTONS; b++) if (p->buttons & k_pad_bit[b]) h |= 1u << b;
    return h;
}
/* The same for the game: a button that was held as a menu closed is not its,
 * till it has been let go. */
static uint32_t g_not_yet;
static uint32_t held(const hb_pad_state_t *p) {
    uint32_t h = held_all(p);
    g_not_yet &= h;
    return h & ~g_not_yet;
}
#define HAS(buttons, b) ((buttons) >> (b) & 1u)
/* The controls held down, a bit each: the game's flag for the key of each is
 * set and cleared as its own joystick buttons do it, once when it changes. */
static uint64_t g_controls;
static void controls_hold(uint64_t want) {
    uint64_t changed = want ^ g_controls;
    g_controls = want;
    for (uint32_t i = 0; changed; i++, changed >>= 1)
        if (changed & 1) MEM8(0x005B36C0u + (MEM32(0x00512758u + 4u * i) & 0x7Fu)) = (uint8_t)(want >> i & 1);
}
#define CONTROL(c) ((uint64_t)1 << (c))

int g_mouse_on = 1, g_mouse_look, g_mouse_invert, g_mouse_speed = 100;
static struct { uint32_t at, ms; float vx, vy; int buttons; } g_mscript[32];
static int g_nmscript, g_mouse_cli_disabled;

int pad_arg(int argc, char **argv, int *i) {
    if (!strcmp(argv[*i], "--no-pad")) {
        g_pad_on = 0;
        g_pad_cli_disabled = 1;
        return 1;
    }
    char **a = argv + *i + 1;
    if (!strcmp(argv[*i], "--no-mouse")) {
        g_mouse_on = 0;
        g_mouse_cli_disabled = 1;
        return 1;
    }
    if (!strcmp(argv[*i], "--fake-mouse") && *i + 5 < argc && g_nmscript < 32) {
        g_mscript[g_nmscript].at = (uint32_t)(atof(a[0]) * 1000.0);
        g_mscript[g_nmscript].ms = (uint32_t)strtoul(a[1], NULL, 0);
        g_mscript[g_nmscript].vx = (float)atof(a[2]);
        g_mscript[g_nmscript].vy = (float)atof(a[3]);
        g_mscript[g_nmscript].buttons = (int)strtoul(a[4], NULL, 0);
        g_nmscript++;
        *i += 5;
        return 1;
    }
    if (strcmp(argv[*i], "--fake-pad") || *i + 9 >= argc || g_nscript >= 64) return 0;
    hb_pad_state_t *p = &g_script[g_nscript].p;
    g_script[g_nscript].at = (uint32_t)(atof(a[0]) * 1000.0);
    g_script[g_nscript].ms = (uint32_t)strtoul(a[1], NULL, 0);
    p->buttons = (uint32_t)strtoul(a[2], NULL, 0);
    p->lx = (float)atof(a[3]);
    p->ly = (float)atof(a[4]);
    p->rx = (float)atof(a[5]);
    p->ry = (float)atof(a[6]);
    p->lt = (float)atof(a[7]);
    p->rt = (float)atof(a[8]);
    g_nscript++;
    *i += 9;
    return 1;
}

int pad_cli_disabled(void)   { return g_pad_cli_disabled; }
int pad_mouse_disabled(void) { return g_mouse_cli_disabled; }
int pad_enabled(void)        { return g_pad_on; }

void pad_set_enabled(int on) {
    g_pad_on = on != 0;
    if (!g_pad_on) {
        /* Release any synthetic keys currently held so none stick. */
        static const uint32_t vk[2]   = { VK_RETURN_HLE, VK_ESCAPE_HLE };
        static const uint32_t scan[2] = { 0x1Cu, 0x01u };
        for (int k = 0; k < 2; k++) {
            if (g_was_key[k]) {
                hle_input_key(0, vk[k], scan[k]);
                g_was_key[k] = 0;
            }
        }
    }
}

static int pad_ensure_sdl(void) {
    if (g_headless || !g_pad_on) return 0;
    if (!g_sdl_tried) {
        g_sdl_tried = 1;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            fprintf(stderr, "[pad] SDL_INIT_GAMEPAD failed: %s\n", SDL_GetError());
            return 0;
        }
    }
    SDL_UpdateGamepads();
    if (g_gc && !SDL_GamepadConnected(g_gc)) {
        fprintf(stderr, "[pad] controller disconnected\n");
        SDL_CloseGamepad(g_gc);
        g_gc = NULL;
    }
    if (!g_gc && SDL_HasGamepad()) {
        int n = 0;
        SDL_JoystickID *ids = SDL_GetGamepads(&n);
        for (int i = 0; i < n && !g_gc; i++) g_gc = SDL_OpenGamepad(ids[i]);
        SDL_free(ids);
        if (g_gc) {
            const char *name = SDL_GetGamepadName(g_gc);
            fprintf(stderr, "[pad] controller connected: %s\n", name ? name : "SDL gamepad");
        }
    }
    return g_gc != NULL;
}

static float apply_deadzone(float v, float dz) {
    if (fabsf(v) < dz) return 0.0f;
    float sign = v < 0.0f ? -1.0f : 1.0f;
    float mag = (fabsf(v) - dz) / (1.0f - dz);
    if (mag > 1.0f) mag = 1.0f;
    return sign * mag;
}

/* Read current pad state. Returns 1 if a pad (scripted or hardware) is active. */
static int pad_read(hb_pad_state_t *out) {
    memset(out, 0, sizeof *out);
    if (!g_pad_on) return 0;
    if (g_nscript > 0) {
        uint32_t t = hle_ticks_ms() - g_t0;
        for (int i = 0; i < g_nscript; i++) {
            if (t >= g_script[i].at && t < g_script[i].at + g_script[i].ms) {
                *out = g_script[i].p;
                break;
            }
        }
        return 1;
    }
    if (!pad_ensure_sdl()) return 0;
    SDL_Window *win = hle_screen_sdl_window();
    if (win && !(SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS))
        return 1; /* present, but neutral while unfocused */

    out->lx = apply_deadzone(SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f, 0.16f);
    out->ly = apply_deadzone(SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f, 0.16f);
    out->rx = apply_deadzone(SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_RIGHTX) / 32767.0f, 0.16f);
    out->ry = apply_deadzone(SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_RIGHTY) / 32767.0f, 0.16f);
    out->lt = SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) / 32767.0f;
    out->rt = SDL_GetGamepadAxis(g_gc, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / 32767.0f;
    if (out->lt < 0.0f) out->lt = 0.0f;
    if (out->rt < 0.0f) out->rt = 0.0f;

    static const struct { SDL_GamepadButton b; uint32_t bit; } map[] = {
        { SDL_GAMEPAD_BUTTON_DPAD_UP,        HB_PAD_UP },
        { SDL_GAMEPAD_BUTTON_DPAD_DOWN,      HB_PAD_DOWN },
        { SDL_GAMEPAD_BUTTON_DPAD_LEFT,      HB_PAD_LEFT },
        { SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     HB_PAD_RIGHT },
        { SDL_GAMEPAD_BUTTON_START,          HB_PAD_START },
        { SDL_GAMEPAD_BUTTON_BACK,           HB_PAD_BACK },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK,     HB_PAD_LSTICK },
        { SDL_GAMEPAD_BUTTON_RIGHT_STICK,    HB_PAD_RSTICK },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  HB_PAD_LB },
        { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, HB_PAD_RB },
        { SDL_GAMEPAD_BUTTON_SOUTH,          HB_PAD_A },      /* by place: A on an Xbox pad, B on a Switch's */
        { SDL_GAMEPAD_BUTTON_EAST,           HB_PAD_B },
        { SDL_GAMEPAD_BUTTON_WEST,           HB_PAD_X },
        { SDL_GAMEPAD_BUTTON_NORTH,          HB_PAD_Y },
    };
    for (unsigned k = 0; k < sizeof map / sizeof *map; k++)
        if (SDL_GetGamepadButton(g_gc, map[k].b)) out->buttons |= map[k].bit;
    return 1;
}

/* ---- the mouse --------------------------------------------------------------- */

static int      g_taken;                             /* the pointer is the stick's */
static uint32_t g_read_at;                           /* the game's last look at the stick */
static uint32_t g_mouse_at;
static float    g_mx, g_my;                          /* the mouse's part, screen y down */
static float    g_fx, g_fy;                          /* --fake-mouse's pointer, from the crosshair */
static int      g_raw[2], g_wheel, g_wheel_dir;      /* the runtime's counts of movement and wheel, as last seen */
static uint32_t g_wheel_until;
static struct { uint8_t state; uint32_t until; } g_button[3];   /* left, right, middle, as last seen */
static SDL_Cursor *g_cross, *g_cursor_before;

static int mouse_flies(void) { return g_mouse_on && !g_headless && !replay_on(); }

int pad_mouse_taken(void) { return g_taken; }
int pad_read_lately(void) { return g_read_at && hle_ticks_ms() - g_read_at <= 250; }

/* The pointer as a cross, for as long as it is the stick's. Asked at every
 * look: the screen sets the game's own again after a menu (screen.c). */
static void cross(int on) {
    SDL_Cursor *now = SDL_GetCursor();
    if (on && !g_cross) g_cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    if (!g_cross || on == (now == g_cross)) return;
    if (on) g_cursor_before = now;
    SDL_SetCursor(on ? g_cross : g_cursor_before ? g_cursor_before : SDL_GetDefaultCursor());
}

/* Let the pointer go: a dialog, a menu, the pause, another window. */
void pad_mouse_free(void) {
    g_mx = g_my = 0;
    if (!g_taken) return;
    g_taken = 0;
    if (hle_input_relative_hook) hle_input_relative_hook(0);
    hle_screen_confine(0);
    cross(0);
}

static void to_crosshair(int w, int h) {
    int x, y;
    host_crosshair(w, h, &x, &y);
    hle_input_cursor(x, y);
    if (hle_cursor_hook) hle_cursor_hook(x, y);
}

/* A button of the mouse: held, or pressed since the last look. A quick click
 * can begin and end between two, so it counts for 50 ms. */
static int button(int b, uint32_t now) {
    uint8_t s = hle_input_vk(b == 2 ? 4u : 1u + (uint32_t)b);   /* bit 7 down, bit 0 turned over by each press */
    if ((s ^ g_button[b].state) & 1) g_button[b].until = now + 50;
    g_button[b].state = s;
    return (s & 0x80) || (int32_t)(g_button[b].until - now) > 0;
}

static void mouse_take(uint32_t now, int w, int h) {
    if (!g_taken) fprintf(stderr, "[mouse] the stick's, in flight (at %u ms)\n", now - g_t0);
    g_taken = 1;
    hle_screen_confine(1);
    if (hle_input_relative_hook) hle_input_relative_hook(g_mouse_look);
    to_crosshair(w, h);
    cross(!g_mouse_look);
    hle_input_raw(&g_raw[0], &g_raw[1]);
    g_wheel = hle_input_wheel_total();
    g_wheel_until = now;
    for (int b = 0; b < 3; b++) (void)button(b, now), g_button[b].until = now;   /* clicks before this are not the stick's */
    g_mx = g_my = 0;
}

/* The pointer's place, from the crosshair, as the stick: full at `full`,
 * nothing inside `dead` (a circle). */
static void toward(float dx, float dy, float dead, float full, float *x, float *y) {
    float r = sqrtf(dx * dx + dy * dy);
    if (r <= dead) { *x = *y = 0; return; }
    float k = (r - dead) / (full - dead) / r;
    *x = dx * k, *y = dy * k;
    *x = *x < -1 ? -1 : *x > 1 ? 1 : *x;
    *y = *y < -1 ? -1 : *y > 1 ? 1 : *y;
}

/* The mouse's part of the stick, at the game's look: x right, y nose up. */
static void mouse_now(uint32_t now, uint32_t last_read, float *x, float *y, uint64_t *controls) {
    float dt = (float)(now - g_mouse_at) / 1000.0f, height = 480.0f, dx = 0, dy = 0;
    int held = 0;
    *x = *y = 0;
    g_mouse_at = now;
    if (g_nmscript) {                                    /* --fake-mouse */
        uint32_t t = now - g_t0;
        float vx = 0, vy = 0;
        for (int i = 0; i < g_nmscript; i++)
            if (t >= g_mscript[i].at && t < g_mscript[i].at + g_mscript[i].ms) {
                vx = g_mscript[i].vx, vy = g_mscript[i].vy, held = g_mscript[i].buttons;
                break;
            }
        if (dt > 0.1f) dt = 0.1f;
        dx = vx * dt, dy = vy * dt;
        g_fx += dx, g_fy += dy;                          /* held in the window */
        g_fx = g_fx < -320 ? -320 : g_fx > 320 ? 320 : g_fx;
        g_fy = g_fy < -240 ? -240 : g_fy > 240 ? 240 : g_fy;
        if (held & 4) g_fx = g_fy = 0;
        if (!g_mouse_look) dx = g_fx, dy = g_fy;
    } else {
        SDL_Window *win = hle_screen_sdl_window();
        int w, h;
        if (!mouse_flies() || !win || !(SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) ||
            hle_screen_menu_open() || host_menu_open() || hle_ui_paint_has_dialog()) {
            pad_mouse_free();
            return;
        }
        host_picture_size(&w, &h);
        height = (float)h;
        static int was[4];                               /* the window: full screen moves it under the pointer */
        static uint32_t settled;
        int is[4];
        SDL_GetWindowPosition(win, &is[0], &is[1]), SDL_GetWindowSize(win, &is[2], &is[3]);
        if (memcmp(was, is, sizeof is)) memcpy(was, is, sizeof is), settled = now + 200;
        if (!g_taken || (int32_t)(settled - now) > 0 || now - last_read > 250) { mouse_take(now, w, h); return; }   /* now, on the crosshair */
        cross(!g_mouse_look);
        for (int b = 0; b < 3; b++) if (button(b, now)) held |= 1 << b;
        if (g_mouse_look) {
            int raw[2];
            hle_input_raw(&raw[0], &raw[1]);
            dx = (float)(raw[0] - g_raw[0]), dy = (float)(raw[1] - g_raw[1]);
            g_raw[0] = raw[0], g_raw[1] = raw[1];
        } else {
            int px, py, cx, cy;
            if (held & 4) to_crosshair(w, h);            /* the middle button: straight on */
            hle_input_position(&px, &py);
            host_crosshair(w, h, &cx, &cy);
            dx = (float)(px - cx), dy = (float)(py - cy);
        }
        dx *= host_pixel_width();
        int notches = (hle_input_wheel_total() - g_wheel) / 120, dir = notches > 0 ? 1 : -1;
        if (notches) {                                   /* the throttle button, a while a notch */
            uint32_t from = dir == g_wheel_dir && (int32_t)(g_wheel_until - now) > 0 ? g_wheel_until : now;
            g_wheel += notches * 120, g_wheel_dir = dir;
            g_wheel_until = from + 150u * (uint32_t)abs(notches);
            if ((int32_t)(g_wheel_until - now) > 600) g_wheel_until = now + 600;
        }
        if ((int32_t)(g_wheel_until - now) > 0) *controls |= CONTROL(g_wheel_dir > 0 ? OHB_FASTER : OHB_SLOWER);
    }
    if (height < 120) height = 120;
    if (!g_mouse_look) {                                 /* toward the pointer */
        float full = height * 0.30f * 100.0f / (float)g_mouse_speed, dead = height * 0.04f;
        if (full < dead * 2) full = dead * 2;
        toward(dx, dy, dead, full, &g_mx, &g_my);
    } else {                                             /* as it moves */
        float full = height * 0.5f * 100.0f / (float)g_mouse_speed;
        if (dt < 0.005f) dt = 0.005f;
        if (dt > 0.1f) dt = 0.1f;
        float a = 1.0f - expf(-dt / 0.08f);
        g_mx += (dx / dt / full - g_mx) * a;
        g_my += (dy / dt / full - g_my) * a;
    }
    *x = g_mx;
    *y = g_mouse_invert ? g_my : -g_my;
    if (held & 1) *controls |= CONTROL(OHB_FIRE);
    if (held & 2) *controls |= CONTROL(OHB_NEXT_WEAPON);
}

/* ---- the stick --------------------------------------------------------------- */

static uint32_t axis_u16(float v) {
    if (v < -1.0f) v = -1.0f;
    if (v >  1.0f) v =  1.0f;
    int r = 32767 + (int)(v * 32767.0f);
    return (uint32_t)(r < 0 ? 0 : r > 65535 ? 65535 : r);
}

/* The stick is the game's whenever the mouse flies (decided at the game's
 * first question: it reads joystickActive once) or a pad is there. */
static int g_decided = -1;
void pad_ask_again(void) { g_decided = -1; }
int pad_active(void) {
    if (g_decided < 0) g_decided = g_nmscript > 0 || mouse_flies();
    if (g_decided) return 1;
    if (!g_pad_on) return 0;
    if (g_nscript > 0) return 1;
    if (agent_active()) return 1;
    return pad_ensure_sdl();
}

static int joy_present_cb(int id) {
    return id == 0 && pad_active();
}

static int joy_poll_cb(int id, hle_joy_state_t *out) {
    hb_pad_state_t p;
    float x = 0, y = 0, mx, my;
    uint32_t b = 0, now = hle_ticks_ms(), last = g_read_at;
    uint64_t controls = 0;
    if (id != 0 || !out || !pad_active()) return 0;
    g_read_at = now;
    if (!host_menu_open() && pad_read(&p)) {
        uint32_t buttons = held(&p);
        x += p.lx, y += g_pad_invert ? -p.ly : p.ly;
        for (int k = 0; k < PAD_BUTTONS; k++)
            if (g_pad_does[k] >= 0 && HAS(buttons, k)) controls |= CONTROL(g_pad_does[k]);
        if (p.rx < -0.5f) controls |= CONTROL(OHB_ROLL_LEFT);
        if (p.rx >  0.5f) controls |= CONTROL(OHB_ROLL_RIGHT);
    }
    mouse_now(now, last, &mx, &my, &controls);
    x += mx, y += my;
    controls_hold(controls);
    uint32_t held;                                       /* an agent's: the game's own joystick buttons */
    if (agent_stick(&mx, &my, &held)) x += mx, y += my, b |= held;
    if (g_nscript || g_nmscript) {     /* a scripted run's every change, in the log */
        static float said_x, said_y;
        static uint64_t said;
        if (fabsf(x - said_x) > 0.25f || fabsf(y - said_y) > 0.25f || controls != said) {
            fprintf(stderr, "[stick] x %+.2f y %+.2f at %u ms:", x, y, now - g_t0);
            for (int i = 0; i < OHB_CONTROLS; i++) if (controls & CONTROL(i)) fprintf(stderr, " %s", ohb_controls[i].name);
            fputc('\n', stderr);
            said_x = x, said_y = y, said = controls;
        }
    }
    out->x = axis_u16(x);
    out->y = axis_u16(y);
    out->z = 32767u;
    out->r = 32767u;
    out->u = 32767u;
    out->v = 32767u;
    out->pov = 0xFFFFu;
    out->buttons = b;
    return 1;
}

void pad_init(uint32_t t0, int headless) {
    g_t0 = g_mouse_at = t0;
    g_headless = headless;
    if (!g_headless && g_pad_on && g_nscript == 0)
        pad_ensure_sdl();
    hle_joy_set_provider(joy_present_cb, joy_poll_cb);
    if (g_nscript > 0)
        fprintf(stderr, "[pad] scripted --fake-pad active (%d segment(s))\n", g_nscript);
}

void pad_poll(void) {
    static const uint32_t vk[2]   = { VK_RETURN_HLE, VK_ESCAPE_HLE };
    static const uint32_t scan[2] = { 0x1Cu, 0x01u };
    hb_pad_state_t p;
    int now[2] = { 0, 0 }, start = 0, flying = g_read_at && hle_ticks_ms() - g_read_at <= 250;
    if (g_taken && !flying) pad_mouse_free();            /* the game stopped reading the stick */
    if (g_controls && !flying) controls_hold(0);
    if (!host_menu_open() && pad_read(&p)) {
        uint32_t buttons = held(&p);
        start = (int)HAS(buttons, PAD_START);
        if (!flying) now[0] = HAS(buttons, PAD_A) || HAS(buttons, PAD_Y), now[1] = (int)HAS(buttons, PAD_B);
        if (start && !g_was_key[2] && host_pause()) start = 2;           /* the menu has it, till it is let go */
        if (start && g_was_key[2] == 2) start = 2;
        now[1] |= start == 1;
    }
    g_was_key[2] = start;
    for (int k = 0; k < 2; k++) {
        if (now[k] != g_was_key[k]) {
            hle_input_key(now[k], vk[k], scan[k]);
            g_was_key[k] = now[k];
        }
    }
}

int pad_look(uint32_t *buttons, float *x, float *y) {
    hb_pad_state_t p;
    *buttons = 0, *x = *y = 0;
    if (!pad_read(&p)) return 0;
    *buttons = g_not_yet = held_all(&p);
    *x = p.lx, *y = -p.ly;
    return 1;
}
int pad_kind(void) {
    switch (g_gc ? SDL_GetGamepadType(g_gc) : SDL_GAMEPAD_TYPE_STANDARD) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return PAD_PLAYSTATION;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return PAD_SWITCH;
    default: return PAD_XBOX;
    }
}
const char *pad_button_name(int b) {
    static const char *const names[3][PAD_BUTTONS] = {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Left stick", "Right stick", "Pad up", "Pad down", "Pad left", "Pad right", "Back" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Pad up", "Pad down", "Pad left", "Pad right", "Share" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "Left stick", "Right stick", "Pad up", "Pad down", "Pad left", "Pad right", "Minus" }
    };
    return b >= 0 && b < PAD_BUTTONS ? names[pad_kind()][b] : "";
}

void pad_shutdown(void) {
    pad_mouse_free();
    if (g_gc) {
        SDL_CloseGamepad(g_gc);
        g_gc = NULL;
    }
}
