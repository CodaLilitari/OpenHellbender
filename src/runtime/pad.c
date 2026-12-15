/*
 * pad.c - the game's joystick, made of what the player has: an Xbox
 * controller, the mouse and the arrow keys, through the game's own joystick
 * code. WINMM's joyGetNumDevs / joyGetDevCapsA / joyGetPos, and the
 * joyGetPosEx the game looks up itself (GetProcAddress on winmm.dll: on a
 * Windows 11 PC with no joystick it read that in flight, never joyGetPos, and
 * the ship turned on its own) answer with one stick, so the game's analog
 * flight model and its own button bindings (HELLBEND.INI [Control], the same
 * as Fury3's) apply.
 *
 * Told it has a joystick ([Control] joystickActive, which host.c answers with
 * pad_active()), the game flies by the stick alone: its pitch and yaw keys
 * (the [Control] up/down/left/rightKey scan codes, the arrows) stop turning
 * the ship, while the throttle, roll, weapons and the rest stay keys. So the
 * stick is the sum, held to -1..1, of:
 *
 *   the arrows   full deflection while held: the keys' own turn, as before
 *   the pad      left stick pitch and yaw; A or RT fire (button 1), B next
 *                weapon (2), LB / RB throttle down / up (buttons 3 and 4);
 *                right stick roll (the rollLeftKey / rollRightKey keys),
 *                Y Enter (Begin Mission, past the briefings), Start Esc
 *   the mouse    in flight only: while the game reads the stick, its window
 *                in front and no menu open, the pointer is held in the window
 *                and steers (up is nose up, unless inverted); the left button
 *                fires (1), the right one is next weapon (2), the wheel moves
 *                the throttle (buttons 4 and 3, a while a notch)
 *
 * The pad is pcrecomp's present_pad_read (XInput, the first pad, only while
 * the window is in front), else a joystick Windows knows (WINMM), its buttons
 * as they are. With the pad and the mouse both off (F10, --no-pad,
 * --no-mouse) and no pad there, the game's joystick setting and Windows'
 * joystick are left as they are.
 *
 * The mouse steers two ways ([hellbender] mouse_look in hellbender-recomp.ini,
 * F10's Mouse menu). By default the ship turns toward the pointer, a cross:
 * at the crosshair it flies straight, and the farther the pointer is from it
 * the faster it turns, at full rate 30% of the window's height away; the
 * middle button puts it back on the crosshair. With mouse_look the pointer is
 * hidden and the ship turns as the mouse moves, faster the faster it moves
 * (full rate at half the window's height a second), and stops when it stops.
 * [hellbender] mouse_speed is percent of those (200 is twice as quick).
 *
 * --fake-pad S MS BUTTONS LX LY RX RY LT RT: the pad's state from S seconds
 * after start for MS milliseconds, in place of a controller (netlab has
 * none); buttons in XInput's bits. Given more than once.
 * --fake-mouse S MS VX VY BUTTONS: from S seconds for MS milliseconds the
 * mouse moves VX, VY pixels a second (screen down is +y) with BUTTONS held
 * (1 left, 2 right, 4 middle), in a 640x480 window; it stays where it went.
 * Given more than once; no real pointer is used then.
 */
#include "hellbender.h"
#include <math.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "native32.h"
#include "present/present.h"

int g_pad_on = 1;
int g_mouse_on = 1, g_mouse_invert, g_mouse_look, g_mouse_speed = 100;
static struct { DWORD at, ms; present_pad p; } g_script[64];
static int g_nscript;
static struct { DWORD at, ms; float vx, vy; int buttons; } g_mscript[32];
static int g_nmscript;
static DWORD g_t0;
static int g_headless;

int pad_arg(int argc, char** argv, int* i) {
    char** a = argv + *i + 1;
    if (!strcmp(argv[*i], "--no-pad")) { g_pad_on = 0; return 1; }
    if (!strcmp(argv[*i], "--no-mouse")) { g_mouse_on = 0; return 1; }
    if (!strcmp(argv[*i], "--fake-mouse") && *i + 5 < argc && g_nmscript < 32) {
        g_mscript[g_nmscript].at = (DWORD)(atof(a[0]) * 1000);
        g_mscript[g_nmscript].ms = strtoul(a[1], NULL, 0);
        g_mscript[g_nmscript].vx = (float)atof(a[2]), g_mscript[g_nmscript].vy = (float)atof(a[3]);
        g_mscript[g_nmscript].buttons = (int)strtoul(a[4], NULL, 0);
        g_nmscript++;
        *i += 5;
        return 1;
    }
    if (strcmp(argv[*i], "--fake-pad") || *i + 9 >= argc || g_nscript >= 64) return 0;
    present_pad* p = &g_script[g_nscript].p;
    g_script[g_nscript].at = (DWORD)(atof(a[0]) * 1000);
    g_script[g_nscript].ms = strtoul(a[1], NULL, 0);
    p->buttons = strtoul(a[2], NULL, 0);
    p->lx = (float)atof(a[3]), p->ly = (float)atof(a[4]), p->rx = (float)atof(a[5]), p->ry = (float)atof(a[6]);
    p->lt = (float)atof(a[7]), p->rt = (float)atof(a[8]);
    g_nscript++;
    *i += 9;
    return 1;
}

