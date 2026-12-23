/*
 * test_gateway.c - what is said to a router and read of its answers
 * (src/standalone/gateway.c): as several of them write, and as nobody should.
 * No sockets; tools/test_router.sh has a whole house.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "gateway.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void pmp(void) {
    uint8_t b[12], ip[4];
    int outside = 0;
    uint32_t seconds = 0;
    assert(ohb_pmp_ask_address(b) == 2 && !b[0] && !b[1]);
    assert(ohb_pmp_ask_port(b, 1996, 0x1234, 3600) == 12 && !memcmp(b, "\0\1\0\0\7\314\22\64\0\0\16\20", 12));
    static const uint8_t yes[16] = { 0, 129, 0, 0, 1, 2, 3, 4, 7, 204, 0x12, 0x34, 0, 0, 14, 16 };
    assert(ohb_pmp_port(yes, 16, 1996, &outside, &seconds) && outside == 0x1234 && seconds == 3600);
    assert(!ohb_pmp_port(yes, 15, 1996, &outside, &seconds) && !ohb_pmp_port(yes, 16, 1997, &outside, &seconds) && !ohb_pmp_port(NULL, 0, 1996, &outside, &seconds));
    uint8_t no[16];
    memcpy(no, yes, 16), no[3] = 2;                      /* not allowed */
    assert(!ohb_pmp_port(no, 16, 1996, &outside, &seconds));
    static const uint8_t address[12] = { 0, 128, 0, 0, 0, 0, 0, 9, 203, 0, 113, 5 };
    assert(ohb_pmp_address(address, 12, ip) && !memcmp(ip, address + 8, 4) && !ohb_pmp_address(address, 11, ip) && !ohb_pmp_address(yes, 16, ip));
}
static void numbers(void) {
    uint8_t a[4];
    assert(ohb_ip4("192.168.1.20", a) == 12 && a[0] == 192 && a[3] == 20 && ohb_ip4("1.2.3.4:80", a) == 7);
    assert(!ohb_ip4("", a) && !ohb_ip4("1.2.3", a) && !ohb_ip4("1.2..4", a) && !ohb_ip4("256.1.1.1", a) && !ohb_ip4("router", a) && !ohb_ip4("1.2.3.99999999999999", a) && !ohb_ip4(".1.2.3", a));
    static const uint8_t house[][4] = { { 10, 1, 2, 3 }, { 172, 16, 0, 1 }, { 172, 31, 9, 9 }, { 192, 168, 0, 1 }, { 100, 64, 0, 1 }, { 100, 127, 1, 1 }, { 169, 254, 1, 1 }, { 127, 0, 0, 1 }, { 0, 0, 0, 0 }, { 239, 1, 1, 1 } };
    static const uint8_t known[][4] = { { 5, 5, 5, 2 }, { 172, 15, 0, 1 }, { 172, 32, 0, 1 }, { 100, 63, 1, 1 }, { 100, 128, 1, 1 }, { 192, 169, 1, 1 }, { 203, 0, 113, 5 } };
    for (size_t i = 0; i < sizeof house / 4; i++) assert(!ohb_ip4_is_known(house[i]));
    for (size_t i = 0; i < sizeof known / 4; i++) assert(ohb_ip4_is_known(known[i]));
}

static const char k_found[] = "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=120\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nUSN: uuid:1::urn\r\nEXT:\r\nSERVER: a router\r\n"
                              "LOCATION: http://192.168.1.1:5000/rootDesc.xml\r\nBOOTID.UPNP.ORG: 7\r\n\r\n";
static const char k_describes[] = "<?xml version=\"1.0\"?>\n<root xmlns=\"urn:schemas-upnp-org:device-1-0\"><URLBase>http://192.168.1.1:5000/</URLBase><device>"
    "<serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType><controlURL>/ctl/L3F</controlURL></service></serviceList><deviceList><device>\n"
    "<service><serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1</serviceType><controlURL>/ctl/CmnIfCfg</controlURL></service>"
    "<service>\n <serviceType> urn:schemas-upnp-org:service:WANIPConnection:2 </serviceType>\n <serviceId>x</serviceId>\n <controlURL>/ctl/IPConn</controlURL><SCPDURL>/WANIPCn.xml</SCPDURL></service>\n"
    "<service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType><controlURL>ppp?a=1&amp;b=2</controlURL></service>"
    "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>http://192.168.1.1:49152/upnp</controlURL></service>"
    "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>http://203.0.113.9/elsewhere</controlURL></service>"
    "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType></service>"
    "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1\"#x</serviceType><controlURL>/quote</controlURL></service>"
    "</device></deviceList></device></root>";
