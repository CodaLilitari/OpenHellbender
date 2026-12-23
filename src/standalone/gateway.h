/*
 * gateway.h - what one says to a router so that it passes a port on to this
 * machine, and what it answers: NAT-PMP (RFC 6886), and UPnP's Internet Gateway
 * Device, as bytes and words. No sockets, which are router.c's, and no SDL.
 * What an answer says comes from another machine and may be anything.
 */
#ifndef OHB_GATEWAY_H
#define OHB_GATEWAY_H

#include <stddef.h>
#include <stdint.h>

/* ---- NAT-PMP: to the router's UDP port 5351. Each returns how many bytes to send; the answers: 1 when it is that, and yes. */
enum { OHB_PMP_PORT = 5351 };
int ohb_pmp_ask_address(uint8_t out[2]);
int ohb_pmp_ask_port(uint8_t out[12], int inside, int outside, uint32_t seconds);   /* a UDP port, for so long; 0: it may have it back */
int ohb_pmp_address(const uint8_t *b, size_t n, uint8_t out[4]);
int ohb_pmp_port(const uint8_t *b, size_t n, int inside, int *outside, uint32_t *seconds);

/* ---- UPnP: all of it begins with a call to 239.255.255.250:1900 */
enum { OHB_SSDP_PORT = 1900 };
typedef struct { uint8_t ip[4]; int port; char path[256]; } OhbUrl;
typedef struct { OhbUrl at; char type[80]; } OhbService;                       /* a part of the router that passes ports on, and where one talks to it */

int   ohb_igd_seek(char *out, size_t room, int which);                         /* which of the kinds one can look for, from 0; 0: there are no more */
int   ohb_igd_found(const char *answer, OhbUrl *out);                          /* where it describes itself */
int   ohb_igd_service(const char *xml, int i, const OhbUrl *from, OhbService *out);   /* the i-th of its description */
/* Arguments for ohb_igd_call: the router's port outside goes to that address and port inside; and away with it. */
int   ohb_igd_add(char *out, size_t room, int outside, const uint8_t to[4], int inside, uint32_t seconds);
int   ohb_igd_delete(char *out, size_t room, int outside);
int   ohb_igd_call(char *out, size_t room, const OhbService *s, const char *action, const char *arguments);   /* a whole request; 0: no room */
int   ohb_igd_value(const char *xml, const char *name, char *out, size_t size);   /* what stands in the first <name>, or <x:name>; 0: there is none */

/* ---- HTTP, as much of it as that takes. An answer's n bytes have a 0 behind them */
int   ohb_http_get(char *out, size_t room, const OhbUrl *u);
int   ohb_http_whole(const char *b, size_t n);                                 /* 1: all of the answer is there; 0: not yet, or that is not said; -1: it is none */
char *ohb_http_body(char *b, int *status);                                     /* what it says, put together in place; NULL: it is none */

int   ohb_ip4(const char *s, uint8_t out[4]);                                  /* "192.168.1.1": how many letters of s that is, or 0 */
int   ohb_ip4_is_known(const uint8_t ip[4]);                                   /* everywhere on the internet: it is no house's own, nor a provider's */

#endif
