/*
 * sockets.h - the system's sockets under the same names on Windows and
 * elsewhere, for udp.c and router.c alone: before SDL and all else, since
 * Windows' headers have words of their own.
 */
#ifndef OHB_SOCKETS_H
#define OHB_SOCKETS_H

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
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Socket;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif

/* 0: there is no network at all. */
static inline int sockets_on(void) {
#ifdef _WIN32
    static int on;
    WSADATA d;
    if (!on && WSAStartup(MAKEWORD(2, 2), &d)) return 0;
    on = 1;
#endif
    return 1;
}
#ifdef _WIN32
static inline int socket_error(void) { return WSAGetLastError(); }
static inline int is_nothing_there(void) { return socket_error() == WSAEWOULDBLOCK; }
static inline int is_under_way(void) { return socket_error() == WSAEWOULDBLOCK; }
static inline int is_no_ipv4(void) { return socket_error() == WSAEAFNOSUPPORT; }
#else
static inline int socket_error(void) { return errno; }
static inline int is_nothing_there(void) { return errno == EAGAIN || errno == EWOULDBLOCK; }
static inline int is_under_way(void) { return errno == EINPROGRESS; }
static inline int is_no_ipv4(void) { return errno == EAFNOSUPPORT; }
#endif
/* It never waits: 0 when that cannot be. */
static inline int socket_never_waits(Socket s) {
#ifdef _WIN32
    u_long busy = 1;
    return !ioctlsocket(s, FIONBIO, &busy);
#else
    return !fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
}

#endif
