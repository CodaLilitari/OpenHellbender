/* udp.c - see udp.h */
#ifdef _WIN32
#define _CRT_RAND_S
#include <stdlib.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <iphlpapi.h>
#undef near                                              /* words of Windows 3.1's, and of ours */
#undef far
#undef small
typedef SOCKET Socket;
#else
#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Socket;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif
#include <SDL3/SDL.h>
#include "udp.h"

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

struct OhbUdp { Socket s[2]; int port, turn; };          /* one for IPv4 and one for IPv6, at the same port; and which of them is looked at first */

static int begin(void) {
#ifdef _WIN32
    static int on;
    WSADATA d;
    if (!on && WSAStartup(MAKEWORD(2, 2), &d)) return SDL_SetError("Windows has no network");
    on = 1;
#endif
    return 1;
}
#ifdef _WIN32
static int why(void) { return WSAGetLastError(); }
static int nothing_there(void) { return why() == WSAEWOULDBLOCK; }
static int no_ipv4(void) { return why() == WSAEAFNOSUPPORT; }
#else
static int why(void) { return errno; }
static int nothing_there(void) { return errno == EAGAIN || errno == EWOULDBLOCK; }
static int no_ipv4(void) { return errno == EAFNOSUPPORT; }
#endif

uint64_t ohb_udp_chance(void) {
    uint64_t is = SDL_GetPerformanceCounter() ^ (uint64_t)(uintptr_t)&is << 20;
#ifdef _WIN32
    unsigned a = 0, b = 0;
    if (!rand_s(&a) && !rand_s(&b)) is ^= (uint64_t)a << 32 | b;
#else
    uint64_t more = 0;
    const int f = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (f >= 0 && read(f, &more, sizeof more) == (ssize_t)sizeof more) is ^= more;
    if (f >= 0) close(f);
#endif
    return is;
}

/* ---- addresses: 4 or 6, the number, the port, and for one in the house (fe80::) which way out it is */
static socklen_t to_system(const OhbAddress *a, struct sockaddr_storage *out) {
    memset(out, 0, sizeof *out);
    if (a->size == 7 && a->is[0] == 4) {
        struct sockaddr_in *v4 = (struct sockaddr_in *)out;
        v4->sin_family = AF_INET, memcpy(&v4->sin_addr, a->is + 1, 4), memcpy(&v4->sin_port, a->is + 5, 2);
        return sizeof *v4;
    }
    if (a->size == 23 && a->is[0] == 6) {
        struct sockaddr_in6 *v6 = (struct sockaddr_in6 *)out;
        uint32_t scope;
        v6->sin6_family = AF_INET6, memcpy(&v6->sin6_addr, a->is + 1, 16), memcpy(&v6->sin6_port, a->is + 17, 2), memcpy(&scope, a->is + 19, 4), v6->sin6_scope_id = scope;
        return sizeof *v6;
    }
    return 0;
}
static int from_system(const struct sockaddr *in, OhbAddress *a) {
    memset(a, 0, sizeof *a);
    if (in->sa_family == AF_INET) {
        const struct sockaddr_in *v4 = (const struct sockaddr_in *)in;
        a->size = 7, a->is[0] = 4, memcpy(a->is + 1, &v4->sin_addr, 4), memcpy(a->is + 5, &v4->sin_port, 2);
    } else if (in->sa_family == AF_INET6) {
        const struct sockaddr_in6 *v6 = (const struct sockaddr_in6 *)in;
        const uint32_t scope = (uint32_t)v6->sin6_scope_id;
        a->size = 23, a->is[0] = 6, memcpy(a->is + 1, &v6->sin6_addr, 16), memcpy(a->is + 17, &v6->sin6_port, 2), memcpy(a->is + 19, &scope, 4);
    }
    return a->size != 0;
}
static int port_of(const OhbAddress *a) { const uint8_t *p = a->is + (a->is[0] == 4 ? 5 : 17); return p[0] << 8 | p[1]; }

