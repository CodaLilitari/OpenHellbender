/* router.c - see router.h */
#include "sockets.h"
#include <SDL3/SDL.h>
#include "gateway.h"
#include "router.h"
#include "udp.h"

#include <stdio.h>

enum { LEASE = 3600, HOUSES = 4 };                       /* seconds, for which it is asked at a time; and how many ways out of this machine are looked at */
typedef struct { uint8_t gateway[4], own[4]; } House;    /* a router, or 0, and this machine there */
typedef struct {                                         /* what it has done for us */
    int        by_upnp, outside, inside;
    uint32_t   seconds;                                  /* for how long; 0: until it is told otherwise */
    uint8_t    gateway[4], known_as[4];                  /* and what it is on the other side, */
    int        has_said;                                 /* ... if it has said so; 0.0.0.0: that it is nobody there */
    OhbService service;
} Way;
struct OhbRouter { int port; SDL_AtomicInt leaves, left; SDL_Mutex *lock; OhbRouterSays says; char address[64]; };
static SDL_AtomicInt g_threads;

static int leaves(OhbRouter *r) { return SDL_GetAtomicInt(&r->leaves); }
static int is(const uint8_t ip[4]) { return ip[0] || ip[1] || ip[2] || ip[3]; }

/* ---- sockets that give up ----------------------------------------------- */
static struct sockaddr_in at(const uint8_t ip[4], int port) {
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET, a.sin_port = htons((uint16_t)port), memcpy(&a.sin_addr, ip, 4);
    return a;
}
static Socket opens(int type) {
    Socket s = socket(AF_INET, type, 0);
    if (s != INVALID_SOCKET && !socket_never_waits(s)) closesocket(s), s = INVALID_SOCKET;
    return s;
}
/* Till something can be read from it, or written to it: 0 when that takes longer, or he wants to leave. */
static int waits(OhbRouter *r, Socket s, int to_write, Uint64 until) {
#ifndef _WIN32
    if (s >= FD_SETSIZE) return 0;
#endif
    for (Uint64 now; !leaves(r) && (now = SDL_GetTicks()) < until;) {
        fd_set ready, failed;                            /* Windows tells in the second that nobody took the call */
        struct timeval most = { 0, (int)SDL_min(until - now, 100) * 1000 };
        FD_ZERO(&ready);
        FD_ZERO(&failed);
        FD_SET(s, &ready);
        FD_SET(s, &failed);
        if (select((int)s + 1, to_write ? NULL : &ready, to_write ? &ready : NULL, &failed, &most) > 0) return FD_ISSET(s, &ready) && !(to_write && FD_ISSET(s, &failed));
    }
    return 0;
}
static int own_address(Socket s, uint8_t out[4]) {
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    if (getsockname(s, (struct sockaddr *)&a, &n) || a.sin_family != AF_INET) return 0;
    return memcpy(out, &a.sin_addr, 4), is(out);
}

/* ---- the ways out of this machine, and who stands there ------------------ */
static int houses(House *out) {
    int n = 0;
#ifdef _WIN32
    ULONG size = 1 << 16;
    IP_ADAPTER_ADDRESSES *all = (IP_ADAPTER_ADDRESSES *)SDL_malloc(size);
    if (all && GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS, NULL, all, &size) == NO_ERROR)
        for (int with = 1; with >= 0; with--) for (IP_ADAPTER_ADDRESSES *i = all; i && n < HOUSES; i = i->Next) {   /* those with a router first */
            if (i->OperStatus != IfOperStatusUp || i->IfType == IF_TYPE_SOFTWARE_LOOPBACK || !i->FirstUnicastAddress || (i->FirstGatewayAddress != NULL) != with) continue;
            memset(&out[n], 0, sizeof *out);
            memcpy(out[n].own, &((struct sockaddr_in *)i->FirstUnicastAddress->Address.lpSockaddr)->sin_addr, 4);
            if (with) memcpy(out[n].gateway, &((struct sockaddr_in *)i->FirstGatewayAddress->Address.lpSockaddr)->sin_addr, 4);
            n++;
        }
    SDL_free(all);