static const char k_pieces[] = "HTTP/1.1 500 Internal Server Error\r\nTransfer-Encoding: chunked\r\nContent-Type: text/xml\r\n\r\n"
    "1c\r\n<s:Envelope><s:Body><s:Fault\r\n3f;more=1\r\n><detail><UPnPError><errorCode>718</errorCode><errorDescription\r\n0\r\n\r\n";
static const char k_whole[] = "HTTP/1.0 200 OK\r\ncontent-length: 72\r\n\r\n<u:x><NewExternalIPAddress>203.0.113.5</NewExternalIPAddress><E></E></u>";

static void upnp(void) {
    char text[2048];
    OhbUrl u;
    OhbService s;
    for (int i = 0; i < 4; i++) { const int n = ohb_igd_seek(text, sizeof text, i); assert(n > 60 && (int)strlen(text) == n && strstr(text, "\r\nST: urn:schemas-upnp-org:") && !strcmp(text + n - 4, "\r\n\r\n")); }
    assert(!ohb_igd_seek(text, sizeof text, 4) && !ohb_igd_seek(text, 20, 0));
    assert(ohb_igd_found(k_found, &u) && u.ip[0] == 192 && u.ip[3] == 1 && u.port == 5000 && !strcmp(u.path, "/rootDesc.xml"));
    assert(ohb_igd_found("HTTP/1.1 200 OK\r\nst:urn:schemas-upnp-org:service:WANIPConnection:1\r\nlocation:http://10.0.0.1\r\n\r\n", &u) && u.port == 80 && !strcmp(u.path, "/"));
    static const char *const not_found[] = { "", "HTTP/1.1 200 OK\r\n\r\n", "NOTIFY * HTTP/1.1\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://10.0.0.1/\r\n\r\n",
        "HTTP/1.1 200 OK\r\nST: upnp:rootdevice\r\nLOCATION: http://10.0.0.1/\r\n\r\n", "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\nLOCATION: http://10.0.0.1/\r\n",
        "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://router.example/\r\n\r\n", "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://10.0.0.1:0/\r\n\r\n",
        "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://10.0.0.1:99999/\r\n\r\n", "HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLOCATION: http://10.0.0.1@far.example/\r\n\r\n" };
    for (size_t i = 0; i < sizeof not_found / sizeof *not_found; i++) assert(!ohb_igd_found(not_found[i], &u));

    ohb_igd_found(k_found, &u);
    assert(ohb_http_get(text, sizeof text, &u) && !strncmp(text, "GET /rootDesc.xml HTTP/1.1\r\nHost: 192.168.1.1:5000\r\n", 51) && !ohb_http_get(text, 30, &u));
    assert(ohb_igd_service(k_describes, 0, &u, &s) && !strcmp(s.type, "urn:schemas-upnp-org:service:WANIPConnection:2") && !strcmp(s.at.path, "/ctl/IPConn") && s.at.port == 5000);
    assert(ohb_igd_service(k_describes, 1, &u, &s) && !strcmp(s.type, "urn:schemas-upnp-org:service:WANPPPConnection:1") && !strcmp(s.at.path, "/ppp?a=1&b=2"));
    assert(ohb_igd_service(k_describes, 2, &u, &s) && s.at.port == 49152 && !strcmp(s.at.path, "/upnp"));
    assert(ohb_igd_service(k_describes, 3, &u, &s) && !strcmp(s.at.path, "/quote") && !strcmp(s.type, "urn:schemas-upnp-org:service:WANIPConnection:1"));   /* not the one on another machine, nor the one without an address */
    assert(!ohb_igd_service(k_describes, 4, &u, &s) && !ohb_igd_service("", 0, &u, &s));

    static const uint8_t me[4] = { 192, 168, 1, 20 };
    char arguments[640];
    ohb_igd_service(k_describes, 0, &u, &s);
    assert(ohb_igd_add(arguments, sizeof arguments, 1997, me, 1996, 3600) && strstr(arguments, "<NewExternalPort>1997</") && strstr(arguments, "<NewInternalPort>1996</") && strstr(arguments, ">192.168.1.20</") && strstr(arguments, ">3600</"));
    const int n = ohb_igd_call(text, sizeof text, &s, "AddPortMapping", arguments);
    assert(n > 0 && (int)strlen(text) == n && !strncmp(text, "POST /ctl/IPConn HTTP/1.1\r\n", 27) && strstr(text, "\r\nSOAPAction: \"urn:schemas-upnp-org:service:WANIPConnection:2#AddPortMapping\"\r\n"));
    assert(ohb_http_whole("HTTP/", 5) == 0 && atoi(strstr(text, "Content-Length: ") + 16) == (int)strlen(strstr(text, "\r\n\r\n") + 4));
    assert(!ohb_igd_call(text, 300, &s, "AddPortMapping", arguments) && !ohb_igd_add(arguments, 90, 1, me, 1, 1) && ohb_igd_delete(arguments, sizeof arguments, 1997) && strstr(arguments, ">1997</"));
}
static void http(void) {
    char b[1024], v[32];
    int status = 0;
    const size_t n = strlen(k_pieces), m = strlen(k_whole);
    for (size_t i = 0; i <= n; i++) memcpy(b, k_pieces, i), b[i] = 0, assert(ohb_http_whole(b, i) == (i >= n - 2));   /* the last line has nothing to say */
    assert(!strcmp(ohb_http_body(b, &status), "<s:Envelope><s:Body><s:Fault><detail><UPnPError><errorCode>718</errorCode><errorDescription") && status == 500);
    assert(ohb_igd_value(strstr(b, "<s:"), "errorCode", v, sizeof v) && !strcmp(v, "718"));
    for (size_t i = 0; i <= m; i++) memcpy(b, k_whole, i), b[i] = 0, assert(ohb_http_whole(b, i) == (i == m));
    const char *body = ohb_http_body(b, &status);
    assert(status == 200 && ohb_igd_value(body, "NewExternalIPAddress", v, sizeof v) && !strcmp(v, "203.0.113.5"));
    assert(ohb_igd_value(body, "E", v, sizeof v) && !v[0] && !ohb_igd_value(body, "Nothing", v, sizeof v) && !v[0] && ohb_igd_value(body, "NewExternalIPAddress", v, 4) && !strcmp(v, "203"));
    strcpy(b, "SSH-2.0-dropbear\r\n"), assert(ohb_http_whole(b, strlen(b)) == -1 && !ohb_http_body(b, &status));
    strcpy(b, "HTTP/1.1 200 OK\r\n\r\nto its end"), assert(ohb_http_whole(b, strlen(b)) == 0 && !strcmp(ohb_http_body(b, &status), "to its end"));
    strcpy(b, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\n"), assert(ohb_http_whole(b, strlen(b)) == -1);
}
/* Any letters anywhere, and cut off anywhere: nothing is read that is not there. */
static uint32_t g_r = 1;
static uint32_t rnd(uint32_t n) { return g_r ^= g_r << 13, g_r ^= g_r >> 17, g_r ^= g_r << 5, n ? g_r % n : 0; }
static void anything(int times) {
    static const char *const text[] = { k_found, k_describes, k_pieces, k_whole };
    static const char odd[] = "<>/:&;.\r\n\0 0189afAF%\"'";
    for (int i = 0; i < times; i++) {
        const char *from = text[rnd(4)];
        const size_t n = rnd(8) ? strlen(from) : rnd((uint32_t)strlen(from) + 1);
        char *b = (char *)malloc(n + 1), v[24];          /* no longer than it is, for the sanitizer */
        memcpy(b, from, n), b[n] = 0;
        for (uint32_t k = rnd(6); k-- && n;) b[rnd((uint32_t)n)] = rnd(2) ? odd[rnd(sizeof odd)] : (char)rnd(256);
        OhbUrl u = { { 192, 168, 1, 1 }, 80, "/" };
        OhbService s;
        int status;
        uint8_t ip[4];
        (void)ohb_igd_found(b, &u), (void)ohb_ip4(b, ip), (void)ohb_http_whole(b, n);
        for (int k = 0; k < 9 && ohb_igd_service(b, k, &u, &s); k++) assert(s.at.port > 0 && s.at.port < 65536 && s.at.path[0] == '/' && !strpbrk(s.at.path, "\r\n <") && !strpbrk(s.type, "\r\n\" <"));
        (void)ohb_igd_value(b, "NewExternalIPAddress", v, sizeof v), (void)ohb_igd_value(b, "errorCode", v, 1);
        const char *body = ohb_http_body(b, &status);
        if (body) assert(body >= b && strlen(body) <= n), (void)ohb_igd_value(body, "errorCode", v, sizeof v);
        free(b);
    }
}

int main(void) {
    pmp(), numbers(), upnp(), http(), anything(50000);
    puts("gateway: ok");
    return 0;
}
