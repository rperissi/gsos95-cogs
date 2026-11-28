# CoGS fork: CoGS Web pages in the Internet window (cwwin.inc), against the
# simulated card in slot 3 with the real engine's answers behind it.
#   python3 tcwin.py [folder for pictures]     the answers kept in tcwin.fix
#   python3 tcwin.py --live [folder]           asks the engine (cogs-web/engine/webd,
#                                              or the one CWWEBD names) for a small
#                                              site of its own and keeps the answers
#                                              again
#   python3 tcwin.py --wide [--live] [folder]  the engine is one that takes a width
#                                              (c=10 and w=, cogs-web/gs/rows.h): the
#                                              window keeps its size and the page
#                                              follows it. Its answers are kept in
#                                              tcwinw.fix. With --live, CWWEBD names
#                                              that engine's webd.
# Without --wide the engine is one that does not (firmware up to 1.50): every
# result is what it was before the window asked for a width.
import sys, os, json, zlib, base64, subprocess, threading, time, socket
LIVE = '--live' in sys.argv
WIDE = '--wide' in sys.argv
argv = [a for a in sys.argv[1:] if a not in ('--live', '--wide')]
from twbase import *
import twbase
from cogssim import CoGS
from cwref import Ref
OUT = argv[0] if argv else None
FIX = 'tcwinw.fix' if WIDE else 'tcwin.fix'
WEBD = os.environ.get('CWWEBD', '../../cogs-web/engine/webd')
SITE, ENG = 8152, 8151
X4 = 0x300000                                   # where the emulator loads the fourth bank

# ---------------------------------------------------------------- the site
PARA = ('The Apple IIGS was the last and the most powerful of the Apple II line. It has a 65C816 '
        'at 2.8 MHz, a palette of 4096 colors and an Ensoniq sound chip with 32 oscillators.</p>\n')
PAGES = {
    '/': '''<html><head><title>CoGS Web test</title></head><body>
<h1>CoGS Web in a window</h1>
<p>This page is laid out and drawn by the card. A <a href="page2.html">second page</a> and a <a href="form.html">form</a>.</p>
<p><img src="pic.png" width="220" height="130" alt="a picture"></p>
<h2>About the machine</h2>
''' + ''.join('<p>%d. %s' % (i + 1, PARA) for i in range(14)) + '''
<p><img src="pic.jpg" width="220" height="130" alt="the same as a JPEG"></p>
<p>The end of the page.</p>
</body></html>''',
    '/page2.html': '''<html><head><title>Second page</title></head><body>
<h1>The second page</h1><p>Short, with a table.</p>
<table border="1"><tr><th>Model</th><th>Year</th></tr><tr><td>Apple IIGS</td><td>1986</td></tr><tr><td>Apple IIc Plus</td><td>1988</td></tr></table>
</body></html>''',
    '/dash.html': '''<html><head><meta charset="utf-8"><title>Caf\u00e9 \u2014 open</title></head><body><p>A title with a long dash and an accent.</p></body></html>''',
    # (every word of this one is on it once: a line is known by its first word)
    '/words.html': '<html><head><title>Words</title></head><body><h1>Words</h1>\n' + ''.join(
        '<p>%s</p>\n' % ' '.join('%c%c%d' % (97 + i % 26, 97 + j % 26, 100 + (i * 37 + j * 11) % 900) for j in range(70 + 30 * (i % 3)))
        for i in range(30)) + '</body></html>',
    '/form.html': '''<html><head><title>A form</title></head><body>
<form action="/search" method="get"><input type="text" name="q" size="20"> <input type="submit" value="Search"></form>
<p>Type a word and send it.</p>
</body></html>''',
}
def picture():
    from PIL import Image, ImageDraw
    import io
    W, H = 220, 130
    im = Image.new('RGB', (W, H)); px = im.load()
    for y in range(H):
        for x in range(W):
            if y < 80: t = y / 80; px[x, y] = (int(40 + 140 * t), int(110 + 110 * t), int(230 - 20 * t))
            else: t = (y - 80) / 50; px[x, y] = (int(40 + 30 * t), int(150 - 60 * t), 40)
    d = ImageDraw.Draw(im)
    d.ellipse((150, 12, 190, 52), fill=(255, 220, 40))
    d.polygon([(20, 80), (70, 30), (120, 80)], fill=(120, 100, 90))
    d.polygon([(80, 80), (125, 45), (170, 80)], fill=(90, 80, 110))
    d.rectangle((30, 90, 70, 120), fill=(200, 40, 40))
    d.rectangle((90, 95, 120, 120), fill=(240, 240, 240))
    a, b = io.BytesIO(), io.BytesIO()
    im.save(a, 'PNG'); im.save(b, 'JPEG', quality=85)
    return a.getvalue(), b.getvalue()