void pad_headless(int on) { g_headless = on; }

/* The pad now: the script's (--fake-pad), else the controller's. 0: none. */
static int pad_now(present_pad* p) {
    memset(p, 0, sizeof *p);
    if (!g_pad_on) return 0;
    if (g_nscript) {
        DWORD t = GetTickCount() - g_t0;
        for (int i = 0; i < g_nscript; i++)
            if (t >= g_script[i].at && t < g_script[i].at + g_script[i].ms) { *p = g_script[i].p; break; }
        return 1;
    }
    return present_pad_read(p);
}

/* A joystick Windows knows, when XInput has no pad: -1..1, its own buttons.
 * Asked once a second while there is none. 0: none. */
static int winmm_now(float* x, float* y, UINT* buttons) {
    static JOYCAPSA caps;
    static int have;
    static DWORD next;
    JOYINFO ji;
    if (!g_pad_on || g_nscript) return 0;
    if (!have) {
        if (GetTickCount() < next) return 0;
        next = GetTickCount() + 1000;
        if (joyGetNumDevs() == 0 || joyGetDevCapsA(0, &caps, sizeof caps) != JOYERR_NOERROR ||
            caps.wXmax <= caps.wXmin || caps.wYmax <= caps.wYmin)
            return 0;
        have = 1;
        if (joyGetPos(0, &ji) == JOYERR_NOERROR)
            printf("[stick] Windows' joystick 0: \"%s\", x %u..%u at %u, y %u..%u at %u, buttons %u\n", caps.szPname,
                   caps.wXmin, caps.wXmax, ji.wXpos, caps.wYmin, caps.wYmax, ji.wYpos, ji.wButtons);
    }
    if (joyGetPos(0, &ji) != JOYERR_NOERROR) { have = 0; return 0; }
    *x = ((float)ji.wXpos - caps.wXmin) * 2.0f / (caps.wXmax - caps.wXmin) - 1.0f;
    *y = ((float)ji.wYpos - caps.wYmin) * 2.0f / (caps.wYmax - caps.wYmin) - 1.0f;
    if (fabsf(*x) < 0.08f) *x = 0;   /* a stick's center wanders */
    if (fabsf(*y) < 0.08f) *y = 0;
    *buttons = ji.wButtons & 0xF;
    return 1;
}

/* ---- the arrows and the mouse, from the game's own messages -------------- */

static int g_bind[4] = { 0x4B, 0x4D, 0x48, 0x50 };   /* [Control] leftKey rightKey upKey downKey */
static int g_keys;                                    /* held: 1 left, 2 right, 4 up, 8 down */
static int g_buttons;                                 /* held: 1 left, 2 right, 4 middle */
static DWORD g_wheel_until;
static int g_wheel_dir;
static volatile LONG g_taken;                         /* the pointer is the stick's */
static HWND g_taken_wnd;
static volatile DWORD g_read_at;                      /* the game's last look at the stick */
static DWORD g_mouse_at;
static float g_mx, g_my;                              /* the mouse's part, screen y down */
static float g_fx, g_fy;                              /* --fake-mouse's pointer, from the center */

/* host.c's GetPrivateProfileIntA hands over the game's own key bindings. */
void pad_bind(const char* key, UINT value) {
    static const char* const names[4] = { "leftKey", "rightKey", "upKey", "downKey" };
    for (int i = 0; i < 4; i++)
        if (!_stricmp(key, names[i]) && value && value < 0x80) g_bind[i] = (int)value;
}

static void untake(void) {
    if (InterlockedExchange(&g_taken, 0)) ClipCursor(NULL);
}

/* The game's messages, as they leave its queue (host.c's hooks): the arrows
 * and the buttons held, and the wheel while the mouse is the stick's. */
