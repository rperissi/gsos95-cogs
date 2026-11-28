# Nachgebildete CoGS-Karte (Register + Rahmenprotokoll laut CoGS Technical Reference)
# Nutzt dieselbe Net-Klasse wie w5100sim (dns, pages, requests, log).
import struct

class CoGS:
    def __init__(s, net, link=2, wifi=True):
        s.net = net; s.link = link; s.wifi = wifi
        s.rx = bytearray(); s.inb = bytearray()
        s.socks = {}
        s.certbad = set()          # Rechner mit ungueltigem Zertifikat
        # network tools (doscogs.inc)
        s.icmp = True              # False: the card answers ICMP_PING with UNSUPPORTED
        s.noecho = set()           # addresses that drop ICMP echoes
        s.filtered = set()         # (address, port) that never answer a connect
        s.silent = set()           # (address, port): TCP_PING gets no reply frame at all
        s.waiting = 0              # status reads since such a probe (tests move the clock on)
        s.more = {}                # host -> further addresses RESOLVE returns
        s.routes = {}              # host -> hops before the target (None = no answer)
        s.rtt = [24, 23, 26, 25]   # round trip times handed out in turn
        s.nrtt = 0
        s.mac = bytes(6); s.dns2 = bytes(4); s.gsip = None
        s.after = {}               # op -> (count, function): called after that many of op
        s.hook = None              # called with every op (tests skip PING's one second wait with it)
        s.seen = {}
        # the panel (cogspanel.inc)
        s.ssid = b'Labor' if wifi else b''      # the network the card is on
        s.rssi = 0xC8
        s.nets = [(-48, 1, b'Labor'), (-71, 1, b'Gast'), (-83, 0, b'Cafe offen')]
        s.psk = {b'Labor': b'geheim', b'Gast': b'gast1234'}   # what each secured network wants
        s.saved = None             # (ssid, password) of the last WIFI_SAVE
        s.joins = []
        s.scanbusy = 0             # this many scans answer BUSY first
        s.mounts = {}              # unit -> URL
        s.ltime = (1, 1, 0)        # LOCALTIME: valid, auto, seconds since 1904 (local)
        # the card's address record (CARDCFG_GET $68 / CARDCFG_SET $67), 22 bytes:
        # mode (0 DHCP), ip, mask, gateway, dns1, dns2, boot menu
        s.cfg = bytearray(22)
        s.cfgsets = []             # every record a CARDCFG_SET brought
        s.dhcp = (bytes([192, 168, 2, 77]), bytes([255, 255, 255, 0]), bytes([192, 168, 2, 1]))
        s.nocfg = False            # True: firmware without the record (UNSUPPORTED)
        # the byte stream (STREAM_OPEN $70 / READ $71 / CLOSE $72) and the web engine behind
        # "card:/e/..." (cwwin.inc). s.web is called with what follows "card:" and returns the
        # engine's answer; None is a card without the engine (the open is refused)
        s.web = None
        s.stream = None            # bytes still to read
        s.streams = []             # every address a STREAM_OPEN brought
        s.reads = 0
        s.stall = 0                # this many reads of each stream come back empty first
        s.stalled = 0
        s.cut = None               # a stream ends after this many bytes (the engine stopped)
    def ip4(s, host):
        ip = s.net.dns.get(host)
        if ip is None and host.replace('.', '').isdigit(): ip = host
        return None if ip is None else bytes(int(x) for x in ip.split('.'))
    def ms(s):
        v = s.rtt[s.nrtt % len(s.rtt)]; s.nrtt += 1
        return struct.pack('<H', v)
    def frame(s, op, payload=b''):
        s.rx += bytes([op, len(payload) & 0xFF, len(payload) >> 8]) + payload
    # ---- Register ($C0n0..F) ----
    def io_rd(s, r):
        r &= 15
        if r == 0:
            if not s.rx: return 0
            b = s.rx[0]; del s.rx[0]; return b
        if r == 1:
            if s.waiting and not s.rx: s.waiting += 1
            return (0x80 if s.rx else 0) | 0x40 | (0x10 if s.link == 2 else 0)
        if r == 5: return 0xA2
        if r == 6: return 0x04
        return 0
    def io_wr(s, r, v):
        r &= 15; v &= 0xFF
        if r == 4:
            if v & 4: s.rx = bytearray()
            if v & 8: s.inb = bytearray()
            return
        if r == 0:
            s.inb.append(v); s.parse()
    def parse(s):
        while len(s.inb) >= 3:
            op = s.inb[0]; n = s.inb[1] | s.inb[2] << 8
            if len(s.inb) < 3 + n: return
            p = bytes(s.inb[3:3 + n]); del s.inb[:3 + n]
            s.cmd(op, p)
    def cmd(s, op, p):
        s.net.log.append(('cogs', op))
        s.seen[op] = s.seen.get(op, 0) + 1
        if s.hook: s.hook(op)
        if op in s.after and s.seen[op] == s.after[op][0]: s.after[op][1]()
        if op == 0x00: s.frame(0x80, bytes([1, 31, 4, 0xFF]))
        elif op == 0x08:
            ip, sub, gw = s.dhcp; d1 = gw; d2 = s.dns2
            if s.cfg[0]:               # a fixed address: the record's own, as the card applies it
                ip, sub, gw, d1, d2 = (bytes(s.cfg[1 + 4 * i:5 + 4 * i]) for i in range(5))
            ssid = s.ssid
            ll = bytes(6) if s.gsip is None else bytes([1, 0]) + s.gsip
            s.frame(0x88, bytes([s.link]) + ip + sub + gw + d1 + d2 + s.mac + bytes([s.rssi if ssid else 0, len(ssid)]) + ssid + ll)
        elif op == 0x68 and not s.nocfg:   # CARDCFG_GET
            s.frame(0xE8, bytes([0]) + bytes(s.cfg))
        elif op == 0x67 and not s.nocfg:   # CARDCFG_SET
            if len(p) != 22: s.frame(0xE7, bytes([9])); return
            s.cfg = bytearray(p); s.cfgsets.append(bytes(p)); s.frame(0xE7, bytes([0]))
        elif op == 0x01:
            s.frame(0x81, bytes([s.link, 192, 168, 2, 77, s.rssi]) + struct.pack('<H', 212) + bytes([len(s.socks)]))
        elif op == 0x02:            # WIFI_SCAN
            if s.scanbusy: s.scanbusy -= 1; s.frame(0x93, bytes([0xFF, 15, 0])); return
            s.frame(0x82, bytes([len(s.nets)]) + b''.join(bytes([r & 0xFF, a, len(n)]) + n for r, a, n in s.nets))
        elif op in (0x03, 0x04):    # WIFI_JOIN / WIFI_SAVE: ssid_len, ssid, psk_len, psk
            ssid = p[1:1 + p[0]]; psk = p[2 + p[0]:2 + p[0] + p[1 + p[0]]]
            if len(p) != 2 + len(ssid) + len(psk): s.frame(0x93, bytes([0xFF, 9, 0])); return
            if op == 0x04: s.saved = (ssid, psk); s.frame(0x84, bytes([0])); return
            s.joins.append((ssid, psk))
            net = [x for x in s.nets if x[2] == ssid]
            if net and (net[0][1] == 0 or s.psk.get(ssid) == psk):
                s.ssid = ssid; s.rssi = net[0][0] & 0xFF; s.link = 2; s.frame(0x83, bytes([0]))
            else:
                s.ssid = b''; s.link = 0; s.frame(0x83, bytes([1]))
        elif op == 0x0F:            # LOCALTIME
            s.frame(0x8F, bytes([s.ltime[0], s.ltime[1]]) + struct.pack('<I', s.ltime[2]))
        elif op == 0x56:            # VOL_MOUNT_GET: unit
            u = p[0]
            if not 1 <= u <= 8: s.frame(0xD6, bytes([9, u, 0])); return
            url = s.mounts.get(u, b'')
            s.frame(0xD6, bytes([0, u, len(url)]) + url)
        elif op == 0x0B:
            host = p.decode(); ip = s.net.dns.get(host)
            s.net.log.append(('cresolve', host))
            if ip is None and host.replace('.', '').isdigit(): ip = host
            if ip:
                al = [ip] + s.more.get(host, [])
                s.frame(0x8B, bytes([0, len(al)]) + b''.join(bytes(int(x) for x in a.split('.')) for a in al))
            else: s.frame(0x8B, bytes([2, 0]))
        elif op == 0x0C:            # TCP_PING: port, host
            port = p[0] | p[1] << 8; host = p[2:].decode(); ip = s.ip4(host)
            s.net.log.append(('ctcpping', host, port))
            dot = None if ip is None else '.'.join(str(x) for x in ip)
            if ip is None: s.frame(0x8C, bytes([2, 0, 0, 0, 0, 0, 0]))
            elif (dot, port) in s.silent: s.waiting = 1
            elif (dot, port) in s.filtered: s.frame(0x8C, bytes([3, 0, 0]) + ip)
            elif any(k[0] == dot and k[1] == port for k in s.net.pages): s.frame(0x8C, bytes([0]) + s.ms() + ip)
            else: s.frame(0x8C, bytes([4, 0, 0]) + ip)
        elif op == 0x0D:            # ICMP_PING: host
            host = p.decode(); ip = s.ip4(host)
            s.net.log.append(('cicmp', host))
            if not s.icmp: s.frame(0x93, bytes([0xFF, 11, 0]))
            elif ip is None: s.frame(0x8D, bytes([2, 0, 0, 0, 0, 0, 0]))
            elif '.'.join(str(x) for x in ip) in s.noecho: s.frame(0x8D, bytes([3, 0, 0]) + ip)
            else: s.frame(0x8D, bytes([0]) + s.ms() + ip)
        elif op == 0x0E:            # TRACEROUTE: ttl, host
            ttl = p[0]; host = p[1:].decode(); ip = s.ip4(host)
            s.net.log.append(('ctrace', host, ttl))
            if ip is None: s.frame(0x8E, bytes([2, ttl, 0, 0, 0, 0, 0, 0, 0]))
            else:
                hops = s.routes.get(host, ['192.168.2.1'])
                if ttl > len(hops): s.frame(0x8E, bytes([0, ttl]) + ip + s.ms() + bytes([1]))
                elif hops[ttl - 1] is None: s.frame(0x8E, bytes([0, ttl, 0, 0, 0, 0, 0, 0, 2]))
                else: s.frame(0x8E, bytes([0, ttl]) + bytes(int(x) for x in hops[ttl - 1].split('.')) + s.ms() + bytes([0]))
        elif op == 0x10:
            sock, flags, port = p[0], p[1], p[2] | p[3] << 8
            host = p[5:5 + p[4]].decode()
            s.net.log.append(('cconnect', host, port, flags))
            ip = s.net.dns.get(host)
            if ip is None: res = 2
            elif flags & 1 and host in s.certbad: res = 6
            elif any(k[0] == ip and k[1] == port for k in s.net.pages): res = 0
            else: res = 4
            if res == 0: s.socks[sock] = dict(ip=ip, port=port, req=b'', tls=flags & 1)
            s.frame(0x90, bytes([sock, res]))
        elif op == 0x11:
            sock = p[0]; so = s.socks.get(sock)
            if so is None: s.frame(0x93, bytes([0xFF, 8, 0])); return
            s.frame(0x9A, bytes([sock, 0]))
            so['req'] += p[1:]
            if b'\r\n\r\n' in so['req']:
                req = so['req']; path = req.split(b'\r\n')[0].decode().split(' ')[1]
                s.net.requests.append(((so['ip'], so['port']), req))
                rep = s.net.pages.get((so['ip'], so['port'], path),
                                      b'HTTP/1.0 404 Not Found\r\n\r\n<h1>404</h1>')
                if callable(rep): rep = rep(req)
                for i in range(0, len(rep), 1000):
                    s.frame(0x91, bytes([sock]) + rep[i:i + 1000])
                s.frame(0x92, bytes([sock, 0]))
                del s.socks[sock]
        elif op == 0x12:
            s.socks.pop(p[0], None)
            s.frame(0x92, bytes([p[0], 0]))
        elif op == 0x70 and s.web is not None:   # STREAM_OPEN: url_len, url, offset (4), wire bits
            url = p[1:1 + p[0]].decode('latin-1'); s.streams.append(url)
            if len(p) != p[0] + 6 or p[-1] != 4: s.frame(0x93, bytes([0xFF, 9, 0])); return
            if s.stream is not None: s.frame(0xF0, bytes([0, 15])); return     # BUSY
            if not url.startswith('card:'): s.frame(0xF0, bytes([0, 9])); return
            body = s.web(url[5:])
            if body is None: s.frame(0xF0, bytes([0, 4])); return
            if s.cut is not None: body = body[:s.cut]
            s.stream = bytearray(body); s.stalled = s.stall
            s.frame(0xF0, bytes([3, 0]))
        elif op == 0x71 and s.web is not None:   # STREAM_READ: handle, most (2)
            s.reads += 1
            if s.stream is None or p[0] != 3: s.frame(0xF1, bytes([p[0], 8, 0, 0, 0, 0])); return
            most = min(p[1] | p[2] << 8, 4096)
            if s.stalled: s.stalled -= 1; most = 0
            d = bytes(s.stream[:most]); del s.stream[:most]
            fl = 1 if (s.stream or s.stalled) else (1 if d else 2)
            s.frame(0xF1, bytes([3, 0, fl, 0, len(d) & 0xFF, len(d) >> 8]) + d)
        elif op == 0x72 and s.web is not None:   # STREAM_CLOSE
            s.stream = None
            s.frame(0xF2, bytes([p[0], 0]))
        else:
            s.frame(0x93, bytes([0xFF, 11, 0]))
