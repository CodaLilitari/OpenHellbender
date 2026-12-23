/*
 * lines.h - the game's text files (.LVL, .TEX, .DEF, .NAV ...), line by line,
 * as its fscanf takes them: a name or numbers with commas between them.
 */
#ifndef OHB_LINES_H
#define OHB_LINES_H

#include <stddef.h>
#include <stdint.h>

typedef struct { const char *at; } OhbLines;             /* text that ends with a zero */

/* The next line without its end, cut to fit; 0 after the last. */
int ohb_line(OhbLines *l, char *out, size_t n);
/* The numbers at the start of the next line, at most n: how many there were.
 * The rest of out stays as it is. */
int ohb_numbers(OhbLines *l, int32_t *out, int n);
/* 1, and past the line, when the next one begins with this character. */
int ohb_heading(OhbLines *l, char first);

#endif
