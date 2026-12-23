/* gateway.c - see gateway.h */
#include "gateway.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- NAT-PMP ------------------------------------------------------------ */
int ohb_pmp_ask_address(uint8_t out[2]) { return out[0] = out[1] = 0, 2; }
int ohb_pmp_ask_port(uint8_t out[12], int inside, int outside, uint32_t seconds) {
    const uint8_t b[12] = { 0, 1 /* UDP */, 0, 0, (uint8_t)(inside >> 8), (uint8_t)inside, (uint8_t)(outside >> 8), (uint8_t)outside,
                            (uint8_t)(seconds >> 24), (uint8_t)(seconds >> 16), (uint8_t)(seconds >> 8), (uint8_t)seconds };
    return memcpy(out, b, 12), 12;
}
int ohb_pmp_address(const uint8_t *b, size_t n, uint8_t out[4]) {
    if (n < 12 || b[0] || b[1] != 128 || b[2] || b[3]) return 0;
    return memcpy(out, b + 8, 4), 1;
}
int ohb_pmp_port(const uint8_t *b, size_t n, int inside, int *outside, uint32_t *seconds) {
    if (n < 16 || b[0] || b[1] != 129 || b[2] || b[3] || (b[8] << 8 | b[9]) != inside) return 0;
    *outside = b[10] << 8 | b[11], *seconds = (uint32_t)b[12] << 24 | (uint32_t)b[13] << 16 | (uint32_t)b[14] << 8 | b[15];
    return *outside > 0;
}

/* ---- words -------------------------------------------------------------- */
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int begins(const char *s, const char *with) {     /* whatever the letters' size */
    for (; *with; s++, with++) if (low(*s) != low(*with)) return 0;
    return 1;
}
static const char *find(const char *s, const char *end, const char *what) {
    const size_t n = strlen(what);
    for (; s < end && (size_t)(end - s) >= n; s++) if (!memcmp(s, what, n)) return s;
    return NULL;
}
static int number(const char *s, int most) {             /* only digits, and no more than that; or -1 */
    int n = 0, i = 0;
    for (; s[i] >= '0' && s[i] <= '9'; i++) if ((n = n * 10 + s[i] - '0') > most) return -1;
    return i ? n : -1;
}
int ohb_ip4(const char *s, uint8_t out[4]) {
    const char *at = s;
    for (int i = 0; i < 4; i++) {
        const int n = number(at, 255);
        if (n < 0 || (i && at == s)) return 0;
        out[i] = (uint8_t)n;
        while (*at >= '0' && *at <= '9') at++;
        if (i < 3 && *at++ != '.') return 0;
    }
    return (int)(at - s);
}
int ohb_ip4_is_known(const uint8_t a[4]) {
    return !(a[0] == 0 || a[0] == 10 || a[0] == 127 || a[0] >= 224 || (a[0] == 100 && (a[1] & 0xC0) == 64) || (a[0] == 169 && a[1] == 254) || (a[0] == 172 && (a[1] & 0xF0) == 16) ||
             (a[0] == 192 && a[1] == 168));
}
/* "http://192.168.1.1:5000/a/b", up to where a word ends. Names are not looked up: a router has a number. */
static int url(const char *s, OhbUrl *out) {
    size_t n = 0;
    memset(out, 0, sizeof *out);
    if (!begins(s, "http://")) return 0;
    s += 7;
    const int ip = ohb_ip4(s, out->ip);
    if (!ip) return 0;
    s += ip, out->port = 80;
    if (*s == ':') {
        out->port = number(++s, 65535);
        if (out->port < 1) return 0;
        while (*s >= '0' && *s <= '9') s++;
    }
    if (*s && *s != '/' && *s != '<' && *s != ' ' && *s != '\r' && *s != '\n') return 0;
    if (*s != '/') out->path[n++] = '/';
    for (; *s > ' ' && *s < 127 && *s != '<'; s++) {
        if (n + 1 >= sizeof out->path) return 0;
        out->path[n++] = *s;
        if (begins(s, "&amp;")) s += 4;                  /* an & that stands in XML */
    }
    return 1;
}
/* A line of HTTP's heads: what stands behind the name, or NULL. */
static const char *head(const char *b, const char *name) {
    const char *s = strstr(b, "\r\n"), *end = strstr(b, "\r\n\r\n");
    for (; s && (!end || s < end); s = strstr(s + 2, "\r\n")) {
        const char *at = s + 2 + strlen(name);
        if (!begins(s + 2, name) || *at != ':') continue;
        for (at++; *at == ' ' || *at == '\t'; at++) {}
        return at;
    }
    return NULL;
}