void pad_message(const MSG* m) {
    int bit = 0;
    switch (m->message) {
    case WM_KEYDOWN: case WM_KEYUP: {
        int sc = (int)((m->lParam >> 16) & 0xFF);
        for (int i = 0; i < 4; i++)
            if (sc == g_bind[i]) bit |= 1 << i;
        if (m->message == WM_KEYDOWN) g_keys |= bit;
        else g_keys &= ~bit;
        return;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: g_buttons |= 1; return;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: g_buttons |= 2; return;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: g_buttons |= 4; return;
    case WM_LBUTTONUP: g_buttons &= ~1; return;
    case WM_RBUTTONUP: g_buttons &= ~2; return;
    case WM_MBUTTONUP: g_buttons &= ~4; return;
    case WM_MOUSEWHEEL: {
        int notches = GET_WHEEL_DELTA_WPARAM(m->wParam) / WHEEL_DELTA, dir = notches > 0 ? 1 : -1;
        DWORD now = GetTickCount(), from;
        if (!g_taken || !notches) return;
        from = dir == g_wheel_dir && g_wheel_until > now ? g_wheel_until : now;
        g_wheel_dir = dir;
        g_wheel_until = from + 150u * (DWORD)abs(notches);       /* the throttle button, a while a notch */
        if (g_wheel_until > now + 600) g_wheel_until = now + 600;
        return;
    }
    }
}

int pad_mouse_taken(void) { return g_taken != 0; }

/* The pointer over the picture while it is the stick's: a cross to steer
 * toward, or none when the mouse only moves. */
HCURSOR pad_mouse_cursor(void) { return g_mouse_look ? NULL : LoadCursor(NULL, IDC_CROSS); }

void pad_mouse_free(void) {
    untake();
    g_mx = g_my = 0;
}

/* Lets the pointer go when the game stops reading the stick (a dialog, the
 * pause, the end of a mission) or another window comes to the front, also
 * where no hook runs (a message box's own loop). */
static DWORD WINAPI keeper(LPVOID unused) {
    (void)unused;
    for (;;) {
        Sleep(100);
        if (g_taken && (GetTickCount() - g_read_at > 300 || GetForegroundWindow() != g_taken_wnd)) untake();
    }
}

static int in_menu(HWND w) {
    GUITHREADINFO gi = { sizeof gi };
    return GetGUIThreadInfo(GetWindowThreadProcessId(w, NULL), &gi) &&
           (gi.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE));
}

/* The window's client area, in screen pixels. */
static RECT client_rect(HWND w) {
    RECT r;
    GetClientRect(w, &r);
    MapWindowPoints(w, NULL, (POINT*)&r, 2);
    return r;
}

/* The pointer's place, from the center, as the stick: full at `full`,
 * nothing inside `dead` (a circle), up being nose up. */
static void toward(float dx, float dy, float dead, float full, float* x, float* y) {
    float r = sqrtf(dx * dx + dy * dy), k;
    if (r <= dead) { *x = *y = 0; return; }
    k = (r - dead) / (full - dead) / r;
    *x = dx * k, *y = dy * k;
    *x = *x < -1 ? -1 : *x > 1 ? 1 : *x;
    *y = *y < -1 ? -1 : *y > 1 ? 1 : *y;
}