def serve():
    from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
    png, jpg = picture()
    class Hd(BaseHTTPRequestHandler):
        def log_message(s, *a): pass
        def do_GET(s):
            p = s.path
            if p in PAGES: body, ct = PAGES[p].encode(), 'text/html'
            elif p == '/pic.png': body, ct = png, 'image/png'
            elif p == '/pic.jpg': body, ct = jpg, 'image/jpeg'
            elif p.startswith('/search?q='):
                body, ct = ('<html><head><title>Found %s</title></head><body><h1>You asked for %s</h1></body></html>'
                            % (p[10:], p[10:])).encode(), 'text/html'
            elif p == '/file.shk': body, ct = SHK, 'application/octet-stream'
            else:
                s.send_response(404); s.end_headers(); return
            s.send_response(200); s.send_header('Content-Type', ct)
            s.send_header('Content-Length', str(len(body))); s.end_headers(); s.wfile.write(body)
    srv = ThreadingHTTPServer(('127.0.0.1', SITE), Hd)
    threading.Thread(target=srv.serve_forever, daemon=True).start()

# ------------------------------------------------------------ the engine
kept = []
if LIVE:
    serve()
    webd = subprocess.Popen([os.path.abspath(WEBD), '--port', str(ENG)],
                            stderr=open('/tmp/tcwin-webd.log', 'w'))
    for i in range(50):
        try: socket.create_connection(('127.0.0.1', ENG), 0.2).close(); break
        except OSError: time.sleep(0.1)
    def engine(path):
        import urllib.request
        body = urllib.request.urlopen('http://127.0.0.1:%d%s' % (ENG, path), timeout=120).read()
        kept.append((path, body))
        return body
else:
    kept = [(p, zlib.decompress(base64.b64decode(b))) for p, b in json.load(open(FIX))]
    nextone = [0]
    def engine(path):
        want, body = kept[nextone[0]]; nextone[0] += 1
        if want != path: print('FEHLER the request is not the one kept: %s (kept %s)' % (path, want)); twbase.ok = False
        return body
ref = Ref()
answers = []
def web(path):
    body = engine(path)
    answers.append((path, ref.answer(body, go=path.startswith('/e/go'))))
    return body

card = CoGS(net)
card.web = web
oldrd, oldwr = t3.AppCPU.io_rd, t3.AppCPU.io_wr
def io_rd(s, r):
    if 0xB0 <= r <= 0xBF: return card.io_rd(r - 0xB0)
    return oldrd(s, r)
def io_wr(s, r, v):
    if 0xB0 <= r <= 0xBF: card.io_wr(r - 0xB0, v); return
    oldwr(s, r, v & 0xFF)
t3.AppCPU.io_rd, t3.AppCPU.io_wr = io_rd, io_wr
# Marc's own way to the same site (the card's sockets), for the page as text
net.dns['127.0.0.1'] = '127.0.0.1'
SHK = b'NuFile' + bytes(300)
net.pages[('127.0.0.1', SITE, '/file.shk')] = b'HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\n\r\n' + SHK
net.pages[('127.0.0.1', SITE, '/')] = H + b'<title>As text</title><p>Marc\'s browser drew this.</p><a href="/page2.html">zwei</a>'

def pic(name):
    if OUT: render(twbase.cpu, '%s/%s.png' % (OUT, name), 3)
def fw(n): return twbase.cpu.rd16(X4 + lbl[n])
def fstr(n):
    a = X4 + lbl[n]; return bytes(twbase.cpu.mem[a + 1:a + 1 + twbase.cpu.mem[a]])
def frame():
    b = fw('v_bk') << 16; return bytes(twbase.cpu.mem[b:b + 240 * 153])
def same(what):
    a, b = frame(), bytes(ref.frame[:240 * 153])
    bad = [y for y in range(240) if a[y * 153:(y + 1) * 153] != b[y * 153:(y + 1) * 153]]
    check(not bad, '%s: the 240 rows are what the answer says (%d differ%s)' % (what, len(bad), bad[:6] if bad else ''))
def asked(): return card.streams[-1] if card.streams else ''
def find(nib_hi, nib_lo, y0=0, y1=240):
    """first place in the kept rows where a byte is that pair of colors -> (x, y) of the page"""
    f = frame(); want = nib_hi << 4 | nib_lo; alt = nib_lo << 4 | nib_hi
    for y in range(y0, y1):
        row = f[y * 153:(y + 1) * 153]
        for i in range(153):
            if row[i] in (want, alt): return 2 * i, y
    return None
def wx(): return (twbase.cpu.rd16(twbase.cpu.D + 0x08) + 40) & 0xFFFF     # the window's corner on the screen
def wy(): return (twbase.cpu.rd16(twbase.cpu.D + 0x0A) + 16) & 0xFFFF
def pageclick(x, y):                            # a place of the page -> the screen
    click(wx() + 6 + x - fw('v_xo'), wy() + 30 + y - fw('v_off'))
def maxbutton():                                # the button at the window's top right: as large as it goes, and back
    click(wx() + w('CW') - 28, wy() + 6)
def drag(dw, dh=0):
    """the window's corner at the bottom right, moved by that much"""
    gx, gy = wx() + w('CW') - 7, wy() + w('CH') - 7
    twbase.cpu.events += [(0, gx, gy, 0)]; settle()
    twbase.cpu.events += [(1, gx, gy, 0), (0, gx + dw, gy + dh, 0), (2, gx + dw, gy + dh, 0)]; settle(); settle()