/* ---- the sockets */
static Socket open_one(int family, int port) {
    const int on = 1, room = 1 << 19;
    if (family == AF_INET6 && port < 0) return INVALID_SOCKET;
    Socket s = socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return s;
    struct sockaddr_storage at;
    memset(&at, 0, sizeof at);
    socklen_t size;
    if (family == AF_INET) {
        struct sockaddr_in *v4 = (struct sockaddr_in *)&at;
        v4->sin_family = AF_INET, v4->sin_port = htons((uint16_t)port), v4->sin_addr.s_addr = htonl(INADDR_ANY), size = sizeof *v4;
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
    } else {
        struct sockaddr_in6 *v6 = (struct sockaddr_in6 *)&at;
        v6->sin6_family = AF_INET6, v6->sin6_port = htons((uint16_t)port), size = sizeof *v6;
        setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&on, sizeof on);
    }
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&room, sizeof room), setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char *)&room, sizeof room);
#ifdef _WIN32
    u_long busy = 1;
    DWORD done = 0;
    BOOL told = FALSE;                                   /* that nobody listened where a packet went is no reason to hear nothing more */
    WSAIoctl(s, SIO_UDP_CONNRESET, &told, sizeof told, NULL, 0, &done, NULL, NULL);
    const int waits = ioctlsocket(s, FIONBIO, &busy);
#else
    const int waits = fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    if (waits || bind(s, (struct sockaddr *)&at, size)) { closesocket(s); return INVALID_SOCKET; }
    return s;
}
static int port_now(Socket s) {
    struct sockaddr_storage at;
    socklen_t size = sizeof at;
    OhbAddress a;
    return s != INVALID_SOCKET && !getsockname(s, (struct sockaddr *)&at, &size) && from_system((struct sockaddr *)&at, &a) ? port_of(&a) : 0;
}
OhbUdp *ohb_udp_open(int port, int any) {
    OhbUdp *u = begin() ? (OhbUdp *)SDL_calloc(1, sizeof *u) : NULL;
    if (!u) return NULL;
    for (int again = 0; again < 2 && !u->port; again++) {
        if (again && !any) break;
        const int at = again ? 0 : port;
        u->s[0] = open_one(AF_INET, at);
        u->port = port_now(u->s[0]);
        u->s[1] = u->port || no_ipv4() ? open_one(AF_INET6, u->port ? u->port : at) : INVALID_SOCKET;   /* a machine may have only one of the two */
        if (!u->port) u->port = port_now(u->s[1]);
    }
    if (u->port) return u;
    SDL_SetError("Port %d is taken, or there is no network (%d)", port, why());
    ohb_udp_close(u);
    return NULL;
}
void ohb_udp_close(OhbUdp *u) {
    if (!u) return;
    for (int i = 0; i < 2; i++) if (u->s[i] != INVALID_SOCKET) closesocket(u->s[i]);
    SDL_free(u);
}
int ohb_udp_port(const OhbUdp *u) { return u ? u->port : 0; }
void ohb_udp_send(OhbUdp *u, const OhbAddress *to, const uint8_t *bytes, int size) {
    struct sockaddr_storage at;
    const socklen_t n = to_system(to, &at);
    const Socket s = u && n ? u->s[at.ss_family == AF_INET6] : INVALID_SOCKET;
    if (s != INVALID_SOCKET) (void)!sendto(s, (const char *)bytes, (size_t)size, 0, (struct sockaddr *)&at, n);   /* what does not go is lost, as others are on their way */
}
int ohb_udp_next(OhbUdp *u, OhbAddress *from, uint8_t *bytes, int room) {
    for (int k = 0; u && k < 2; k++) {
        const Socket s = u->s[(u->turn + k) & 1];
        for (int i = 0; i < 64 && s != INVALID_SOCKET; i++) {   /* one that is too long, or an error of an earlier one, is passed over */
            struct sockaddr_storage at;
            socklen_t n = sizeof at;
            const int size = (int)recvfrom(s, (char *)bytes, (size_t)room, 0, (struct sockaddr *)&at, &n);
            if (size > 0 && from_system((struct sockaddr *)&at, from)) { u->turn += k; return size; }
            if (size < 0 && nothing_there()) break;
        }
    }
    return 0;
}

