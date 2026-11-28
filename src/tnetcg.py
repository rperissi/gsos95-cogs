# CoGS fork: Settings > Network with a CoGS card (netdlg.inc, the CoGS page),
# against the simulated card in slot 3.  python3 tnetcg.py [folder for pictures]
import sys
from twbase import *
import twbase
from cogssim import CoGS
OUT = sys.argv[1] if len(sys.argv) > 1 else None
card = CoGS(net)
card.dns2 = bytes([9, 9, 9, 9])
oldrd, oldwr = t3.AppCPU.io_rd, t3.AppCPU.io_wr
there = [True]
def io_rd(s, r):
    if there[0] and 0xB0 <= r <= 0xBF: return card.io_rd(r - 0xB0)
    return oldrd(s, r)
def io_wr(s, r, v):
    if 0xB0 <= r <= 0xBF: card.io_wr(r - 0xB0, v); return
    oldwr(s, r, v & 0xFF)
t3.AppCPU.io_rd, t3.AppCPU.io_wr = io_rd, io_wr
def pic(name):
    if OUT: render(twbase.cpu, '%s/%s.png' % (OUT, name), 3)
def ops(): return [x[1] for x in net.log if x[0] == 'cogs']
def fld(i):
    a = ADDR + lbl['DFLD'] + 16 * i
    return bytes(twbase.cpu.mem[a + 1:a + 1 + twbase.cpu.mem[a]]).decode()
def dns2():
    a = ADDR + lbl['DC2']
    return bytes(twbase.cpu.mem[a + 1:a + 1 + twbase.cpu.mem[a]]).decode()
def opendlg():
    while w('WIN'): key(0x1B)                      # the control panel's window from last time
    click(77, 193); dclick(40 + 12 + 30, 16 + 32 + 72 + 8)
    check(w('WIN') == 22, 'the dialog is open')
WX, WY = 40, 6
def cardplus(): click(WX + 142 + 7, WY + 24 + 6)
def cardminus(): click(WX + 126 + 7, WY + 24 + 6)
def dhcpbox(): click(WX + 10 + 5, WY + 42 + 5)
def field(i): click(WX + 112 + 10, WY + 56 + 14 * i + 6)
def test(): click(WX + 8 + 30, WY + 180 - 24 + 7)
def okbtn(): click(WX + 240 - 136 + 30, WY + 180 - 24 + 7)
def clear(n=15):
    for i in range(n): key(0x7F)

cpu = boot()
settle()
opendlg()
# 1. Automatic with a CoGS card: the card's page, DHCP, what it has now
check(w('DCSEL') == 0 and w('DCG') == 1, 'Automatic: the CoGS page is up (DCG %d)' % w('DCG'))
check(0x68 in ops() and 0x08 in ops(), 'the dialog read the record and NETINFO')
check(w('DCDH') == 1, 'the card is on DHCP')
check([fld(i) for i in range(4)] == ['192.168.2.77', '255.255.255.0', '192.168.2.1', '192.168.2.1'],
      'the fields hold the DHCP addresses: %r' % [fld(i) for i in range(4)])