#else
    FILE *routes = fopen("/proc/net/route", "r");        /* name, where to, by whom, flags, ... */
    for (char line[256]; routes && n < HOUSES && fgets(line, sizeof line, routes);) {
        unsigned to, by, flags;
        if (sscanf(line, "%*s %x %x %x", &to, &by, &flags) != 3 || to || !(flags & 2)) continue;
        memset(&out[n], 0, sizeof *out);
        memcpy(out[n++].gateway, &by, 4);                /* in the machine's own order there */
    }
    if (routes) fclose(routes);
    struct ifaddrs *own = NULL;
    if (getifaddrs(&own)) return n;
    for (struct ifaddrs *i = own; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP) || i->ifa_flags & IFF_LOOPBACK) continue;
        uint8_t ip[4], mask[4];
        int k = 0;
        memcpy(ip, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, 4);
        if (i->ifa_netmask) memcpy(mask, &((struct sockaddr_in *)i->ifa_netmask)->sin_addr, 4); else memset(mask, 255, 4);
        for (; k < n; k++) {
            int same = !is(out[k].own);
            for (int b = 0; b < 4; b++) same = same && !((ip[b] ^ out[k].gateway[b]) & mask[b]);
            if (same) break;
        }
        if (k == HOUSES) continue;
        if (k == n) memset(&out[n++], 0, sizeof *out);   /* a house without a way out by this list; one may still answer there */
        memcpy(out[k].own, ip, 4);
    }
    freeifaddrs(own);
#endif
    return n;
}

/* ---- NAT-PMP ------------------------------------------------------------- */
/* Asks up to three times, a little longer each time. */
static int pmp(OhbRouter *r, const uint8_t gateway[4], const uint8_t *ask, int size, uint8_t *answer, int room) {
    const struct sockaddr_in to = at(gateway, OHB_PMP_PORT);
    Socket s = opens(SOCK_DGRAM);
    int n = 0;
    if (s == INVALID_SOCKET || connect(s, (const struct sockaddr *)&to, sizeof to)) { if (s != INVALID_SOCKET) closesocket(s); return 0; }
    for (int i = 0; i < 3 && n <= 0 && !leaves(r); i++) {
        send(s, (const char *)ask, (size_t)size, 0);
        if (!waits(r, s, 0, SDL_GetTicks() + (250u << i))) continue;
        n = (int)recv(s, (char *)answer, (size_t)room, 0);
        if (n < 0 && !is_nothing_there()) break;         /* there is nobody at that port */
    }
    closesocket(s);
    return SDL_max(n, 0);
}
static int by_pmp(OhbRouter *r, const House *h, Way *w) {
    uint8_t ask[12], answer[64];
    uint32_t seconds;
    if (!is(h->gateway)) return 0;
    int n = pmp(r, h->gateway, ask, ohb_pmp_ask_port(ask, r->port, w->outside ? w->outside : r->port, LEASE), answer, sizeof answer);
    if (!n) return 0;
    const int added = ohb_pmp_port(answer, (size_t)n, r->port, &w->outside, &seconds) && seconds;
    n = pmp(r, h->gateway, ask, ohb_pmp_ask_address(ask), answer, sizeof answer);
    w->has_said = ohb_pmp_address(answer, (size_t)n, w->known_as);
    if (!w->has_said) memset(w->known_as, 0, 4);
    if (added) w->by_upnp = 0, w->inside = r->port, w->seconds = seconds, memcpy(w->gateway, h->gateway, 4);
    return added;
}

