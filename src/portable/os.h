/*
 * os.h - what the portable host asks of the system it runs on, where POSIX
 * and Windows part (os.c). The runtime brings the rest of the POSIX it and
 * the host use to Windows itself (pcrecomp, runtime/win32hle/win).
 */
#ifndef OHB_OS_H
#define OHB_OS_H

extern const char os_name[];                       /* "Linux", "Windows" */
int os_absolute(const char *path);                 /* does it start at a root or a drive? */
int os_replace(const char *from, const char *to);  /* rename, over a file that is there; 0 if done */

/* Opened from the desktop, Windows gives a program a console window of its
 * own: close that, and keep what it prints in file. A terminal's stays. */
void os_log(const char *file);
/* A start that cannot go on: in a message box where os_log closed the console. */
void os_tell(const char *text);

/* Catch faults. fix may make the address usable and say 1: the instruction
 * runs again. Otherwise report writes down what the host knows, a backtrace
 * follows, and the process ends with exit code 3. */
void os_catch_faults(int (*fix)(void *addr), void (*report)(const char *what, void *addr));

/* First thing in main: start again without address randomisation, where a
 * 32-bit host's addresses could reach the game's data. */
void os_pin_addresses(char **argv);

#endif
