# Settings > Mouse, the "fast mouse" box: the value kept in Battery RAM $33
# by ROM version, and the firmware call that makes it count at once
import sys; sys.path.insert(0,'.')
from t3 import *
import t3
from emu import run, render
lbl = {l.split()[2].lstrip('.'): int(l.split()[1],16) for l in open('app.lbl')}
ADDR=0x030400; ML = ADDR + lbl['mainloop']
cpu = boot_app(ADDR)
def settle(maxn=8_000_000):
    run(cpu, 30)
    while True:
        if run(cpu, maxn, stop_at=ML) and not cpu.events: return
def key(c):
    cpu.events.append((3,160,100,c)); settle(); settle()
def click(h,v):
    cpu.events += [(0,h,v,0)]; settle()
    cpu.events += [(1,h,v,0),(2,h,v,0)]; settle(); settle()
def org():
    D = cpu.rd16(ADDR + lbl['MYDP'])
    s=lambda v: v-65536 if v>32767 else v
    return 40 + s(cpu.rd16(D + 8)), 16 + s(cpu.rd16(D + 0x0A))
def var(n): return cpu.rd16(ADDR + lbl[n])
def win(): return cpu.rd16(cpu.rd16(ADDR+lbl['MYDP'])+0xB4)
bad = []
def check(name, ok, got=''):
    print('%-66s %s %s' % (name, 'ok' if ok else 'FALSCH', got))
    if not ok: bad.append(name)
def calls(): return list(getattr(cpu, 'bramsetup', []))

settle()
key(9); key(0x0A); key(0x0A); key(0x0A); key(13)  # Start > Settings
assert win() == 6, win()
def open_mouse():
    while var('CPSEL') != 1: key(0x15 if var('CPSEL') < 1 else 0x08)
    key(13)
    assert win() == 17, win()
    return org()
def box(): return cpu.rd16(ADDR + lbl['sval'] + 2)
def tick():
    x, y = org()
    click(x+96+5, y+30+22+5)

# ---- ROM 01: 0 slow, 1 fast
cpu.mem[0xFFFB59] = 1
t3.BRAM[0x33] = 0
open_mouse()
check('ROM 01, stored 0: the box is off', box() == 0, box())
tick()
check('a click sets the box', box() == 1, box())
key(13)
c = calls()
check('ROM 01: OK stores 1', t3.BRAM[0x33] == 1, t3.BRAM[0x33])
check('the firmware is told once', len(c) == 1, len(c))
check('called in 8 bit mode with C set and data bank 0, value already stored',
      c and c[-1] == (1, 1, 1, 0, 1), c[-1:] )
check('back in the Settings window', win() == 6, win())
open_mouse()
check('ROM 01, stored 1: the box is on', box() == 1, box())
key(13)
check('OK with the box untouched: nothing stored, no call', t3.BRAM[0x33] == 1 and len(calls()) == 1, (t3.BRAM[0x33], len(calls())))
open_mouse(); tick(); key(13)
check('ROM 01: box off stores 0, firmware told', t3.BRAM[0x33] == 0 and len(calls()) == 2, (t3.BRAM[0x33], len(calls())))
open_mouse(); tick(); key(27)
check('Esc: nothing stored, no call', t3.BRAM[0x33] == 0 and len(calls()) == 2 and win() == 6, (t3.BRAM[0x33], len(calls()), win()))

# ---- ROM 3: 0 to 4, the mouse's high resolution from 2 up
cpu.mem[0xFFFB59] = 3
for v, want in ((0, 0), (1, 0), (2, 1), (3, 1), (4, 1)):
    t3.BRAM[0x33] = v
    open_mouse()
    check('ROM 3, stored %d: the box is %s' % (v, 'on' if want else 'off'), box() == want, box())
    key(13)
    check('  and OK leaves the %d' % v, t3.BRAM[0x33] == v and len(calls()) == 2, (t3.BRAM[0x33], len(calls())))
t3.BRAM[0x33] = 1
open_mouse(); tick(); key(13)
check('ROM 3: box on stores 3 (Fast), firmware told', t3.BRAM[0x33] == 3 and len(calls()) == 3, (t3.BRAM[0x33], len(calls())))
open_mouse(); tick(); key(13)
check('ROM 3: box off stores 0, firmware told', t3.BRAM[0x33] == 0 and len(calls()) == 4, (t3.BRAM[0x33], len(calls())))
check('the double click time is still read', var('DBLT') == 32, var('DBLT'))
render(cpu, 'tmouse.png', 3)
print('ALLES OK' if not bad else 'FEHLER: %s' % bad)
sys.exit(1 if bad else 0)