/* ---- UPnP ---------------------------------------------------------------- */
enum { ANSWER = 1 << 17 };
/* A request and its answer, in room for ANSWER + 1; its words, or NULL. */
static char *speaks(OhbRouter *r, const OhbUrl *u, const char *ask, int size, char *room, int *status, uint8_t own[4]) {
    const struct sockaddr_in to = at(u->ip, u->port);
    const Uint64 until = SDL_GetTicks() + 4000;
    Socket s = size ? opens(SOCK_STREAM) : INVALID_SOCKET;
    size_t n = 0;
    int sent = 0;
    if (s == INVALID_SOCKET) return NULL;
    if (connect(s, (const struct sockaddr *)&to, sizeof to) && !is_under_way()) { closesocket(s); return NULL; }
    if (waits(r, s, 1, until) && (!own || own_address(s, own))) while (sent < size && waits(r, s, 1, until)) {
        const int k = (int)send(s, ask + sent, (size_t)(size - sent), 0
#ifdef MSG_NOSIGNAL
            | MSG_NOSIGNAL
#endif
        );
        if (k <= 0) break;
        sent += k;
    }
    while (sent == size && n < ANSWER && waits(r, s, 0, until)) {
        const int k = (int)recv(s, room + n, ANSWER - n, 0);
        if (k <= 0) break;
        n += (size_t)k, room[n] = 0;
        if (ohb_http_whole(room, n)) break;
    }
    closesocket(s), room[n] = 0;
    return n ? ohb_http_body(room, status) : NULL;
}
/* Whoever passes ports on in one of these houses: where it describes itself. */
static int finds(OhbRouter *r, const House *h, int n, OhbUrl *out) {
    static const uint8_t everybody[4] = { 239, 255, 255, 250 };
    const struct sockaddr_in to = at(everybody, OHB_SSDP_PORT);
    int found = 0;
    for (int again = 0; again < 2 && !found; again++) for (int i = 0; i < n && !found; i++) {
        Socket s = is(h[i].own) ? opens(SOCK_DGRAM) : INVALID_SOCKET;
        struct in_addr own;
        const int hops = 2;
        char text[2048];
        memcpy(&own, h[i].own, 4);
        if (s == INVALID_SOCKET) continue;
        setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&own, sizeof own), setsockopt(s, IPPROTO_IP, IP_MULTICAST_TTL, (const char *)&hops, sizeof hops);
        for (int k = 0, size; (size = ohb_igd_seek(text, sizeof text, k)) > 0; k++) sendto(s, text, (size_t)size, 0, (const struct sockaddr *)&to, sizeof to);
        for (const Uint64 until = SDL_GetTicks() + 1500; !found && waits(r, s, 0, until);) {
            struct sockaddr_in from;
            socklen_t size = sizeof from;
            const int k = (int)recvfrom(s, text, sizeof text - 1, 0, (struct sockaddr *)&from, &size);
            if (k <= 0) continue;
            text[k] = 0;
            found = ohb_igd_found(text, out) && !memcmp(out->ip, &from.sin_addr, 4);   /* it speaks for itself, and for nobody else */
        }
        closesocket(s);
    }
    return found;
}
static char *calls(OhbRouter *r, const OhbService *s, const char *action, const char *arguments, char *room, int *status) {
    char ask[2048];
    return speaks(r, &s->at, ask, ohb_igd_call(ask, sizeof ask, s, action, arguments), room, status, NULL);
}
static int adds(OhbRouter *r, Way *w, const uint8_t own[4], char *room) {
    char arguments[640], code[16];
    int outside = w->outside ? w->outside : r->port, status = 0;
    uint32_t seconds = LEASE;
    for (int i = 0; i < 8 && !leaves(r); i++) {
        ohb_igd_add(arguments, sizeof arguments, outside, own, r->port, seconds);
        const char *b = calls(r, &w->service, "AddPortMapping", arguments, room, &status);
        if (!b) return 0;
        if (status == 200) return w->by_upnp = 1, w->outside = outside, w->inside = r->port, w->seconds = seconds, 1;
        if (!ohb_igd_value(b, "errorCode", code, sizeof code)) return 0;
        if (!SDL_strcmp(code, "725")) seconds = 0;       /* only for ever */
        else if (!SDL_strcmp(code, "718")) outside++;    /* somebody else in the house has it */
        else return 0;
    }
    return 0;
}
static int by_upnp(OhbRouter *r, const House *h, int n, Way *w) {
    char ask[1024], *room = (char *)SDL_malloc(ANSWER + 1), *text = NULL;
    uint8_t own[4];
    OhbUrl at_home;
    int status = 0, added = 0;
    if (room && finds(r, h, n, &at_home)) {
        const char *b = speaks(r, &at_home, ask, ohb_http_get(ask, sizeof ask, &at_home), room, &status, own);
        text = b && status == 200 ? SDL_strdup(b) : NULL;
    }
    for (int i = 0; text && !added && !leaves(r) && ohb_igd_service(text, i, &at_home, &w->service); i++) {
        char ip[32];
        added = adds(r, w, own, room);
        const char *b = calls(r, &w->service, "GetExternalIPAddress", "", room, &status);   /* when it did not do it: that may be why */
        w->has_said = b && status == 200 && ohb_igd_value(b, "NewExternalIPAddress", ip, sizeof ip);
        if (!w->has_said || !ohb_ip4(ip, w->known_as)) memset(w->known_as, 0, 4);
    }
    SDL_free(text), SDL_free(room);
    return added;
}