BASE = 'http://127.0.0.1:%d/' % SITE
WD = [286]                                      # the width the window asks for (what it shows of the page)
class Rq:
    def __mod__(s, verb): return 'card:/e/%s?t=240&c=10&h=240&w=%d' % (verb, WD[0])
RQ = Rq()
def paper(what):
    """right of the page's width the rows are the paper"""
    pw = fw('v_pw')
    bad = [y for y in range(240) if ref.rawrows[y][pw:] != bytes([215]) * (306 - pw)]
    check(not bad and fw('v_xo') == 0 and fw('v_vw') == pw, '%s: the page is %d wide, as the window shows, and the paper right of it (%d rows not)' % (what, pw, len(bad)))
def lines():
    """the text lines in the rows the engine sent: (the row the line's box starts at, the row its ink starts at)"""
    blank = [r == bytes([215]) * 306 for r in ref.rawrows]
    return [(y - 3, y) for y in range(7, 231) if not blank[y] and blank[y - 1] and blank[y - 2] and blank[y - 3]]

cpu = boot()
settle()
click(101, 193)
check(w('WIN') == 21, 'the Internet window is open')
check(w('CW') < 320, 'it opens at its own size (%d wide)' % w('CW'))
# 1. an address: the card draws the page
typ('127.0.0.1:%d/' % SITE); key(0x0D)
check(w('NCARD') == 2, 'the card is a CoGS card')
check(asked() == (RQ % 'go') + '&u=' + BASE, 'the card was asked: %s' % asked())
check(fw('v_cap') == (1 if WIDE else 0), 'the engine %s (its CWR_INFO is %d bytes)' % ('takes the width' if fw('v_cap') else 'takes no width', ref.infolen))
if WIDE:
    # the window is left as it is and the page is as wide as it shows
    check(w('CW') == 304 and fw('v_on') == 1 and fw('v_pw') == 286, 'the window stays %d wide and the page is laid out %d wide' % (w('CW'), fw('v_pw')))
    same('the first page at the window\'s width')
    paper('the first page')
    pic('cww_a_286')
    if OUT: ref.png(OUT + '/cww_a_rows.png')
    n1 = len(card.streams)
    maxbutton()
    WD[0] = 302
    check(w('CW') == 320 and len(card.streams) == n1 + 1 and asked() == RQ % 'again', 'the window made as large as it goes: the page is asked for again (%s)' % asked())
    paper('as large as it goes')
else:
    WD[0] = 302                                 # (the window was made as large as it goes, below)
    check(fw('v_pw') == 306, 'the page is 306 wide')
check(fw('v_on') == 1, 'the engine\'s page is up')
check(bstr(0xFC00) == b'CoGS Web test', 'the title is the page\'s: %r' % bstr(0xFC00))
check(bstr(0xF800) == BASE.encode(), 'the address line: %r' % bstr(0xF800))
check(w('CW') == 320, 'the window is as large as it goes (%d)' % w('CW'))
check(w('NLINES') <= 1 and w('SBON') == 0, 'Marc\'s own page is empty (%d lines)' % w('NLINES'))
check(card.stream is None, 'the stream is closed')
same('the first page')
check(fw('v_vw') == 302 and fw('v_vh') == 136 and fw('v_xo') == (0 if WIDE else 2), 'the window shows 302 x 136 of it (%d x %d from %d)'
      % (fw('v_vw'), fw('v_vh'), fw('v_xo')))
pic('cw_a_page')
if OUT: ref.png(OUT + '/cw_a_rows.png')
frame0 = frame(); raw0 = list(ref.rawrows)
def rows(f, a, n): return f[a * 153:(a + n) * 153]
def last(): return answers[-1][1]
# 2. down inside the 240 rows: nothing is asked
def move(k, delta, what, end=False):
    """a key that moves the window delta rows: the page goes on from where it was"""
    was, off = list(ref.rawrows), fw('v_off')
    n = len(card.streams)
    key(k)
    now, noff = ref.rawrows, fw('v_off')
    if os.environ.get('CWDBG'):
        print('   key %02X delta %d: off %d -> %d, asked %s, v_dy %d, v_want %d, first %d place %d, answers %s' % (k, delta, off, noff,
              [x.split('240&')[-1] for x in card.streams[n:]], fw('v_dy') - (65536 if fw('v_dy') > 32767 else 0), fw('v_want'), fw('v_first'), fw('v_place'),
              [(a['ops'][:3], a['dy'], a['rows']) for p_, a in answers[-(len(card.streams) - n):]] if len(card.streams) > n else []), flush=True)
    same(what)
    # how far the engine's screen went, found here from the rows themselves
    best, D = -1, 0
    for d in range(-232, 233):
        ys = [y for y in range(4, 240) if 4 <= y + d < 240]
        good = sum(now[y] == was[y + d] for y in ys) / len(ys)
        if good > best + 1e-9 or (abs(good - best) < 1e-9 and abs(d) < abs(D)): best, D = good, d
    went = noff + D - off                       # rows the window went down the page
    asks = len(card.streams) - n
    if end: return asks
    if went == delta:
        check(best > 0.97, '%s: the page went on %d rows (window at %d, card asked %d times)' % (what, delta, noff, asks))
    else:
        # a step of the engine's with a picture in it: further than asked, and nothing left out
        far = (delta > 0 and delta < went <= 136 and noff == 0) or (delta < 0 and -136 <= went < delta and noff == 104)
        check(best > 0.97 and far and asks, '%s: the page went on %d rows for %d asked, to the edge of the engine\'s new screen (window at %d)'
              % (what, went, delta, noff))
    return asks