check(dns2() == '9.9.9.9', 'DNS 2: %r' % dns2())
check(w('DSLOT') == 3, 'the slot is the one the card is in (%d)' % w('DSLOT'))
check(w('DSM1') in (lbl['ws_cgslot'], lbl['ws_cgslot_en']), 'message: CoGS card in slot n')
pic('netcg_a_auto_dhcp')
# 2. slot - and + do nothing here
click(WX + 216 + 7, WY + 24 + 6); click(WX + 200 + 7, WY + 24 + 6); click(WX + 200 + 7, WY + 24 + 6)
check(w('DSLOT') == 3, 'slot - and + leave the slot alone (%d)' % w('DSLOT'))
# 3. a key with DHCP on changes nothing
field(0); typ('5')
check(fld(0) == '192.168.2.77', 'DHCP: the fields are not typed into')
# 4. OK with nothing changed writes nothing to the card
okbtn()
check(not card.cfgsets, 'OK with nothing changed: no CARDCFG_SET')
f = t3.FILES.get(':SYSTEM.DISK:SYSTEM:GSOS95.NET', b'')
check(len(f) == 2048, 'GSOS95.NET written')
# 5. a fixed address
opendlg()
dhcpbox()
check(w('DCDH') == 0, 'DHCP box off')
field(0); clear(); typ('192.168.2.90')
field(3); clear(); typ('1.1.1.1')
field(4); clear(); typ('8.8.8.8')
pic('netcg_b_static_typed')
okbtn()
want = bytes([1, 192, 168, 2, 90, 255, 255, 255, 0, 192, 168, 2, 1, 1, 1, 1, 1, 8, 8, 8, 8, 0])
check(card.cfgsets == [want], 'CARDCFG_SET with the fixed record: %r' % (card.cfgsets[-1:] and card.cfgsets[-1].hex()))
# 6. open again: the record's addresses, black
opendlg()
check(w('DCDH') == 0 and fld(0) == '192.168.2.90' and fld(3) == '1.1.1.1' and dns2() == '8.8.8.8',
      'opened again: the fixed addresses (%r %r %r)' % (fld(0), fld(3), dns2()))
pic('netcg_c_static')
# 7. a field that is not an address: no write, the message, the cursor there
field(1); clear(); typ('255.255.')
n = len(card.cfgsets)
okbtn()
check(len(card.cfgsets) == n and w('DSM1') in (lbl['ws_badip'], lbl['ws_badip_en']) and w('DFOC') == 1,
      'a bad mask: not written, cursor in field %d' % w('DFOC'))
pic('netcg_d_bad')
clear(); typ('255.255.0.0')
# 8. Test writes the record, then starts the card and asks DNS
test()
check(card.cfgsets[-1][5:9] == bytes([255, 255, 0, 0]), 'Test wrote the record first')
check(w('NCARD') == 2 and w('DSM1') in (lbl['ws_cogsok'], lbl['ws_cogsok_en']), 'Test: CoGS card ready (NCARD %d)' % w('NCARD'))
check(w('DSM2') in (lbl['ws_dnsok'], lbl['ws_dnsok_en']), 'Test: DNS answered')
pic('netcg_e_test')
# 9. back to DHCP: the fixed addresses stay in the record, the mode goes to 0
dhcpbox()
check(w('DCDH') == 1, 'DHCP box on')
okbtn()
r = card.cfgsets[-1]
check(r[0] == 0 and r[1:5] == bytes([192, 168, 2, 90]) and r[17:21] == bytes([8, 8, 8, 8]),
      'back to DHCP: mode 0, the fixed addresses kept: %s' % r.hex())
opendlg()
check(w('DCDH') == 1 and fld(0) == '192.168.2.77', 'opened again: DHCP and its address (%r)' % fld(0))
# 10. the other cards' pages: Uthernet II has the saved addresses, CoGS has the card's page again
cardplus()
check(w('DCSEL') == 1 and w('DCG') == 0, 'Uthernet II: its own page')
check(fld(0) != '192.168.2.77', 'Uthernet II: the saved address, not the card\'s (%r)' % fld(0))
pic('netcg_f_uthernet')
cardplus()
check(w('DCSEL') == 2 and w('DCG') == 1 and fld(0) == '192.168.2.77', 'CoGS picked: the card\'s page (DCSEL %d)' % w('DCSEL'))
pic('netcg_g_cogs')
key(0x1B)
# 11. a card with no record (old firmware): the page as it was
card.nocfg = True
opendlg()
check(w('DCG') == 0, 'no record: Marc\'s page')
cardplus(); cardplus()
check(w('DCSEL') == 2 and w('DCG') == 0, 'CoGS picked, no record: "The card sets the address"')
pic('netcg_h_norecord')
key(0x1B)
# 12. no card at all
card.nocfg = False; there[0] = False
setw('NSTATE', 0); setw('NCARD', 0)
opendlg()
check(w('DCG') == 0, 'no card: Marc\'s page')
pic('netcg_i_nocard')
print('ALLES OK' if twbase.ok else 'FAIL CoGS page')
