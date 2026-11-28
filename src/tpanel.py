# CoGS fork: the CoGS card's panel (cogspanel.inc, window kind 29), against
# the simulated CoGS card in slot 3.  python3 tpanel.py [folder for pictures]
import sys
from twbase import *
import twbase
from cogssim import CoGS
OUT = sys.argv[1] if len(sys.argv) > 1 else None
card = CoGS(net)
card.mac = bytes([0x02, 0xC0, 0x65, 0x10, 0x20, 0x30]); card.dns2 = bytes([9, 9, 9, 9])
card.mounts = {1: b'https://disks.a2cogs.com/disks/GSOS95-CoGS.hdv',
               2: b'https://disks.a2cogs.com/disks/a-very-long-folder-name/another-folder/and-one-more/Communications.2mg',
               4: b'http://192.168.2.10/work.po'}
import datetime
T0 = int((datetime.datetime(2026, 11, 28, 19, 40, 5) - datetime.datetime(1904, 1, 1)).total_seconds())
card.ltime = (1, 1, T0)                            # local time, seconds since 1904
oldrd, oldwr = t3.AppCPU.io_rd, t3.AppCPU.io_wr
there = [True]
def io_rd(s, r):
    if there[0] and 0xB0 <= r <= 0xBF: return card.io_rd(r - 0xB0)
    return oldrd(s, r)
def io_wr(s, r, v):
    if 0xB0 <= r <= 0xBF: card.io_wr(r - 0xB0, v); return
    oldwr(s, r, v & 0xFF)
t3.AppCPU.io_rd, t3.AppCPU.io_wr = io_rd, io_wr
def buf(off, n=1):
    b = w('NWB') << 16
    return bytes(twbase.cpu.mem[b + off:b + off + n])
def pic(name):
    if OUT: render(twbase.cpu, '%s/%s.png' % (OUT, name), 3)
def ops(): return [x[1] for x in net.log if x[0] == 'cogs']
def panel():                                        # Start > Settings, then the eighth entry
    click(67, 193)
    for i in range(8): key(0x15)
    key(0x0D)
# where things are on the screen: the window is 240 wide at x 40, y 8
WX0, WY0 = 40, 8
def tab(n): click(WX0 + 6 + 54 * n + 26, WY0 + 24)
def button(n): click(WX0 + 62 + 60 * n + 27, WY0 + 158)

cpu = boot(); settle()
check(w('NDAON') == 1, 'a CoGS card in the machine: the desk tools are started at startup (for the card\'s CDA)')
click(67, 193)
check(w('WIN') == 6, 'Settings window open (WIN %d)' % w('WIN'))
pic('panel-settings')
for i in range(8): key(0x15)
check(w('CPSEL') == 7, 'eighth entry selected')
pic('panel-settings-sel')
key(0x0D)
check(w('WIN') == 29, 'CoGS opens the panel (WIN %d)' % w('WIN'))
check(w('PNCARD') == 0 and w('PNVAL') == 1 and w('PNTAB') == 0, 'card found, Status page loaded')
check(buf(0xF070, 2) == bytes([1, 31]) and buf(0xF001, 4) == bytes([192, 168, 2, 77]), 'PING and NETINFO are in the buffer')
check(buf(0xF066, 2) == bytes([212, 0]), 'STATUS is in the buffer')
pic('panel-status-de')

# Wi-Fi
net.log.clear()
tab(1)
check(w('PNTAB') == 1 and w('PNN') == 3 and w('PNMSG') == 0, 'Wi-Fi page: three networks (%d, message %d)' % (w('PNN'), w('PNMSG')))
check(ops() == [0x08, 0x02], 'NETINFO, then WIFI_SCAN: %s' % ops())
pic('panel-wifi-de')
key(0x0A)
check(w('PNSEL') == 1, 'arrow down: second network')
button(1)
check(w('PNMSG') == 12 and not card.joins, 'Connect without a password asks for one')
typ('falsch')
check(buf(0xF080, 7) == b'\x06falsch', 'typing goes to the password')
key(0x7F)
check(buf(0xF080, 1) == b'\x05', 'Delete takes one away')
pic('panel-wifi-typed')
key(0x0D)
check(card.joins == [(b'Gast', b'falsc')], 'Return sends WIFI_JOIN: %s' % card.joins)
check(w('PNMSG') == 4 and card.saved is None, 'wrong password: message, nothing saved')
check(w('NSTATE') == 0, 'the network is down after that')
pic('panel-wifi-wrong')
for i in range(5): key(0x7F)
typ('gast1234')
click(WX0 + 196, WY0 + 120)
check(w('PNSHOW') == 1, 'Show: the password as typed')
pic('panel-wifi-show')
net.log.clear()
button(1)
check(card.joins[-1] == (b'Gast', b'gast1234') and card.saved == (b'Gast', b'gast1234'), 'joined and saved: %s' % (card.saved,))
check(w('PNMSG') == 3, 'message: connected')
check(ops()[:3] == [0x03, 0x04, 0x08], 'WIFI_JOIN, WIFI_SAVE, NETINFO: %s' % ops())
check(buf(0xF01C, 5) == b'\x04Gast', 'the page shows the new network')
pic('panel-wifi-joined')
click(WX0 + 60, WY0 + 48 + 25)                      # third row: an open network
check(w('PNSEL') == 2 and buf(0xF080, 1) == b'\x00', 'click picks a network and clears the password')
button(1)
check(card.joins[-1] == (b'Cafe offen', b'') and card.saved == (b'Cafe offen', b''), 'an open network joins without a password')
card.scanbusy = 1
button(0)
check(w('PNMSG') == 10 and w('PNN') == 0, 'Scan while the card is busy: message')
card.nets = [(-40 - 3 * i, i & 1, b'Netz %d' % i) for i in range(11)]
button(0)
check(w('PNN') == 11 and w('PNMSG') == 0, 'Scan again: eleven networks')
for i in range(8): key(0x0A)
check(w('PNSEL') == 8 and w('PNTOP') == 3, 'the list follows the selection (top %d)' % w('PNTOP'))
pic('panel-wifi-long')
click(WX0 + 222, WY0 + 53); check(w('PNTOP') == 2, 'arrow up scrolls')
click(WX0 + 222, WY0 + 102); click(WX0 + 222, WY0 + 102); check(w('PNTOP') == 4, 'arrow down scrolls')
card.nets = [(-45, 1, b'A' * 32)] * 24               # the longest reply: 24 x 35 + 1 = 841 bytes
button(0)
check(w('PNN') == 24, 'a full scan reply fits (%d networks)' % w('PNN'))

