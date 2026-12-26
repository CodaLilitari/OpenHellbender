/*
 * pod.h - Terminal Reality's POD archives, where the game keeps its data
 * (docs/renderer.md, Textures and data): a count, an 80-byte comment, then a
 * name, a size and a place for each file.
 *
 * Files are found by the end of their name, without regard to case or to which
 * slash it is: "jurasic.txt" finds DATA\JURASIC.TXT.
 */
#ifndef OHB_POD_H
#define OHB_POD_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct { char name[33]; uint32_t size, offset; } OhbPodEntry;
typedef struct { FILE *file; OhbPodEntry *entries; uint32_t count; } OhbPod;

/* 0 when there is no such archive, or it is not one. */
int  ohb_pod_open(OhbPod *pod, const char *path);
/* Takes ownership even on failure. The host can open a Unicode name itself. */
int  ohb_pod_open_file(OhbPod *pod, FILE *file);
void ohb_pod_close(OhbPod *pod);

/* The entry with this name, or NULL. A name with a folder in it is matched
 * whole from there. */
const OhbPodEntry *ohb_pod_find(const OhbPod *pod, const char *name);

/* A file's bytes and one zero after them, for free(); NULL when it is not there. */
uint8_t *ohb_pod_read(const OhbPod *pod, const char *name, size_t *size);

#endif
