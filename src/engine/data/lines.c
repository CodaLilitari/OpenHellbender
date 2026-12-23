/* lines.c - see lines.h */
#include "lines.h"

#include <stdlib.h>
#include <string.h>

int ohb_line(OhbLines *l, char *out, size_t n) {
    const char *s = l->at, *end = s;
    if (n) out[0] = 0;
    if (!*s) return 0;
    while (*end && *end != '\n') end++;
    l->at = *end ? end + 1 : end;
    while (end > s && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) end--;
    while (s < end && (*s == ' ' || *s == '\t')) s++;
    if (n) {
        size_t k = (size_t)(end - s) < n - 1 ? (size_t)(end - s) : n - 1;
        memcpy(out, s, k), out[k] = 0;
    }
    return 1;
}

int ohb_numbers(OhbLines *l, int32_t *out, int n) {
    char line[256], *s = line, *end;
    int k = 0;
    if (!ohb_line(l, line, sizeof line)) return 0;
    while (k < n) {
        long long v = strtoll(s, &end, 10);
        if (end == s) break;
        out[k++] = v < INT32_MIN ? INT32_MIN : v > INT32_MAX ? INT32_MAX : (int32_t)v;
        for (s = end; *s == ' '; s++) {}
        if (*s != ',') break;
        s++;
    }
    return k;
}

int ohb_heading(OhbLines *l, char first) {
    if (*l->at != first) return 0;
    return ohb_line(l, NULL, 0);
}