# Drives
net.log.clear()
key(0x15)
check(w('PNTAB') == 2 and w('PNN') == 4 and w('PNVAL') == 1, 'Drives page: slot 3 shows four drives')
check(ops() == [0x56] * 4, 'one VOL_MOUNT_GET for each drive')
check(buf(0xF130, 3) == bytes([0, 1, 46]) and buf(0xF133, 8) == b'https://', 'drive 1 is in the buffer')
pic('panel-drives-de')
key(0x0A); check(w('PNSEL') == 1, 'arrow down: drive 2')
pic('panel-drives-2')
click(WX0 + 60, WY0 + 37 + 35); check(w('PNSEL') == 3, 'click: drive 4')
button(0); check(w('PNSEL') == 3 and w('PNVAL') == 1, 'Refresh keeps the row')
net.log.clear(); key(ord('r')); check(ops() == [0x56] * 4, 'R is Refresh')

# Clock
key(0x15)
check(w('PNTAB') == 3 and w('PNVAL') == 1, 'Clock page')
check(buf(0xF130, 7) == bytes([0xEA, 0x07, 11, 28, 19, 40, 5]), 'card time 2026-11-28 19:40:05: %s' % list(buf(0xF130, 7)))
g = buf(0xF138, 7); print('IIgs clock in the buffer:', g[0] | g[1] << 8, list(g[2:]))
pic('panel-clock-de')
button(1)
check(w('PNMSG') == 8, 'Set clock: message (%d)' % w('PNMSG'))
check((w('NT_Y'), w('NT_M'), w('NT_D'), w('NT_H'), w('NT_MI')) == (2026, 10, 28, 19, 40), 'the time handed to WriteTimeHex')
pic('panel-clock-set')
card.ltime = (0, 0, 0)
button(0)
check(w('PNVAL') == 1, 'no time on the card: the page still shows')
button(1)
check(w('PNMSG') == 9, 'Set clock without a time on the card: message')
pic('panel-clock-notime')
card.ltime = (1, 1, T0); setw('PNMSG', 0)
key(ord('s')); check(w('PNMSG') == 8, 'S is Set clock')

# English, and the keys
cpu.wr16(cpu.D + 0x54, 1); card.ltime = (1, 0, T0)
key(0x15); check(w('PNTAB') == 0, 'arrow right from the last page: Status')
pic('panel-status-en')
key(0x08); check(w('PNTAB') == 3, 'arrow left: Clock')
pic('panel-clock-en')
key(0x08); pic('panel-drives-en')
card.nets = [(-48, 1, b'Labor'), (-71, 1, b'Gast'), (-83, 0, b'Cafe offen')]
key(0x08); pic('panel-wifi-en')
key(0x1B); check(w('WIN') != 29, 'Esc closes')
cpu.wr16(cpu.D + 0x54, 0)

# the card stops answering
panel()
check(w('WIN') == 29 and w('PNVAL') == 1, 'open again')
card.cmd = lambda op, p: None
tick = [0]
crd = t3.AppCPU.io_rd
def io_rd2(s, r):                                   # nothing comes: skip the wait
    v = crd(s, r)
    if 0xB0 <= r <= 0xBF:
        tick[0] += 1
        if tick[0] % 50 == 0: s.tickofs = getattr(s, 'tickofs', 0) + 310
    return v
t3.AppCPU.io_rd = io_rd2
button(0)
check(w('PNVAL') == 0 and w('PNMSG') == 5, 'no answer: message, page empty')
pic('panel-noanswer')
button(2); check(w('WIN') != 29, 'OK closes')

# no card, and the network on another card
there[0] = False
panel()
check(w('WIN') == 29 and w('PNCARD') == 1, 'no card in the machine: the panel says so (%d)' % w('PNCARD'))
pic('panel-nocard')
key(0x15); key(0x0A); typ('x'); button(0); button(1)
check(w('PNTAB') == 1 and w('PNVAL') == 0, 'pages can be looked at, nothing is sent')
key(0x0D); check(w('WIN') != 29, 'Return closes')
there[0] = True
setw('NSTATE', 1); setw('NCARD', 1)
panel()
check(w('PNCARD') == 2, 'network running on another card: the panel says so')
pic('panel-othercard')
key(0x1B); setw('NSTATE', 0); setw('NCARD', 0)
print('ALLES OK' if twbase.ok else 'FEHLER')
