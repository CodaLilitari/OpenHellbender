/*
 * udp.h - packets to other machines and from them, over IPv4 and IPv6, with
 * the addresses that engine/net/session.h knows as so many bytes.
 */
#ifndef OHB_UDP_H
#define OHB_UDP_H

#include "session.h"

enum { OHB_PORT = 1996 };                                /* where a host listens, if nobody says otherwise */

typedef struct OhbUdp OhbUdp;
/* At that port; or, with any, at another one when it is taken. NULL: why in SDL_GetError(). */
OhbUdp *ohb_udp_open(int port, int any);
void ohb_udp_close(OhbUdp *u);
int  ohb_udp_port(const OhbUdp *u);
void ohb_udp_send(OhbUdp *u, const OhbAddress *to, const uint8_t *bytes, int size);
int  ohb_udp_next(OhbUdp *u, OhbAddress *from, uint8_t *bytes, int room);   /* one that has come, and how long it is; 0: there is none */
void ohb_udp_call(OhbUdp *u, int port, const uint8_t *bytes, int size);     /* to every machine in the house */

/* "192.168.1.5", "example.org:2000", "[2001:db8::7]:1996": the addresses it stands for, at that port where it names none. It may have to ask
 * somebody far away, and wait for him. */
int  ohb_udp_find(const char *name, int port, OhbAddress *out, int most);
void ohb_udp_name(const OhbAddress *a, char *out, size_t size);             /* and back: with the port where it is not OHB_PORT */
uint64_t ohb_udp_chance(void);                           /* the system's own, that nobody can tell beforehand */
/* This machine's own, those that others in the house or beyond it can use: 0 past the end. */
int  ohb_udp_mine(int i, char *out, size_t size);

#endif