/* ---- HTTP --------------------------------------------------------------- */
int ohb_http_get(char *out, size_t room, const OhbUrl *u) {
    const int n = snprintf(out, room, "GET %s HTTP/1.1\r\nHost: %d.%d.%d.%d:%d\r\nConnection: close\r\nUser-Agent: OpenHellbender UPnP/1.1\r\n\r\n", u->path, u->ip[0], u->ip[1], u->ip[2], u->ip[3], u->port);
    return n > 0 && (size_t)n < room ? n : 0;
}
static int in_pieces(const char *b) { const char *s = head(b, "Transfer-Encoding"); return s && begins(s, "chunked"); }
/* A piece's size, in sixteens, and where it begins; -1: that is not all of it yet, -2: it is none. */
static long piece(const char **at, const char *end) {
    const char *s = *at;
    long n = 0;
    int digits = 0;
    for (; s < end; s++, digits++) {
        const char c = low(*s);
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) break;
        if ((n = n * 16 + d) > 1 << 24) return -2;
    }
    const char *line = find(s, end, "\r\n");
    if (!line) return end - *at > 64 ? -2 : -1;
    return digits ? *at = line + 2, n : -2;
}
int ohb_http_whole(const char *b, size_t n) {
    const char *end = b + n, *body = strstr(b, "\r\n\r\n");
    if (n >= 5 && !begins(b, "HTTP/")) return -1;
    if (!body) return 0;
    body += 4;
    if (in_pieces(b)) {
        for (long size; (size = piece(&body, end)) != 0; body += size + 2) {
            if (size == -2) return -1;
            if (size < 0 || end - body < size + 2) return 0;
        }
        return 1;
    }
    const char *size = head(b, "Content-Length");
    const int length = size ? number(size, 1 << 24) : -1;
    return length >= 0 && end - body >= length;
}
char *ohb_http_body(char *b, int *status) {
    char *body = strstr(b, "\r\n\r\n");
    if (!begins(b, "HTTP/") || !body) return NULL;
    const char *code = strchr(b, ' ');
    *status = code && code < body ? number(code + 1, 999) : -1;
    body += 4;
    if (in_pieces(b)) {
        const char *at = body, *end = body + strlen(body);
        char *to = body;
        for (long size; (size = piece(&at, end)) > 0; at += size, at += at + 2 <= end ? 2 : 0) {
            if (size > end - at) size = (long)(end - at);
            memmove(to, at, (size_t)size), to += size;
        }
        *to = 0;
    }
    return body;
}