n0 = len(card.streams)
for i in range(5): key(0x0A)
check(fw('v_off') == 80 and len(card.streams) == n0, 'five arrows down: 80 rows, the card not asked (%d)' % fw('v_off'))
pic('cw_b_down80')
move(0x0A, 16, 'a sixth')
# 3. past them: the engine moves its screen by lines and the window keeps its place
asks = move(0x0A, 16, 'a seventh')
check(asks >= 1 and (RQ % 'key') + '&k=74' in card.streams[n0], 'the card was asked %s' % card.streams[n0:])
check(0 <= fw('v_off') <= 104, 'the window is at row %d of the engine\'s screen' % fw('v_off'))
pic('cw_c_down112')
for i in range(6): move(0x0A, 16, 'arrow %d' % (8 + i))
# 4. Space: a page less 16 rows
move(0x20, 120, 'Space')
pic('cw_d_space')
move(0x20, 120, 'Space again')
# 5. to the end of the page
for i in range(12): move(0x20, 120, 'to the end', end=True)
lastrow = max(y for y in range(240) if ref.rawrows[y] != ref.rawrows[0])
bottom = min(104, max(0, lastrow + 9 - 136))
check(fw('v_place') >= 1000 and fw('v_off') == bottom and fw('v_last') == lastrow,
      'the end of the page: place %d, window at %d, 8 rows under the page\'s last row %d' % (fw('v_place'), fw('v_off'), lastrow))
n1 = len(card.streams); key(0x20)
check(len(card.streams) == n1, 'Space at the end asks nothing')
pic('cw_e_end')
# 6. and back up to the start
for i in range(80):
    if fw('v_first') == 0 and fw('v_off') == 0: break
    if fw('v_first') == 0 and fw('v_off') < 16: move(0x0B, -16, 'the last one up', end=True)
    else: move(0x0B, -16, 'up %d' % i)
check(fw('v_first') == 0 and fw('v_off') == 0, 'arrows up: the start again (after %d)' % i)
check(ref.rawrows == raw0, 'and the rows are the first answer\'s again')
n1 = len(card.streams); key(0x0B)
check(len(card.streams) == n1, 'an arrow up at the start asks nothing')
print('  the card was asked %d times for all of that' % (len(card.streams) - n0))
# 6b. Space from part way down the first screen: the engine's steps there
#     have the picture in them, so it is asked for one at a time
for i in range(3): move(0x0A, 16, 'down %d' % i)
move(0x20, 120, 'Space with the picture on the engine\'s screen')
move(0x20, 120, 'and Space again')
for i in range(80):
    if fw('v_first') == 0 and fw('v_off') == 0: break
    if fw('v_first') == 0 and fw('v_off') < 16: move(0x0B, -16, 'the last one up', end=True)
    else: move(0x0B, -16, 'back up %d' % i)
check(fw('v_first') == 0 and fw('v_off') == 0 and ref.rawrows == raw0, 'and back at the start (after %d)' % i)
# 7. a click on a link
at = find(0xD, 0x4)
check(at is not None, 'a link is on the page (at %r)' % (at,))
hisn = w('HISN')
pageclick(at[0] + 2, at[1])
check(asked() == (RQ % 'click') + '&x=%d&y=%d' % (at[0] + 2, at[1]), 'the click went to the card: %s' % asked())
check(bstr(0xFC00) == b'Second page' and bstr(0xF800) == (BASE + 'page2.html').encode(), 'the second page: %r %r' % (bstr(0xFC00), bstr(0xF800)))
check(w('HISN') == hisn + 1, 'the first page is in the history (%d)' % w('HISN'))
same('the second page')
pic('cw_f_page2')
lastrow = max(y for y in range(240) if ref.rawrows[y] != ref.rawrows[0])
n1 = len(card.streams); key(0x20)
check(fw('v_off') == min(104, max(0, lastrow + 9 - 136)) and len(card.streams) == n1,
      'a short page: Space goes no further than its last row (%d): window at %d' % (lastrow, fw('v_off')))
# 8. back
key(0x08)
check(asked() == (RQ % 'go') + '&u=' + BASE, 'back: %s' % asked())
check(bstr(0xFC00) == b'CoGS Web test' and fw('v_on') == 1, 'the first page again')
same('back')
# 9. a form's field
typ('127.0.0.1:%d/form.html' % SITE); key(0x0D)
check(bstr(0xFC00) == b'A form', 'the form\'s page')
same('the form')
pic('cw_g_form')
if OUT: ref.png(OUT + '/cw_g_rows.png')
def blacks(y, x0=0):
    """the page's black dots on row y of the kept rows"""
    f = frame(); row = f[y * 153:(y + 1) * 153]
    return [x for x in range(x0, 306) if (row[x >> 1] >> (0 if x & 1 else 4)) & 15 == 0]
