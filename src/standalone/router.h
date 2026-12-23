/*
 * router.h - the way in from the internet: asks the house's router to pass a
 * UDP port on to this machine, as long as a game is open (gateway.h has the
 * words). That can take some seconds, and is done by a thread of its own.
 */
#ifndef OHB_ROUTER_H
#define OHB_ROUTER_H

#include <stddef.h>

typedef enum {
    OHB_ROUTER_ASKED,                                    /* it has not answered yet */
    OHB_ROUTER_OPEN,                                     /* it passes the port on */
    OHB_ROUTER_BEHIND,                                   /* it does, but is itself behind another one: nobody can come in that way */
    OHB_ROUTER_NO                                        /* nobody in the house does that */
} OhbRouterSays;

typedef struct OhbRouter OhbRouter;
OhbRouter *ohb_router_ask(int port);
/* What came of it so far; and the address by which others get in, "203.0.113.5", with a port when that is not the game's usual one. Empty: the router has not said. */
OhbRouterSays ohb_router_says(OhbRouter *r, char *address, size_t size);
void ohb_router_leave(OhbRouter *r);                     /* it may have the port back. Does not wait; r is gone */
void ohb_routers_wait(int ms);                           /* before the program ends: till they all have it back, but no longer than that */

#endif
