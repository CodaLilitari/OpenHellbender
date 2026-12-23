#!/bin/bash
# test_router.sh PROGRAM GAME [pmp|upnp|both|none|behind|taken|odd ...]: a house, its router and somebody far away, each a
# network namespace of this machine. A program in the house keeps a game open with --serve and --internet, and another one far
# away joins it by the router's address. The router is miniupnpd, which many real ones have, with nft; so this is for Linux,
# as root, with the packages iproute2, miniupnpd and nftables. Nothing of it leaves the machine. HOUSE=PROGRAM is another
# one for the house, such as a script that starts the Windows one under Wine with the options that it gets.
#
#   pmp, upnp, both   the router speaks that
#   none              it speaks neither: nobody can come in, and the program says so
#   behind            its own address is no public one
#   taken             somebody else in the house has the port already
#   odd               another router, made up: it opens ports only for ever, answers in pieces and does not hang up
P=$1 G=$2; shift 2
H=192.168.77 FAR=5.5.5 ROUTER=5.5.5.2; D=$(mktemp -d); failed=0
in_() { ip netns exec "ohbt-$1" "${@:2}"; }
clean() { for n in house router far; do ip netns pids ohbt-$n 2>/dev/null | xargs -r kill -9 2>/dev/null; ip netns del ohbt-$n 2>/dev/null; done; }
trap 'clean; [ "$KEEP" ] && cp -a "$D" "$KEEP"; rm -rf "$D"' EXIT
check() { if eval "$2"; then echo "  ok: $1"; else echo "  FAILED: $1"; failed=1; fi; }
build() { # the router's address outside, natpmp, upnp, and whether one may ask for another
  clean 2>/dev/null
  for n in house router far; do ip netns add ohbt-$n; in_ $n ip link set lo up; done
  ip link add ohbt-h type veth peer name ohbt-i; ip link add ohbt-o type veth peer name ohbt-f
  ip link set ohbt-h netns ohbt-house; ip link set ohbt-i netns ohbt-router; ip link set ohbt-o netns ohbt-router; ip link set ohbt-f netns ohbt-far
  in_ house ip addr add $H.5/24 brd + dev ohbt-h; in_ house ip link set ohbt-h up; in_ house ip route add default via $H.1
  in_ router ip addr add $H.1/24 brd + dev ohbt-i; in_ router ip link set ohbt-i up
  in_ router ip addr add "$1/24" brd + dev ohbt-o; in_ router ip link set ohbt-o up
  in_ far ip addr add "${1%.*}.9/24" brd + dev ohbt-f; in_ far ip link set ohbt-f up
  in_ router sh -c 'echo 1 > /proc/sys/net/ipv4/ip_forward'
  in_ router nft -f - <<X
table inet filter {
  chain forward { type filter hook forward priority 0; policy drop;
    ct state established,related accept
    iifname "ohbt-i" accept
    jump miniupnpd
  }
  chain miniupnpd { }
  chain prerouting { type nat hook prerouting priority -100; policy accept; jump prerouting_miniupnpd; }
  chain postrouting { type nat hook postrouting priority 100; policy accept; jump postrouting_miniupnpd; oifname "ohbt-o" masquerade; }
  chain prerouting_miniupnpd { }
  chain postrouting_miniupnpd { }
}
X
  cat > "$D/router.conf" <<X
ext_ifname=ohbt-o
listening_ip=ohbt-i
port=0
enable_natpmp=$2
enable_pcp_pmp=$2
enable_upnp=$3
secure_mode=${4:-yes}
system_uptime=yes
uuid=680b4711-00ae-4055-9351-0b80214a326b
upnp_table_name=filter
upnp_nat_table_name=filter
upnp_forward_chain=miniupnpd
upnp_nat_chain=prerouting_miniupnpd
upnp_nat_postrouting_chain=postrouting_miniupnpd
allow 1024-65535 $H.0/24 1024-65535
deny 0-65535 0.0.0.0/0 0-65535
X
  if [ "$2$3" != nono ]; then in_ router miniupnpd -d -f "$D/router.conf" -P "$D/router.pid" > "$D/router.log" 2>&1 & sleep 1.5; fi
}
odd() { # it writes down what it has opened
  cat > "$D/odd.py" <<X
import http.server, re, socket, struct, threading
K = "urn:schemas-upnp-org:service:WANPPPConnection:1"
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def says(self, code, text):
        self.send_response(code); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
        for i in range(0, len(text), 50): p = text[i:i + 50].encode(); self.wfile.write(b"%x\r\n%s\r\n" % (len(p), p))
        self.wfile.write(b"0\r\n\r\n"); self.wfile.flush()
    def do_GET(self): self.says(200, "<root><service><serviceType>%s</serviceType><controlURL>upnp/control?ppp</controlURL></service></root>" % K)
    def do_POST(self):
        b = self.rfile.read(int(self.headers["Content-Length"])).decode(); what = self.headers["SOAPAction"].strip('"').split("#")[1]; v = lambda n: re.search("<%s>(.*?)</" % n, b).group(1)
        if self.path != "/upnp/control?ppp": return self.says(404, "?")
        if what == "GetExternalIPAddress": return self.says(200, "<x:Body><NewExternalIPAddress>$ROUTER</NewExternalIPAddress></x:Body>")
        if what == "AddPortMapping" and v("NewLeaseDuration") != "0": return self.says(500, "<UPnPError><errorCode>725</errorCode></UPnPError>")
        print(what, v("NewExternalPort"), v("NewInternalClient") if what == "AddPortMapping" else "", flush=True); self.says(200, "<x:Body></x:Body>")
threading.Thread(target=http.server.ThreadingHTTPServer(("$H.1", 49000), H).serve_forever, daemon=True).start()
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("", 1900))
s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton("239.255.255.250") + socket.inet_aton("$H.1"))
while True:
    b, who = s.recvfrom(2048)
    if b"WANPPPConnection:1" in b: s.sendto(("HTTP/1.1 200 OK\r\nst:%s\r\nLocation:http://$H.1:49000/igd.xml\r\n\r\n" % K).encode(), who)