at = find(0, 0, 4)
check(at is not None, 'the field\'s frame is on the page (at %r)' % (at,))
pageclick(at[0] + 10, at[1] + 5)
check(asked() == (RQ % 'click') + '&x=%d&y=%d' % (at[0] + 10, at[1] + 5), 'a click in the field: %s' % asked())
check(fw('v_ask') == 1 and w('ADRFOC') == 1, 'the engine asks for the field\'s text, the address line takes it')
check(bstr(0xF800) == b'', 'the line starts with what the field has (%r)' % bstr(0xF800))
check(fw('v_st') == 1 and b'type it above' in fstr('v_msg'), 'the status line says so: %r' % fstr('v_msg'))
pic('cw_h_ask')
typ('apple pie'); key(0x0D)
check(asked() == (RQ % 'set') + '&v=apple%20pie', 'Return sends it: %s' % asked())
check(fw('v_ask') == 0 and w('ADRFOC') == 0, 'the address line is the address\'s again')
check(bstr(0xF800) == (BASE + 'search?q=apple+pie').encode() and bstr(0xFC00) == b'Found apple+pie',
      'a form of one field goes off with Return: %r %r' % (bstr(0xF800), bstr(0xFC00)))
same('the form\'s answer')
pic('cw_i_found')
# a click somewhere else leaves the field
typ('127.0.0.1:%d/form.html' % SITE); key(0x0D)
at = find(0, 0, 4)
pageclick(at[0] + 10, at[1] + 5)
check(fw('v_ask') == 1, 'the field again')
pageclick(40, 60)
check(fw('v_ask') == 0 and w('ADRFOC') == 0 and bstr(0xF800) == (BASE + 'form.html').encode(), 'a click on the page leaves it: %r' % bstr(0xF800))
xs = blacks(at[1] + 5)
gaps = [b for a, b in zip(xs, xs[1:]) if b - a > 6]         # the frames' edges after the first
pageclick(gaps[1] + 8, at[1] + 5)
check(bstr(0xF800) == (BASE + 'search?q=').encode(), 'the button sends the form: %r' % bstr(0xF800))
# 10. the words at the right of the status line: who draws the pages
typ('127.0.0.1:%d/' % SITE); key(0x0D)
check(fw('v_on') == 1, 'the first page, by the card')
n1 = len(card.streams)
click(285, 176)
check(fw('v_mode') == 0 and fw('v_on') == 0 and len(card.streams) == n1, 'a click on "CoGS Web": Marc\'s browser fetches the page (card streams %d)' % (len(card.streams) - n1))
check(bstr(0xFC00) == b'As text' and w('NLINES') > 0, 'and draws it as text: %r, %d lines' % (bstr(0xFC00), w('NLINES')))
pic('cw_k_text')
click(285, 176)
check(fw('v_mode') == 1 and fw('v_on') == 1 and bstr(0xFC00) == b'CoGS Web test', 'a click on "Text only": the card again')
same('by the card again')
pic('cw_l_again')
# 11. a file: the engine shows a page about it, and saving goes through Marc's download
typ('127.0.0.1:%d/file.shk' % SITE); key(0x0D)
check(fw('v_on') == 1 and bstr(0xFC00) == b'file.shk', 'a file\'s address: the engine\'s page about it')
pic('cw_m_file')
at = find(0xD, 0x4)
n1 = len(net.requests)
pageclick(at[0] + 2, at[1])
check(answers[-1][1]['save'], 'its download link: the engine offers the file')
dk = [x for x in FILES if x.upper().endswith(':DOWNLOADS:FILE.SHK')]
check(dk and FILES[dk[0]] == SHK, 'Marc\'s download fetched and saved it (%r)' % dk)
check(len(net.requests) == n1 + 1 and fw('v_on') == 0 and w('NLINES') > 0, 'and his page says so')
check(fw('v_once') == 0 and fw('v_mode') == 1, 'the card draws pages again after it')
pic('cw_n_saved')
typ('127.0.0.1:%d/page2.html' % SITE); key(0x0D)
check(fw('v_on') == 1 and bstr(0xFC00) == b'Second page', 'the next address is the card\'s')
# 12. the window at its own size again: the page is shown as far as it fits
n1 = len(card.streams)
click(292, 6)                                   # the button at the top right puts it back
check(w('CW') == 304 and fw('v_on') == 1, 'the window at its own size (%d wide)' % w('CW'))
if WIDE:
    WD[0] = 286
    check(len(card.streams) == n1 + 1 and asked() == RQ % 'again' and fw('v_vh') == 126, 'the page is asked for again at that width (%s)' % asked())
    same('at its own size')
    paper('at its own size')
else:
    check(len(card.streams) == n1, 'the card is not asked')
    check(fw('v_vw') == 286 and fw('v_xo') == 10 and fw('v_vh') == 126, 'shows %d x %d of the page from dot %d' % (fw('v_vw'), fw('v_vh'), fw('v_xo')))
