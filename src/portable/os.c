/*
 * os.c - os.h's answers, for POSIX systems and for Windows.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"

static int (*g_fix)(void *addr);
static void (*g_report)(const char *what, void *addr);

#ifdef _WIN32
/* ------------------------------------------------------------ Windows */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>

const char os_name[] = "Windows";

int os_absolute(const char *p) { return p[0] == '/' || p[0] == '\\' || (p[0] && p[1] == ':'); }
int os_replace(const char *from, const char *to) {
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
}
void os_pin_addresses(char **argv) { (void)argv; }   /* 64-bit: the game's memory is one block, always in one place */

static int g_no_terminal;
void os_log(const char *file) {
    DWORD ids[2];
    if (GetConsoleProcessList(ids, 2) != 1 || !freopen(file, "w", stdout)) return;   /* shared with a shell, or none */
    g_no_terminal = 1;
    setvbuf(stdout, NULL, _IONBF, 0);
    dup2(fileno(stdout), fileno(stderr));
    FreeConsole();
}
void os_tell(const char *text) {
    if (g_no_terminal) MessageBoxA(NULL, text, "OpenHellbender", MB_OK | MB_ICONERROR);
}

/* Asked before anything else sees the exception, so only what fix knows is
 * touched: libraries raise and handle exceptions of their own. */
static LONG CALLBACK first_chance(EXCEPTION_POINTERS *e) {
    const EXCEPTION_RECORD *r = e->ExceptionRecord;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 && g_fix &&
        g_fix((void *)r->ExceptionInformation[1])) return EXCEPTION_CONTINUE_EXECUTION;
    return EXCEPTION_CONTINUE_SEARCH;
}
/* Nobody handled it. */
static LONG WINAPI last_chance(EXCEPTION_POINTERS *e) {
    static volatile LONG once;
    const EXCEPTION_RECORD *r = e->ExceptionRecord;
    char what[32];
    if (InterlockedExchange(&once, 1)) TerminateProcess(GetCurrentProcess(), 3);
    snprintf(what, sizeof what, "exception %08lX", (unsigned long)r->ExceptionCode);
    g_report(what, r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2
                       ? (void *)r->ExceptionInformation[1] : r->ExceptionAddress);
    /* The instruction, then who called it: past Windows' own way here. */
    void *at[62];
    int n = CaptureStackBackTrace(0, 62, at, NULL), from = 0;
    for (int i = 0; i < n; i++) if (at[i] == r->ExceptionAddress) from = i + 1;
    for (int i = from - 1; i < n; i++) {
        void *p = i == from - 1 ? r->ExceptionAddress : at[i];
        HMODULE m = NULL;
        if (!p) break;
        char file[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)p, &m))
            GetModuleFileNameA(m, file, sizeof file);
        const char *name = strrchr(file, '\\');
        fprintf(stderr, "  %s+0x%llx\n", name ? name + 1 : file, (unsigned long long)((char *)p - (char *)m));
    }
    fflush(stderr);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}
void os_catch_faults(int (*fix)(void *addr), void (*report)(const char *what, void *addr)) {
    g_fix = fix, g_report = report;
    AddVectoredExceptionHandler(1, first_chance);
    SetUnhandledExceptionFilter(last_chance);
}

#else
/* -------------------------------------------------------------- POSIX */
#include <execinfo.h>
#include <signal.h>
#include <stdint.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/personality.h>
const char os_name[] = "Linux";
#else
const char os_name[] = "POSIX";
#endif

int os_absolute(const char *p) { return p[0] == '/'; }
int os_replace(const char *from, const char *to) { return rename(from, to); }
void os_log(const char *file) { (void)file; }
void os_tell(const char *text) { (void)text; }

/* Only a 32-bit host's own addresses can reach the game's data: in 64 bits
 * its memory is one block, always in one place. The personality survives
 * exec, so the restart happens once. */
void os_pin_addresses(char **argv) {
#ifdef __linux__
    int p = sizeof(void *) == 4 ? personality(0xffffffff) : -1;
    if (p == -1 || (p & ADDR_NO_RANDOMIZE)) return;
    if (personality((unsigned long)p | ADDR_NO_RANDOMIZE) != -1) execv("/proc/self/exe", argv);
    fprintf(stderr, "[replay] could not restart without address randomisation: "
                    "pointers will differ from run to run\n");
#else
    (void)argv;
#endif
}

static void on_signal(int sig, siginfo_t *si, void *context) {
    static volatile int once;
    (void)context;
    if (sig == SIGSEGV && g_fix && g_fix(si->si_addr)) return;
    if (__sync_lock_test_and_set(&once, 1)) _exit(3);
    char what[32];
    snprintf(what, sizeof what, "signal %d", sig);
    g_report(what, si->si_addr);
    void *frames[32];
    backtrace_symbols_fd(frames, backtrace(frames, 32), 2);
    _exit(3);
}
void os_catch_faults(int (*fix)(void *addr), void (*report)(const char *what, void *addr)) {
    static uint8_t alt[1 << 16];
    stack_t ss = { .ss_sp = alt, .ss_size = sizeof alt };
    struct sigaction sa;
    void *f[1];
    g_fix = fix, g_report = report;
    signal(SIGPIPE, SIG_IGN);
    backtrace(f, 1);                                     /* loads libgcc now, not in the handler */
    sigaltstack(&ss, NULL);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_signal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
}
#endif