/* ---- names */
int ohb_udp_find(const char *name, int port, OhbAddress *out, int most) {
    char host[256], number[16];
    int n = 0;
    while (*name == ' ') name++;
    SDL_strlcpy(host, name, sizeof host);
    for (size_t k = strlen(host); k && host[k - 1] == ' ';) host[--k] = 0;
    char *end = SDL_strchr(host, ']'), *at = host, *colon = SDL_strrchr(host, ':');
    if (host[0] == '[' && end) {                         /* [an IPv6 address]:port */
        at = host + 1, *end = 0;
        if (end[1] == ':') port = SDL_atoi(end + 2);
    } else if (colon && colon == SDL_strchr(host, ':')) *colon = 0, port = SDL_atoi(colon + 1);   /* more than one of them: an IPv6 address alone */
    if (!at[0] || port < 1 || port > 65535 || !begin()) return 0;
    SDL_snprintf(number, sizeof number, "%d", port);
    struct addrinfo wanted, *all = NULL;
    memset(&wanted, 0, sizeof wanted), wanted.ai_family = AF_UNSPEC, wanted.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(at, number, &wanted, &all)) return 0;
    for (struct addrinfo *i = all; i && n < most; i = i->ai_next) n += from_system(i->ai_addr, &out[n]);
    freeaddrinfo(all);
    return n;
}
void ohb_udp_name(const OhbAddress *a, char *out, size_t size) {
    struct sockaddr_storage at;
    const socklen_t n = to_system(a, &at);
    char host[128];
    if (!n || getnameinfo((struct sockaddr *)&at, n, host, sizeof host, NULL, 0, NI_NUMERICHOST)) SDL_strlcpy(host, "?", sizeof host);
    const int port = n ? port_of(a) : 0, six = n && a->is[0] == 6;
    if (port == OHB_PORT || !port) SDL_strlcpy(out, host, size);
    else SDL_snprintf(out, size, six ? "[%s]:%d" : "%s:%d", host, port);
}

/* ---- this machine's own: IPv4 first, and nothing that nobody else can use */
typedef struct { OhbAddress at, all; int has_all; } Own;
static int useful(const OhbAddress *a) {
    if (a->is[0] == 4) return a->is[1] != 127 && a->is[1] != 0 && !(a->is[1] == 169 && a->is[2] == 254);
    return (a->is[1] & 0xE0) == 0x20;                    /* one that is known everywhere: 2000::/3 */
}
static int owns(Own *out, int most) {
    int n = 0;
#ifdef _WIN32
    ULONG size = 1 << 16;
    IP_ADAPTER_ADDRESSES *all = begin() ? (IP_ADAPTER_ADDRESSES *)SDL_malloc(size) : NULL;
    if (all && GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, all, &size) == NO_ERROR)
        for (IP_ADAPTER_ADDRESSES *i = all; i; i = i->Next) {
            if (i->OperStatus != IfOperStatusUp || i->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (IP_ADAPTER_UNICAST_ADDRESS *u = i->FirstUnicastAddress; u && n < most; u = u->Next) {
                Own *o = &out[n];
                memset(o, 0, sizeof *o);
                if (!from_system(u->Address.lpSockaddr, &o->at) || !useful(&o->at)) continue;
                if (o->at.is[0] == 4 && u->OnLinkPrefixLength < 31) {
                    o->all = o->at, o->has_all = 1;
                    for (int b = u->OnLinkPrefixLength; b < 32; b++) o->all.is[1 + b / 8] |= (uint8_t)(0x80 >> b % 8);
                }
                n++;
            }
        }
    SDL_free(all);
#else
    struct ifaddrs *all = NULL;
    if (getifaddrs(&all)) return 0;
    for (struct ifaddrs *i = all; i && n < most; i = i->ifa_next) {
        Own *o = &out[n];
        memset(o, 0, sizeof *o);
        if (!i->ifa_addr || !(i->ifa_flags & IFF_UP) || i->ifa_flags & IFF_LOOPBACK || !from_system(i->ifa_addr, &o->at) || !useful(&o->at)) continue;
        o->has_all = i->ifa_flags & IFF_BROADCAST && i->ifa_broadaddr && from_system(i->ifa_broadaddr, &o->all);
        n++;
    }
    freeifaddrs(all);
#endif
    return n;
}
int ohb_udp_mine(int i, char *out, size_t size) {
    Own all[32];
    const int n = owns(all, 32);
    for (int six = 0; six < 2; six++) for (int k = 0; k < n; k++) {
        if ((all[k].at.is[0] == 6) != six || i--) continue;
        memset(all[k].at.is + (six ? 17 : 5), 0, 2);
        ohb_udp_name(&all[k].at, out, size);
        return 1;
    }
    return 0;
}
void ohb_udp_call(OhbUdp *u, int port, const uint8_t *bytes, int size) {
    Own all[32];
    OhbAddress to = { 7, { 4, 255, 255, 255, 255 } };
    const int n = owns(all, 32);
    for (int i = -2; i < n; i++) {                       /* this machine itself, for whoever has two programs on it; everybody; and everybody by each way out */
        if (i == -2) to = (OhbAddress){ 7, { 4, 127, 0, 0, 1 } };
        else if (i == -1) to = (OhbAddress){ 7, { 4, 255, 255, 255, 255 } };
        else if (all[i].has_all) to = all[i].all;
        else continue;
        to.is[5] = (uint8_t)(port >> 8), to.is[6] = (uint8_t)port;
        ohb_udp_send(u, &to, bytes, size);
    }
}