pic('cw_o_small')
n1 = len(card.streams)
typ('127.0.0.1:%d/' % SITE); key(0x0D)
if WIDE:
    check(w('CW') == 304 and fw('v_on') == 1 and asked() == (RQ % 'go') + '&u=' + BASE, 'a new address leaves the window as it is (%s)' % asked())
    paper('the new address')
    maxbutton()
    WD[0] = 302
    check(w('CW') == 320 and asked() == RQ % 'again', 'and as large as it goes again')
    same('as large as it goes again')
else:
    WD[0] = 286
    check(asked() == (RQ % 'go') + '&u=' + BASE, 'the new address is asked for at the width the window has then')
    WD[0] = 302
    check(w('CW') == 320 and fw('v_on') == 1, 'a new address makes it large again')
# 13. Esc while the card is still working
card.stall = 100000
def esc(): twbase.cpu.events.append((3, 300, 20, 0x1B, 0))
card.after[0x71] = (card.seen.get(0x71, 0) + 3, esc)
typ('127.0.0.1:%d/page2.html' % SITE); key(0x0D)
card.stall = 0; del card.after[0x71]
check(fw('v_err') == 0xE6 and fw('v_on') == 0, 'Esc stops the load (error %02X)' % fw('v_err'))
check(card.stream is None, 'the stream was closed')
check(fw('v_st') == 1 and fstr('v_msg') == b'Stopped.', 'the status line: %r' % fstr('v_msg'))
check(w('WIN') == 21, 'the window is still there')
pic('cw_p_stopped')
# 14. the engine stops part way through an answer
card.cut = 3000
typ('127.0.0.1:%d/' % SITE); key(0x0D)
card.cut = None
check(fw('v_err') == 0xE7 and fw('v_on') == 0 and card.stream is None, 'an answer that stops part way: error %02X, stream closed' % fw('v_err'))
check(fstr('v_msg').startswith(b'The card'), 'the status line: %r' % fstr('v_msg'))
ref = Ref()                                     # (the rows here are whatever that left)
typ('127.0.0.1:%d/' % SITE); key(0x0D)
check(fw('v_on') == 1 and bstr(0xFC00) == b'CoGS Web test', 'and the next load is whole')
same('after the broken one')
# 15. an address too long to ask the card with goes Marc's way
n1 = len(card.streams)
typ('127.0.0.1:%d/' % SITE + 'x' * 215); key(0x0D)
check(len(card.streams) == n1 and fw('v_on') == 0, 'a very long address: Marc\'s browser fetches it')
# 16. about: pages are Marc's as before
typ('about:start'); key(0x0D)
check(fw('v_on') == 0 and w('NLINES') > 0 and len(card.streams) == n1, 'about:start is Marc\'s page')
pic('cw_q_about')
# 16b. about:engine is the engine's home page (about:home is Marc's)
typ('about:engine'); key(0x0D)
check(asked() == (RQ % 'go') + '&u=about:home' and fw('v_on') == 1, 'about:engine: the card is asked for its home page (%s)' % asked())
check(bstr(0xF800) == b'about:engine' and bstr(0xFD80) == b'about:engine', 'the address line: %r, the title: %r' % (bstr(0xF800), bstr(0xFC00)))
same('the home page')
pic('cw_r_home')
# 16d. FrogFind and 68k.news turn the engine's User-Agent away ("come back on something
# older"): Marc's browser fetches them, with his
net.dns['frogfind.com'] = '10.3.3.3'; net.dns['www.frogfind.com'] = '10.3.3.3'; net.dns['68k.news'] = '10.3.3.4'
net.pages[('10.3.3.3', 80, '/')] = H + b'<title>FrogFind!</title><p>Search the web.</p>'
net.pages[('10.3.3.3', 80, '/news')] = H + b'<title>FrogNews!</title><p>Headlines.</p>'
net.pages[('10.3.3.4', 80, '/')] = b'HTTP/1.0 301 Moved\r\nLocation: http://frogfind.com/news\r\n\r\n'
n1 = len(card.streams)
typ('frogfind.com'); key(0x0D)
check(len(card.streams) == n1 and fw('v_on') == 0 and fw('v_oldh') == 1 and bstr(0xFC00) == b'FrogFind!' and w('NLINES') > 0,
      'frogfind.com: Marc\'s browser fetches it, the card\'s engine is not asked (%r)' % bstr(0xFC00))
pic('cw_r2_frogfind')
click(285, 176)
check(fw('v_mode') == 1 and bstr(0xFC00) == b'FrogFind!', 'a click on the words at the right changes nothing there')
typ('68k.news'); key(0x0D)
check(len(card.streams) == n1 and fw('v_on') == 0 and fw('v_oldh') == 1 and bstr(0xFC00) == b'FrogNews!',
      '68k.news and where it sends the browser: Marc\'s too (%r)' % bstr(0xFC00))
