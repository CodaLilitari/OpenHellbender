/* pod.c - see pod.h */
#include "pod.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { COMMENT = 80, ENTRY = 40, NAME = 32, MOST = 65536 };

static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ohb_pod_open(OhbPod *pod, const char *path) {
    return ohb_pod_open_file(pod, fopen(path, "rb"));
}

int ohb_pod_open_file(OhbPod *pod, FILE *file) {
    uint8_t head[4], *raw = NULL;
    long end;
    memset(pod, 0, sizeof *pod);
    pod->file = file;
    if (!pod->file) return 0;
    if (fseek(pod->file, 0, SEEK_END) || (end = ftell(pod->file)) < 0 || fseek(pod->file, 0, SEEK_SET) ||
        fread(head, 1, 4, pod->file) != 4 || fseek(pod->file, COMMENT, SEEK_CUR)) goto bad;
    pod->count = u32(head);
    if (!pod->count || pod->count > MOST) goto bad;
    raw = (uint8_t *)malloc((size_t)pod->count * ENTRY);
    pod->entries = (OhbPodEntry *)calloc(pod->count, sizeof *pod->entries);
    if (!raw || !pod->entries || fread(raw, ENTRY, pod->count, pod->file) != pod->count) goto bad;
    for (uint32_t i = 0; i < pod->count; i++) {
        const uint8_t *p = raw + (size_t)i * ENTRY;
        memcpy(pod->entries[i].name, p, NAME);           /* the 33rd is zero */
        pod->entries[i].size = u32(p + NAME), pod->entries[i].offset = u32(p + NAME + 4);
        if (pod->entries[i].offset > (unsigned long)end || pod->entries[i].size > (unsigned long)end - pod->entries[i].offset) goto bad;
    }
    free(raw);
    return 1;
bad:
    free(raw);
    ohb_pod_close(pod);
    return 0;
}

void ohb_pod_close(OhbPod *pod) {
    if (pod->file) fclose(pod->file);
    free(pod->entries);
    memset(pod, 0, sizeof *pod);
}

static int same(int a, int b) {
    if (a == '/') a = '\\';
    if (b == '/') b = '\\';
    return tolower(a) == tolower(b);
}

const OhbPodEntry *ohb_pod_find(const OhbPod *pod, const char *name) {
    size_t n = strlen(name);
    if (!n) return NULL;
    for (uint32_t i = 0; i < pod->count; i++) {
        const char *have = pod->entries[i].name;
        size_t h = strlen(have), k = 0;
        if (h < n || (h > n && !same(have[h - n - 1], '\\'))) continue;
        while (k < n && same((unsigned char)have[h - n + k], (unsigned char)name[k])) k++;
        if (k == n) return &pod->entries[i];
    }
    return NULL;
}

uint8_t *ohb_pod_read(const OhbPod *pod, const char *name, size_t *size) {
    const OhbPodEntry *e = ohb_pod_find(pod, name);
    uint8_t *data;
    if (size) *size = 0;
    if (!e || !(data = (uint8_t *)malloc((size_t)e->size + 1))) return NULL;
    if (fseek(pod->file, (long)e->offset, SEEK_SET) || fread(data, 1, e->size, pod->file) != e->size) {
        free(data);
        return NULL;
    }
    data[e->size] = 0;
    if (size) *size = e->size;
    return data;
}