X
  in_ router python3 -I "$D/odd.py" > "$D/odd.log" 2>&1 & sleep 1
}
way() { in_ router nft list chain inet filter prerouting_miniupnpd | grep -o "dport [0-9]* .*" | sed 's/ comment.*//'; }
serve() { SDL_VIDEODRIVER=dummy in_ house timeout -s INT 60 "${HOUSE:-$P}" --game "$G" --serve "From the house" --bots 2 --internet --run 16 > "$D/house.log" 2>&1 & S=$!; }
house() { tr -d '\r' < "$D/house.log"; }
joins() { SDL_VIDEODRIVER=offscreen in_ far timeout 40 "$P" --game "$G" --join "$1" --run 4 --name Far --autopilot > "$D/far.log" 2>&1; }
ends() { [ "$HOUSE" ] || kill -INT $(ip netns pids ohbt-house) 2>/dev/null; wait $S 2>/dev/null; sleep 0.5; }   # as with Ctrl+C, or when its time is over
until_says() { for i in $(seq 150); do grep -q "$1" "$D/house.log" && return 0; sleep 0.1; done; return 1; }

for c in "${@:-both}"; do
  echo "$c:"
  case $c in
  pmp|upnp|both)
    build $ROUTER $([ $c = upnp ] && echo no || echo yes) $([ $c = pmp ] && echo no || echo yes)
    serve; until_says "From the internet"; house | sed 's/^/  /' | head -4; echo "  the router: $(way)"
    check "the address is the router's" 'house | grep -q "From the internet: '$ROUTER'\$"'
    joins $ROUTER; tail -n 1 "$D/far.log" | sed 's/^/  /'
    check "somebody far away has flown there" 'grep -q "Far is here" "$D/house.log" && grep -q " 0 times not the same" "$D/far.log"'
    ends; check "the router has its port back" '[ -z "$(way)" ]';;
  none)
    build $ROUTER no no; serve; until_says "by itself"; joins $ROUTER; tail -n 1 "$D/house.log" "$D/far.log" | sed 's/^/  /'
    check "it says that nobody can come in" 'grep -q "lets nobody in by itself" "$D/house.log"'
    check "nobody came in" '! grep -q "Far is here" "$D/house.log" && grep -q "Nobody answers" "$D/far.log"'; ends;;
  behind)
    build 100.64.1.2 yes yes; serve; until_says "another one"; tail -n 1 "$D/house.log" | sed 's/^/  /'
    check "it says so" 'grep -q "behind another one" "$D/house.log"'; ends;;
  taken)
    build $ROUTER no yes no
    in_ house ip addr add $H.6/24 dev ohbt-h; in_ house upnpc -m $H.6 -a $H.6 1996 1996 udp > "$D/other.log" 2>&1
    serve; until_says "From the internet"; tail -n 1 "$D/house.log" | sed 's/^/  /'; way | sed 's/^/  the router: /'
    check "it got the next port" 'house | grep -q "From the internet: '$ROUTER':1997\$"'
    joins $ROUTER:1997; check "and one can come in there" 'grep -q "Far is here" "$D/house.log" && grep -q " 0 times not the same" "$D/far.log"'
    ends; check "only its own is gone" 'way | grep -q "dport 1996" && ! way | grep -q "dport 1997"';;
  odd)
    build $ROUTER no no; odd; serve; until_says "From the internet"; house | tail -n 1 | sed 's/^/  /'
    check "it has opened the port" 'house | grep -q "From the internet: '$ROUTER'\$" && grep -q "AddPortMapping 1996 '$H.5'" "$D/odd.log"'
    ends; check "and closed it" 'tail -n 1 "$D/odd.log" | grep -q "DeletePortMapping 1996"';;
  esac
done
exit $failed