/* ---- UPnP --------------------------------------------------------------- */
int ohb_igd_seek(char *out, size_t room, int which) {
    static const char *const kind[] = { "device:InternetGatewayDevice:1", "device:InternetGatewayDevice:2", "service:WANIPConnection:1", "service:WANPPPConnection:1" };
    if (which < 0 || which >= (int)(sizeof kind / sizeof *kind)) return 0;
    const int n = snprintf(out, room, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: urn:schemas-upnp-org:%s\r\n\r\n", kind[which]);
    return n > 0 && (size_t)n < room ? n : 0;
}
int ohb_igd_found(const char *answer, OhbUrl *out) {
    const char *kind = head(answer, "ST"), *at = head(answer, "Location");
    if (!begins(answer, "HTTP/1.") || !kind || !at || !begins(kind, "urn:schemas-upnp-org:")) return 0;
    kind += 21;
    return (begins(kind, "device:InternetGatewayDevice:") || begins(kind, "service:WANIPConnection:") || begins(kind, "service:WANPPPConnection:")) && url(at, out);
}
/* What stands between <name> and </name>, in a part of it. */
static const char *between(const char *s, const char *end, const char *name, const char **to) {
    char tag[80];
    const size_t n = strlen(name);
    if (n + 4 > sizeof tag) return NULL;
    snprintf(tag, sizeof tag, "<%s>", name);
    s = find(s, end, tag);
    if (!s) return NULL;
    s += n + 2, snprintf(tag, sizeof tag, "</%s>", name), *to = find(s, end, tag);
    return *to ? s : NULL;
}
static const char *past_spaces(const char *s) { while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++; return s; }
int ohb_igd_service(const char *xml, int i, const OhbUrl *from, OhbService *out) {
    const char *const end = xml + strlen(xml), *to, *service;
    for (const char *s = xml; (service = between(s, end, "service", &to)); s = to) {
        const char *type_to, *url_to, *type = between(service, to, "serviceType", &type_to), *at = between(service, to, "controlURL", &url_to);
        size_t n = 0;
        if (!type || !at) continue;
        type = past_spaces(type), at = past_spaces(at);
        if (!begins(type, "urn:schemas-upnp-org:service:WANIPConnection:") && !begins(type, "urn:schemas-upnp-org:service:WANPPPConnection:")) continue;
        memset(out, 0, sizeof *out);
        while (type + n < type_to && n + 1 < sizeof out->type && ((low(type[n]) >= 'a' && low(type[n]) <= 'z') || (type[n] >= '0' && type[n] <= '9') || strchr(":-._", type[n]))) out->type[n] = type[n], n++;
        /* All of it, or only a path: that is on the machine that the description came from, and nothing is asked of any other. */
        char whole[320];
        if (begins(at, "http://")) n = (size_t)snprintf(whole, sizeof whole, "%.*s", (int)(url_to - at < 300 ? url_to - at : 300), at);
        else n = (size_t)snprintf(whole, sizeof whole, "http://%d.%d.%d.%d:%d%s%.*s", from->ip[0], from->ip[1], from->ip[2], from->ip[3], from->port, *at == '/' ? "" : "/", (int)(url_to - at < 256 ? url_to - at : 256), at);
        if (n >= sizeof whole || !url(whole, &out->at) || memcmp(out->at.ip, from->ip, 4)) continue;
        if (!i--) return 1;
    }
    return 0;
}
int ohb_igd_add(char *out, size_t room, int outside, const uint8_t to[4], int inside, uint32_t seconds) {
    const int n = snprintf(out, room, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>%d</NewInternalPort>"
                           "<NewInternalClient>%d.%d.%d.%d</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>OpenHellbender</NewPortMappingDescription>"
                           "<NewLeaseDuration>%u</NewLeaseDuration>", outside, inside, to[0], to[1], to[2], to[3], (unsigned)seconds);
    return n > 0 && (size_t)n < room ? n : 0;
}
int ohb_igd_delete(char *out, size_t room, int outside) {
    const int n = snprintf(out, room, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>", outside);
    return n > 0 && (size_t)n < room ? n : 0;
}
int ohb_igd_call(char *out, size_t room, const OhbService *s, const char *action, const char *arguments) {
    static const char before[] = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>";
    static const char after[] = "</s:Body></s:Envelope>\r\n";
    const OhbUrl *u = &s->at;
    const size_t length = strlen(before) + strlen(after) + strlen("<u: xmlns:u=\"\"></u:>") + 2 * strlen(action) + strlen(s->type) + strlen(arguments);
    const int n = snprintf(out, room, "POST %s HTTP/1.1\r\nHost: %d.%d.%d.%d:%d\r\nConnection: close\r\nUser-Agent: OpenHellbender UPnP/1.1\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n"
                           "Content-Length: %u\r\nSOAPAction: \"%s#%s\"\r\n\r\n%s<u:%s xmlns:u=\"%s\">%s</u:%s>%s",
                           u->path, u->ip[0], u->ip[1], u->ip[2], u->ip[3], u->port, (unsigned)length, s->type, action, before, action, s->type, arguments, action, after);
    return n > 0 && (size_t)n < room ? n : 0;
}
int ohb_igd_value(const char *xml, const char *name, char *out, size_t size) {
    const size_t n = strlen(name);
    if (size) out[0] = 0;
    for (const char *s = strchr(xml, '<'); s; s = strchr(s + 1, '<')) {
        const char *at = s + 1;
        size_t k = 0;
        while ((at[k] >= 'a' && at[k] <= 'z') || (at[k] >= 'A' && at[k] <= 'Z')) k++;
        if (at[k] == ':') at += k + 1;                   /* a name before the name */
        if (strncmp(at, name, n) || (at[n] != '>' && at[n] != ' ')) continue;
        at = strchr(at, '>');
        if (!at) return 0;
        at = past_spaces(at + 1);
        for (k = 0; at[k] && at[k] != '<' && at[k] > ' ' && k + 1 < size; k++) out[k] = at[k];
        if (size) out[k] = 0;
        return 1;
    }
    return 0;
}