typ('WWW.FrogFind.com'); key(0x0D)
check(len(card.streams) == n1 and fw('v_oldh') == 1 and bstr(0xFC00) == b'FrogFind!', 'a name under it, in capitals: the same')
# 16c. a title with letters the title bar's font has not
typ('127.0.0.1:%d/dash.html' % SITE); key(0x0D)
t = bstr(0xFC00)
check(fw('v_oldh') == 0 and fw('v_mode') == 1, 'the next address is the card\'s again')
check(fw('v_on') == 1 and len(t) >= 8 and all(32 <= c < 127 for c in t) and t.endswith(b'open'), 'a title past ASCII is plain in the title bar: %r' % t)
# 17. a card with no engine in it (older firmware): the open is refused and Marc's browser loads the page
card.web = None
typ('127.0.0.1:%d/' % SITE); key(0x0D)
check(fw('v_on') == 0 and bstr(0xFC00) == b'As text' and w('NLINES') > 0, 'no engine in the card: the page as text (%r)' % bstr(0xFC00))
check(fw('v_st') == 0, 'and nothing of ours in the status line')
typ('about:engine'); key(0x0D)
check(fw('v_on') == 0 and bstr(0xFC00) == b'GS/OS95 Internet' and w('NLINES') > 20, 'and about:engine is Marc\'s start page (%r, %d lines)' % (bstr(0xFC00), w('NLINES')))
card.web = web
# 18. the window closed and opened again
key(0x1B)
check(w('WIN') != 21, 'Esc closes the window')
click(101, 193)
typ('127.0.0.1:%d/page2.html' % SITE); key(0x0D)
check(w('WIN') == 21 and fw('v_on') == 1 and bstr(0xFC00) == b'Second page', 'opened again: the card draws')
same('opened again')
if WIDE:
    # 19. the window's corner dragged: the page follows the window's width
    def inkof(rowsraw, y):
        """the line whose box has row y of those rows, or the next one down: the row its ink starts at"""
        blank = [r == bytes([215]) * 306 for r in rowsraw]
        for yy in range(7, 231):
            if not blank[yy] and blank[yy - 1] and blank[yy - 2] and blank[yy - 3] and yy + 10 > y: return yy
        return None
    def run(rowsraw, y):
        """the rows around y that have something on them: first, one past the last"""
        blank = [r == bytes([215]) * 306 for r in rowsraw]
        a = b = y
        while a > 0 and not blank[a - 1]: a -= 1
        while b < 240 and not blank[b]: b += 1
        return a, b
    def keptline(old, off, what):
        """the line the window started at is the one it starts at now (or, at a page's end, is in it)"""
        k = fw('v_kept')
        a, b = run(old, off)
        if b - a > 20:
            # a picture: its first row is the screen's first, and the window's
            a2, b2 = run(ref.rawrows, 4)
            check(k == 4 and fw('v_off') == 0 and a2 == 4 and b2 - a2 > 20,
                  '%s: the window started in a picture (rows %d to %d of the old screen); the picture\'s first row starts it now (rows %d to %d)'
                  % (what, a, b - 1, a2, b2 - 1))
            return
        ink = inkof(old, off)
        # the line's first word and the space after it, wherever that is in the new line
        cols = [any(old[ink + j][x] != 215 for j in range(9)) for x in range(4, 120)] if ink is not None else []
        end = next((x for x in range(len(cols) - 3) if not any(cols[x:x + 3]) and any(cols[:x])), None)
        blk = [old[ink + j][4:4 + end + 3] for j in range(9)] if end is not None else None
        wd = end + 3 if end is not None else 0
        # (the ink starts a few rows into the line's box: three for the page's text, more or fewer for a heading)
        at = [(x, d) for d in range(0, 9) for x in range(0, 306 - wd)
              if k + d + 9 <= 240 and all(ref.rawrows[k + d + j][x:x + wd] == blk[j] for j in range(9))
              and (x == 0 or all(ref.rawrows[k + d + j][x - 1] == 215 for j in range(9)))] if blk else []
        there = fw('v_off') == (k if k > 4 else 0) or (fw('v_off') == fw('v_max') and fw('v_off') <= k < fw('v_off') + fw('v_vh'))
        check(bool(at) and there, '%s: the line the window started at (row %d of the old screen) is at row %d of the new one, the window at row %d (its first dots at x %s)'
              % (what, off, k, fw('v_off'), at[:2]))
    def resize(dw, wd, what, shot=None):
        """the corner moved dw dots: the page is asked for again at wd, from the window's line"""
        off, old, n = fw('v_off'), list(ref.rawrows), len(card.streams)
        if dw is None: maxbutton()
        else: drag(dw)
        WD[0] = wd
        check(len(card.streams) == n + 1 and asked() == (RQ % 'again') + ('&y=%d' % off if off else ''),
              '%s: the window is %d wide, the page asked for again (%s)' % (what, w('CW'), asked()[13:]))
        same(what); paper(what)
        if off: keptline(old, off, what)
        if shot: pic(shot)
    typ('127.0.0.1:%d/' % SITE); key(0x0D)
    WD[0] = 286
    check(w('CW') == 304 and fw('v_pw') == 286 and asked() == (RQ % 'go') + '&u=' + BASE, 'the first page in the window at its own size, 286 wide')
    resize(-64, 222, 'the corner 64 dots in', 'cww_b_222')
    check(w('CW') == 240, 'the window is 240 wide')
    for i in range(9): key(0x0A)
    same('nine arrows down at 222 wide')
    check(fw('v_off') > 0 and fw('v_first') > 0, 'the window is part way down the engine\'s screen, and that down the page (row %d, line %d)' % (fw('v_off'), fw('v_first')))
    resize(40, 262, 'the corner 40 dots out')
    typ('127.0.0.1:%d/words.html' % SITE); key(0x0D)
    check(fw('v_pw') == 262 and bstr(0xFC00) == b'Words', 'a page of words, 262 wide')
    for i in range(11): key(0x0A)
    same('eleven arrows down the words')
    resize(-200, 182, 'as narrow as the window goes', 'cww_c_182')
    check(w('CW') == 200, 'the window is 200 wide')
    for i in range(3): key(0x0A)
    resize(None, 302, 'as large as it goes')
    for i in range(2): key(0x0A)
    resize(None, 182, 'and back')
    key(0x0A)
    resize(60, 242, 'wider by the corner')
    # the first page to its end at that width: the pictures are made for it
    typ('127.0.0.1:%d/' % SITE); key(0x0D)
    allp = True
    for i in range(30):
        key(0x20)
        allp = allp and all(r[242:] == bytes([215]) * 64 for r in ref.rawrows)
        if fw('v_place') >= 1000: break
    check(allp and fw('v_place') >= 1000, 'to the page\'s end, 242 wide (%d Spaces): nothing right of the page' % (i + 1))
    same('the end of the page, 242 wide'); paper('the end of the page')
    pic('cww_d_242_end')
    resize(40, 282, 'wider at the page\'s end')
    check(fw('v_place') >= 1000, 'the end of the page is still in the window (place %d)' % fw('v_place'))
    n1 = len(card.streams)
    gy = w('CH')
    drag(0, -30)
    check(w('CH') == gy - 30 and len(card.streams) == n1, 'the window made shorter and no narrower: the card is not asked')
    drag(0, 30)
    # a form's field, and the window resized while it is typed
    typ('127.0.0.1:%d/form.html' % SITE); key(0x0D)
    check(fw('v_pw') == 282 and bstr(0xFC00) == b'A form', 'the form, 282 wide')
    resize(-80, 202, 'narrower with the form up', 'cww_e_form_202')
    at = find(0, 0, 4)
    pageclick(at[0] + 10, at[1] + 5)
    check(fw('v_ask') == 1 and w('ADRFOC') == 1, 'a click in the field: the address line takes its text')
    n1 = len(card.streams)
    drag(40)
    WD[0] = 242
    check(fw('v_ask') == 0 and w('ADRFOC') == 0 and bstr(0xF800) == (BASE + 'form.html').encode(),
          'the window resized while the field is typed: the field is left and the address is in its line (%r)' % bstr(0xF800))
    check(len(card.streams) == n1 + 1 and asked() == RQ % 'again', 'and the page asked for again (%s)' % asked()[13:])
    same('the form, 242 wide'); paper('the form')
    pageclick(at[0] + 10, at[1] + 5)            # (the field is where it was: at the page's left)
    check(fw('v_ask') == 1, 'the field again')
    typ('pie'); key(0x0D)
    check(bstr(0xFC00) == b'Found pie' and fw('v_pw') == 242, 'the field typed and sent at that width: %r' % bstr(0xFC00))
    same('the form\'s answer, 242 wide')
    # Esc while the page is asked for again: it stays as it was, and is not asked for by itself
    typ('127.0.0.1:%d/' % SITE); key(0x0D)
    card.stall = 100000
    card.after[0x71] = (card.seen.get(0x71, 0) + 3, esc)
    n1 = len(card.streams)
    drag(-40)
    WD[0] = 202
    card.stall = 0; del card.after[0x71]
    check(len(card.streams) == n1 + 1 and fw('v_err') == 0xE6 and fstr('v_msg') == b'Stopped.' and fw('v_on') == 1,
          'Esc while it is asked for again: stopped (error %02X, %r)' % (fw('v_err'), fstr('v_msg')))
    check(card.stream is None, 'the stream was closed')
    idle(8)
    check(len(card.streams) == n1 + 1, 'and the card is not asked again by itself')
    ref = Ref()
    typ('127.0.0.1:%d/page2.html' % SITE); key(0x0D)
    check(fw('v_pw') == 202 and bstr(0xFC00) == b'Second page', 'the next address is laid out at the window\'s width (%d)' % fw('v_pw'))
    same('after the stopped one'); paper('after the stopped one')
    pic('cww_f_202')
print('  answers so far:'

, [(p[:40], a['ops'][:8], a['rows']) for p, a in answers])
print('  info: first %d place %d span %d' % (fw('v_first'), fw('v_place'), fw('v_span')))
print('  status: %r' % fstr('v_msg'), 'v_st', fw('v_st'))
if LIVE:
    json.dump([(p, base64.b64encode(zlib.compress(b, 9)).decode()) for p, b in kept], open(FIX, 'w'))
    webd.terminate()
print('ALLES OK' if twbase.ok else 'FAIL tcwin')