/* ---- the thread ---------------------------------------------------------- */
static void tells(OhbRouter *r, OhbRouterSays says, const Way *w) {
    char address[64] = "";
    const uint8_t *a = w->known_as;
    if (says == OHB_ROUTER_OPEN && is(a)) SDL_snprintf(address, sizeof address, w->outside == OHB_PORT ? "%d.%d.%d.%d" : "%d.%d.%d.%d:%d", a[0], a[1], a[2], a[3], w->outside);
    SDL_LockMutex(r->lock);
    r->says = says, SDL_strlcpy(r->address, address, sizeof r->address);
    SDL_UnlockMutex(r->lock);
}
static void takes_back(OhbRouter *r, const Way *w) {
    SDL_SetAtomicInt(&r->leaves, 0);                     /* it may take its time again; ohb_routers_wait does not wait for ever */
    if (!w->by_upnp) {
        uint8_t ask[12], answer[64];
        pmp(r, w->gateway, ask, ohb_pmp_ask_port(ask, w->inside, 0, 0), answer, sizeof answer);
        return;
    }
    char arguments[256], *room = (char *)SDL_malloc(ANSWER + 1);
    int status;
    if (room && ohb_igd_delete(arguments, sizeof arguments, w->outside)) calls(r, &w->service, "DeletePortMapping", arguments, room, &status);
    SDL_free(room);
}
static void is_done(OhbRouter *r) { if (SDL_AddAtomicInt(&r->left, 1) == 1) SDL_DestroyMutex(r->lock), SDL_free(r); }   /* whoever of the two is later */
static int SDLCALL asks(void *who) {
    OhbRouter *r = (OhbRouter *)who;
    Way way = { 0 };
    int has = 0;
    while (!leaves(r)) {
        House h[HOUSES];
        const int n = houses(h);
        Way now = has ? way : (Way){ 0 };
        int got = 0;
        for (int i = 0; i < n && !got && !leaves(r); i++) got = by_pmp(r, &h[i], &now);
        if (!got) got = by_upnp(r, h, n, &now);
        if (leaves(r) && !got) break;                    /* it was not asked to the end */
        if (got) way = now;
        const int nobody = now.has_said && !ohb_ip4_is_known(now.known_as) && (is(now.known_as) || !got);
        has = got, tells(r, nobody ? OHB_ROUTER_BEHIND : got ? OHB_ROUTER_OPEN : OHB_ROUTER_NO, &now);
        /* Again before its time is over, or when it said no: somebody may allow it meanwhile. */
        const Uint64 until = SDL_GetTicks() + 1000 * (Uint64)(!got ? 60 : way.seconds ? SDL_clamp(way.seconds / 2, 20, LEASE) : LEASE);
        while (!leaves(r) && SDL_GetTicks() < until) SDL_Delay(50);
    }
    if (has) takes_back(r, &way);
    is_done(r), SDL_AddAtomicInt(&g_threads, -1);
    return 0;
}
OhbRouter *ohb_router_ask(int port) {
    OhbRouter *r = sockets_on() ? (OhbRouter *)SDL_calloc(1, sizeof *r) : NULL;
    if (!r) return NULL;
    r->port = port, r->lock = SDL_CreateMutex();
    SDL_AddAtomicInt(&g_threads, 1);
    SDL_Thread *t = r->lock ? SDL_CreateThread(asks, "asks the router", r) : NULL;
    if (t) { SDL_DetachThread(t); return r; }
    SDL_AddAtomicInt(&g_threads, -1), SDL_DestroyMutex(r->lock), SDL_free(r);
    return NULL;
}
OhbRouterSays ohb_router_says(OhbRouter *r, char *address, size_t size) {
    SDL_LockMutex(r->lock);
    const OhbRouterSays says = r->says;
    SDL_strlcpy(address, r->address, size);
    SDL_UnlockMutex(r->lock);
    return says;
}
void ohb_router_leave(OhbRouter *r) { if (r) SDL_SetAtomicInt(&r->leaves, 1), is_done(r); }
void ohb_routers_wait(int ms) { for (const Uint64 until = SDL_GetTicks() + (Uint64)ms; SDL_GetAtomicInt(&g_threads) > 0 && SDL_GetTicks() < until;) SDL_Delay(10); }