/* The mouse's part of the stick, at the game's look: x right, y nose up. */
static void mouse_now(DWORD now, DWORD last_read, float* x, float* y, int* buttons) {
    float dt = (now - g_mouse_at) / 1000.0f, height = 480.0f, dx = 0, dy = 0;
    *x = *y = 0, *buttons = 0;
    g_mouse_at = now;
    if (g_nmscript) {                                    /* --fake-mouse */
        DWORD t = now - g_t0;
        float vx = 0, vy = 0;
        for (int i = 0; i < g_nmscript; i++)
            if (t >= g_mscript[i].at && t < g_mscript[i].at + g_mscript[i].ms) {
                vx = g_mscript[i].vx, vy = g_mscript[i].vy, *buttons = g_mscript[i].buttons;
                break;
            }
        if (dt > 0.1f) dt = 0.1f;
        dx = vx * dt, dy = vy * dt;
        g_fx += dx, g_fy += dy;                          /* held in the window */
        g_fx = g_fx < -320 ? -320 : g_fx > 320 ? 320 : g_fx;
        g_fy = g_fy < -240 ? -240 : g_fy > 240 ? 240 : g_fy;
        if (*buttons & 4) g_fx = g_fy = 0;
        if (!g_mouse_look) dx = g_fx, dy = g_fy;
    } else {
        static int keeping;
        HWND w = (HWND)present_window();
        RECT r, clip;
        POINT c, p;
        if (!g_mouse_on || g_headless || g_classic || !w || GetForegroundWindow() != w || IsIconic(w) || in_menu(w)) {
            if (g_taken) untake();
            g_mx = g_my = 0;
            return;
        }
        r = client_rect(w);
        c.x = (r.left + r.right) / 2, c.y = (r.top + r.bottom) / 2;
        height = (float)(r.bottom - r.top);
        if (!g_taken || now - last_read > 250) {      /* taken now, on the crosshair */
            g_taken_wnd = w;
            InterlockedExchange(&g_taken, 1);
            if (!keeping++) CloseHandle(CreateThread(NULL, 0, keeper, NULL, 0, NULL));
            ClipCursor(&r);
            SetCursorPos(c.x, c.y);
            SetCursor(pad_mouse_cursor());
            g_buttons = 0;
            g_mx = g_my = 0;
            printf("[mouse] the stick's, in flight (at %lu ms)\n", now - g_t0);
            return;
        }
        if (!GetClipCursor(&clip) || !EqualRect(&clip, &r)) ClipCursor(&r);   /* moved, resized, or dropped */
        if (!g_mouse_look && (g_buttons & 4)) SetCursorPos(c.x, c.y);       /* the middle button: straight on */
        GetCursorPos(&p);
        dx = (float)(p.x - c.x), dy = (float)(p.y - c.y);
        if (g_mouse_look && (dx || dy)) SetCursorPos(c.x, c.y);
        *buttons = g_buttons;
    }
    if (height < 120) height = 120;
    if (!g_mouse_look) {                                 /* toward the pointer */
        float full = height * 0.30f * 100.0f / g_mouse_speed, dead = height * 0.04f;
        if (full < dead * 2) full = dead * 2;
        toward(dx, dy, dead, full, &g_mx, &g_my);
    } else {                                             /* as it moves */
        float full = height * 0.5f * 100.0f / g_mouse_speed, a;
        if (dt < 0.005f) dt = 0.005f;
        if (dt > 0.1f) dt = 0.1f;
        a = 1.0f - expf(-dt / 0.08f);
        g_mx += (dx / dt / full - g_mx) * a;
        g_my += (dy / dt / full - g_my) * a;
    }
    *x = g_mx;
    *y = g_mouse_invert ? g_my : -g_my;
}

/* ---- the stick ------------------------------------------------------------ */

/* The stick is the game's whenever the pad or the mouse is on (decided at the
 * game's first question, as it reads joystickActive once), or a pad is there. */
static int ours(void) {
    static int decided = -1;
    present_pad p;
    if (decided < 0) decided = (g_mouse_on && !g_classic) || pad_now(&p);
    return decided || pad_now(&p);
}

static float held_to(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }

static void stick(float* x, float* y, UINT* buttons) {
    present_pad p;
    DWORD now = GetTickCount(), last = g_read_at;
    float px, py, mx, my;
    int mb;
    UINT wb = 0;
    *x = *y = 0, *buttons = 0;
    g_read_at = now;
    if (pad_now(&p)) {
        *x += p.lx, *y += p.ly;
        if ((p.buttons & PRESENT_PAD_A) || p.rt > 0.5f) *buttons |= JOY_BUTTON1;
        if (p.buttons & PRESENT_PAD_B) *buttons |= JOY_BUTTON2;
        if (p.buttons & PRESENT_PAD_LB) *buttons |= JOY_BUTTON3;   /* buttonThrottleDown=4 */
        if (p.buttons & PRESENT_PAD_RB) *buttons |= JOY_BUTTON4;   /* buttonThrottleUp=8 */
    } else if (winmm_now(&px, &py, &wb)) {
        *x += px, *y += py, *buttons |= wb;
    }
    if (!g_headless && !g_nmscript && GetForegroundWindow() != (HWND)present_window()) g_keys = 0;   /* let go elsewhere */
    if (g_keys & 1) *x -= 1;
    if (g_keys & 2) *x += 1;
    if (g_keys & 4) *y -= 1;   /* upKey: nose down, as the stick pushed forward */
    if (g_keys & 8) *y += 1;
    mouse_now(now, last, &mx, &my, &mb);
    *x += mx, *y += my;
    if (mb & 1) *buttons |= JOY_BUTTON1;
    if (mb & 2) *buttons |= JOY_BUTTON2;
    if (g_taken && now < g_wheel_until) *buttons |= g_wheel_dir > 0 ? JOY_BUTTON4 : JOY_BUTTON3;
    *x = held_to(*x), *y = held_to(*y);
}

static UINT WINAPI hb_joyGetNumDevs(void) {
    return ours() ? 1 : joyGetNumDevs();
}

