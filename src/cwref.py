# CoGS fork: what the Internet window's row bank should hold after an answer
# of the CoGS Web engine (cogs-web/gs/rows.h), worked out apart from the
# 65816 code in cwwin.inc. The tests compare the two byte for byte.
import re

def tables(path='cwpair.inc'):
    t = {}; cur = None
    for l in open(path):
        m = re.match(r'(\w+):', l)
        if m: cur = t.setdefault(m.group(1), []); continue
        m = re.match(r'\s+\.byte (.*)', l)
        if m and cur is not None: cur += [int(x.strip().lstrip('$'), 16) for x in m.group(1).split(',')]
    return t

def unpack(b, want=160):
    out = bytearray(); i = 0
    while i < len(b):
        f = b[i]; i += 1; n = (f & 63) + 1; k = f >> 6
        if k == 0: out += b[i:i + n]; i += n
        elif k == 1: out += bytes([b[i]]) * n; i += 1
        elif k == 2: out += bytes(b[i:i + 4]) * n; i += 4
        else: out += bytes([b[i]]) * (n * 4); i += 1
    return bytes(out[:want]).ljust(want, b'\0')

class Ref:
    ROWS, RB = 240, 153
    def __init__(s):
        t = tables()
        s.rgb = t['cw_rgbpair']; s.pal0 = t['cw_pal0']
        s.pair = list(s.pal0)
        s.raw = bytearray(320)
        s.frame = bytearray(b'\xff' * 65536)
        s.rawrows = [bytes(306)] * 240          # the rows as the engine sent them
        s.ph = 0
        s.url = s.title = b''; s.msg = None; s.ask = None
        s.first = 0; s.place = 0xFFFF; s.span = 0
        s.infolen = 0; s.width = None; s.kept = None    # (c=10: CWR_INFO is 20 bytes, the page's width and a row)
    def conv(s, y):
        ph = (y + s.ph) & 1
        s.rawrows[y] = bytes(s.raw[:306])
        for i in range(s.RB):
            a = s.pair[s.raw[2 * i]]; b = s.pair[s.raw[2 * i + 1]]
            s.frame[y * s.RB + i] = (a & 0xF0) | (b & 0x0F) if ph == 0 else ((a & 0x0F) << 4) | (b >> 4)
    def answer(s, d, go=False):
        """Take one answer. Returns what it carried: dict with ops, dy, rows, loc, ask, save."""
        r = dict(ops=[], dy=0, rows=0, loc=False, ask=False, save=False, msg=None)
        if go: s.pair = list(s.pal0); s.ph = 0
        assert d[:4] == b'CWR\x01', d[:8]
        i = 4
        def w(k): return d[k] | d[k + 1] << 8
        while True:
            op = d[i]; i += 1
            if op == 0xFF: break
            r['ops'].append(op)
            if op == 1: i += 33
            elif op == 2:
                y = w(i); i += 2
                while True:
                    n = d[i]; i += 1
                    if n == 0xFF: break
                    i += 1                      # the SCB
                    hx = 160 if y & 1 else 0
                    if n == 0: s.raw[hx:hx + 160] = s.raw[160 - hx:320 - hx]
                    elif n == 160: s.raw[hx:hx + 160] = d[i:i + 160]; i += 160
                    else: s.raw[hx:hx + 160] = unpack(d[i:i + n]); i += n
                    if y & 1:
                        if y >> 1 < s.ROWS: s.conv(y >> 1)
                        r['rows'] += 1
                    y += 1
            elif op == 3:
                top, bot, dy = w(i) >> 1, w(i + 2) >> 1, w(i + 4); i += 6
                if dy & 0x8000: dy -= 0x10000
                dy >>= 1
                n = bot - top - abs(dy)
                if n > 0:
                    if dy > 0: s.frame[top * s.RB:(top + n) * s.RB] = s.frame[(top + dy) * s.RB:(top + dy + n) * s.RB]
                    else: s.frame[(top - dy) * s.RB:(top - dy + n) * s.RB] = s.frame[top * s.RB:(top + n) * s.RB]
                    if dy > 0: s.rawrows[top:top + n] = s.rawrows[top + dy:top + dy + n]
                    else: s.rawrows[top - dy:top - dy + n] = s.rawrows[top:top + n]
                r['dy'] += dy; s.ph = (s.ph + dy) & 1
            elif op == 4:
                n = d[i]; inf = d[i + 1:i + 1 + n]; i += 1 + n
                s.first = inf[2] | inf[3] << 8
                s.place = inf[12] | inf[13] << 8 if n >= 14 else 0xFFFF
                s.span = inf[14] | inf[15] << 8 if n >= 16 else 0
                s.infolen = n
                s.width = inf[16] | inf[17] << 8 if n >= 20 else None
                s.kept = inf[18] | inf[19] << 8 if n >= 20 else None
            elif op == 5:
                n = d[i]; r['msg'] = s.msg = bytes(d[i + 1:i + 1 + n]); i += 1 + n
            elif op == 6:
                fl = d[i]; n = d[i + 1]; p = bytes(d[i + 2:i + 2 + n]); i += 2 + n
                m = d[i]; t = bytes(d[i + 1:i + 1 + m]); i += 1 + m
                s.ask = (fl, p, t); r['ask'] = True
            elif op == 7:
                i += 10; i += 1 + d[i]; r['save'] = True
            elif op == 8:
                i += 8; i += 1 + d[i]
            elif op == 9:
                i += 2 + w(i)
            elif op == 0x0A: i += 1
            elif op == 0x0B:
                i += 1; n = d[i]; s.url = bytes(d[i + 1:i + 1 + n]); i += 1 + n
                m = d[i] & 0x7F; s.title = bytes(d[i + 1:i + 1 + m]); i += 1 + m
                r['loc'] = True
            elif op == 0x0C:
                i += 1; n = d[i]; i += 1 + n
            elif op == 0x0D:
                i += 3; i += 1 + d[i]
            elif op == 0x0E:
                slot, rr, gg, bb = d[i:i + 4]; i += 4
                s.pair[slot] = s.rgb[(rr >> 4) << 8 | (gg >> 4) << 4 | (bb >> 4)]
            else: raise ValueError('op %02X at %d' % (op, i - 1))
        return r
    def png(s, path, off=0, rows=240, pal=None):
        from PIL import Image
        PAL = [0x000, 0x888, 0x841, 0x72C, 0x00F, 0x080, 0xF80, 0xF00, 0xFA9, 0xFF0, 0x0E0, 0x6AF, 0x088, 0x008, 0xCCC, 0xFFF]
        im = Image.new('RGB', (306, rows))
        px = im.load()
        for y in range(rows):
            for x in range(306):
                b = s.frame[(off + y) * s.RB + (x >> 1)]
                c = PAL[b & 15 if x & 1 else b >> 4]
                px[x, y] = ((c >> 8) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17)
        im.save(path)
