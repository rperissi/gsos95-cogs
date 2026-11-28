# CoGS fork: the Internet window's start page. With a CoGS card it begins
# with the card's part (cwstart.inc: the CoGS Web engine, https, the full
# CoGS Web program) and goes on with Marc's lists. Without one it is Marc's
# page as it was.
#   python3 tcwstart.py [folder for pictures]
import sys
from twbase import *
import twbase
from cogssim import CoGS
OUT = sys.argv[1] if len(sys.argv) > 1 else None
def pic(name):
    if OUT: render(twbase.cpu, '%s/%s.png' % (OUT, name), 3)
def page():
    return txt().replace(b'\x00', b' ').decode('latin-1')
def has(*t):
    p = ' '.join(page().split())
    return all(x in p for x in t)

# 1. no CoGS card: Marc's page
cpu = boot(); settle()
click(101, 193)
check(w('WIN') == 21 and bstr(0xFC00) == b'GS/OS95 Internet', 'no CoGS card: the Internet window with the start page')
check(has('Dieser Browser zeigt einfache Webseiten', 'FrogFind') and not has('CoGS Web'), 'it is Marc\'s page, with no word of CoGS Web')
check(w('NSTATE') == 0, 'the network was not started for it')
n0 = w('NLINES')
pic('start_nocard_de')
twbase.cpu.wr16(twbase.cpu.D + 0x54, 1)            # English
typ('about:start'); key(0x0D)
check(has('This browser shows simple web pages over HTTP', 'Sites for vintage computers') and not has('CoGS Web'), 'the same in English')
pic('start_nocard_en')

# 2. a CoGS card in slot 3
card = CoGS(net)
oldrd, oldwr = t3.AppCPU.io_rd, t3.AppCPU.io_wr
def io_rd(s, r):
    if 0xB0 <= r <= 0xBF: return card.io_rd(r - 0xB0)
    return oldrd(s, r)
def io_wr(s, r, v):
    if 0xB0 <= r <= 0xBF: card.io_wr(r - 0xB0, v); return
    oldwr(s, r, v & 0xFF)
t3.AppCPU.io_rd, t3.AppCPU.io_wr = io_rd, io_wr
cpu = boot(); settle()
click(101, 193)
check(w('WIN') == 21 and bstr(0xFC00) == b'GS/OS95 Internet', 'a CoGS card: the Internet window with the start page')
check(has('Browser-Engine von CoGS Web', 'Sichere Seiten (https)', 'TLS 1.2', 'Programme > Internet', 'Startseite von CoGS Web'),
      'the card\'s part is first (German)')
check(has('Seiten f', 'FrogFind', 'Bedienung', 'Einstellungen > Netzwerk') and not has('zeigt einfache Webseiten'),
      'Marc\'s lists follow, his first paragraph does not')
check(w('NLINES') > n0, 'the page is longer than his (%d lines, his %d)' % (w('NLINES'), n0))
check(w('NSTATE') == 0 and not card.streams, 'the network is not started and the card\'s engine is not asked')
pic('start_cogs_de')
twbase.cpu.wr16(twbase.cpu.D + 0x54, 1)
typ('about:start'); key(0x0D)
check(has('powered by the CoGS Web browser engine', 'Secure pages (https)', 'TLS 1.2',
          'For an enhanced browsing experience, open the full CoGS Web browser from the Start menu under Programs > Internet',
          'CoGS Web home page'), 'the card\'s part in English')
check(has('Sites for vintage computers', 'How to use it', 'Settings > Network') and not has('shows simple web pages'),
      'Marc\'s lists follow in English')
pic('start_cogs_en_1')
key(0x20); pic('start_cogs_en_2')
key(0x20); pic('start_cogs_en_3')
print('ALLES OK' if twbase.ok else 'FAIL tcwstart')