static MMRESULT WINAPI hb_joyGetDevCapsA(UINT_PTR id, LPJOYCAPSA c, UINT n) {
    if (!ours() || id != 0 || !c) return joyGetDevCapsA(id, c, n);
    memset(c, 0, n);
    strcpy(c->szPname, "Mouse, keys and pad");
    c->wXmax = c->wYmax = c->wZmax = 65535;
    c->wNumButtons = c->wMaxButtons = 4;
    c->wNumAxes = c->wMaxAxes = 2;
    c->wPeriodMin = 10, c->wPeriodMax = 1000;
    return JOYERR_NOERROR;
}

static UINT axis(float v) {
    int r = 32767 + (int)(v * 32767.0f);
    return (UINT)(r < 0 ? 0 : r > 65535 ? 65535 : r);
}

/* The stick at the game's look, through either call; in the log the first
 * look, and a scripted run's every change. */
static void read_stick(float* x, float* y, UINT* b) {
    static int told;
    static float said_x, said_y;
    static UINT said_b;
    stick(x, y, b);
    if (!told++) printf("[stick] the game reads the stick: the pad, the arrows%s (at %lu ms)\n",
                        g_mouse_on ? " and the mouse" : "", GetTickCount() - g_t0);
    if ((g_nmscript || g_nscript) && (fabsf(*x - said_x) > 0.25f || fabsf(*y - said_y) > 0.25f || *b != said_b)) {
        printf("[stick] x %+.2f y %+.2f buttons %u at %lu ms\n", *x, *y, *b, GetTickCount() - g_t0);
        said_x = *x, said_y = *y, said_b = *b;
    }
}

static MMRESULT WINAPI hb_joyGetPos(UINT id, LPJOYINFO ji) {
    float x, y;
    UINT b;
    if (!ours() || id != 0 || !ji) return joyGetPos(id, ji);
    read_stick(&x, &y, &b);
    ji->wXpos = axis(x), ji->wYpos = axis(y), ji->wZpos = 32767, ji->wButtons = b;
    return JOYERR_NOERROR;
}

static MMRESULT WINAPI hb_joyGetPosEx(UINT id, LPJOYINFOEX ji) {
    float x, y;
    UINT b, n = 0;
    if (!ours() || id != 0 || !ji || ji->dwSize < sizeof *ji) return joyGetPosEx(id, ji);
    read_stick(&x, &y, &b);
    ji->dwXpos = axis(x), ji->dwYpos = axis(y);
    ji->dwZpos = ji->dwRpos = ji->dwUpos = ji->dwVpos = 32767;
    ji->dwButtons = b;
    for (UINT k = b; k; k &= k - 1) n++;
    ji->dwButtonNumber = n;
    ji->dwPOV = JOY_POVCENTERED;
    return JOYERR_NOERROR;
}

/* [Control] joystickActive: on with the pad or the mouse (host.c answers the .ini). */
int pad_active(void) {
    return ours();
}

void pad_redirect(void) {
    g_t0 = GetTickCount();
    g_mouse_at = g_t0;
    native32_redirect("joyGetNumDevs", (void*)hb_joyGetNumDevs);
    native32_redirect("joyGetDevCapsA", (void*)hb_joyGetDevCapsA);
    native32_redirect("joyGetPos", (void*)hb_joyGetPos);
    native32_redirect("joyGetPosEx", (void*)hb_joyGetPosEx);   /* GetProcAddress'd by the game */
}

/* The keys: posted on a change, as the keyboard's are, to the window with
 * the focus (MFC's view, which takes the game's keys). */
static void key(HWND w, WORD vk, int down) {
    LPARAM lp = 1 | ((LPARAM)MapVirtualKeyA(vk, 0) << 16);
    PostMessageA(w, down ? WM_KEYDOWN : WM_KEYUP, vk, down ? lp : lp | 0xC0000000);
}

void pad_poll(void) {
    static int was[4];
    HWND w = GetFocus();
    present_pad p;
    int now[4];
    if (g_taken && GetTickCount() - g_read_at > 250) untake();   /* the game stopped reading the stick */
    if (!w && !(w = (HWND)present_window())) return;
    pad_now(&p);
    now[0] = p.rx < -0.5f, now[1] = p.rx > 0.5f;
    now[2] = !!(p.buttons & PRESENT_PAD_Y), now[3] = !!(p.buttons & PRESENT_PAD_START);
    static const WORD vk[4] = { VK_HOME, VK_PRIOR, VK_RETURN, VK_ESCAPE };   /* rollLeftKey=71, rollRightKey=73 */
    for (int i = 0; i < 4; i++)
        if (now[i] != was[i]) key(w, vk[i], now[i]), was[i] = now[i];
}
