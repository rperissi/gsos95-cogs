# CoGS fork: the card's network tools in the MS-DOS prompt (doscogs.inc),
# against the simulated CoGS card in slot 3
from twbase import *
import twbase
from cogssim import CoGS
card = CoGS(net)
card.mac = bytes([0x02, 0xC0, 0x65, 0x10, 0x20, 0x30]); card.dns2 = bytes([9, 9, 9, 9])
oldrd, oldwr = t3.AppCPU.io_rd, t3.AppCPU.io_wr
def io_rd(s, r):
    if 0xB0 <= r <= 0xBF: return card.io_rd(r - 0xB0)
    return oldrd(s, r)
def io_wr(s, r, v):
    if 0xB0 <= r <= 0xBF: card.io_wr(r - 0xB0, v); return
    oldwr(s, r, v & 0xFF)
t3.AppCPU.io_rd, t3.AppCPU.io_wr = io_rd, io_wr
H = b'HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\n'
net.dns['example.com'] = '93.184.216.34'
net.pages[('93.184.216.34', 80, '/')] = H + b'ok'
net.pages[('93.184.216.34', 443, '/')] = H + b'ok'
net.dns['icanhazip.com'] = '104.16.184.241'
net.pages[('104.16.184.241', 80, '/')] = H + b'203.0.113.9\n'
net.dns['quiet.test'] = '10.7.7.7'                 # drops echoes, answers on port 80
net.pages[('10.7.7.7', 80, '/')] = H + b'ok'
card.noecho.add('10.7.7.7')
net.dns['dead.test'] = '10.8.8.8'                  # drops echoes, nothing on port 80
card.noecho.add('10.8.8.8'); card.filtered.add(('10.8.8.8', 80))
card.more['example.com'] = ['93.184.216.35']
card.routes['example.com'] = ['192.168.2.1', '10.0.0.1', None, '62.1.2.3']
def scr(): return [r.rstrip() for r in term_rows(25)]
def has(t): return any(t in r for r in scr())
def n(t): return sum(1 for r in scr() if t in r)
def show(): print('\n'.join(r for r in scr() if r))
def cmd(t): typ(t); key(0x0D); settle()
def esc(): twbase.cpu.events.append((3, 300, 20, 0x1B, 0))
cpu = boot(); settle()
def skipsec(op):                                   # PING waits a second between echoes: move the clock on
    if op in (0x0C, 0x0D): twbase.cpu.tickofs = getattr(twbase.cpu, 'tickofs', 0) + 60
card.hook = skipsec
crd = t3.AppCPU.io_rd
def io_rd2(s, r):                                  # a probe the card never answers: skip the 10 s wait
    v = crd(s, r)
    if card.waiting > 40: card.waiting = 0; s.tickofs = getattr(s, 'tickofs', 0) + 610
    return v
t3.AppCPU.io_rd = io_rd2
net.dns['gone.test'] = '10.9.9.9'                  # drops echoes, and the connect never ends
card.noecho.add('10.9.9.9'); card.silent.add(('10.9.9.9', 80)); card.silent.add(('10.9.9.9', 81))
key(9); key(0x15); key(0x15); key(0x0A); key(0x0A); key(0x0D)   # Werkzeuge > MS-DOS
check(w('DOSON') == 1, 'MS-DOS offen')

cmd('ping example.com'); show()
check(w('NCARD') == 2, 'CoGS found')
check(has('example.com [93.184.216.34]:') and n('Antwort von 93.184.216.34: Zeit=') == 4, 'PING: four ICMP echoes')
check(has('Gesendet = 4, Empfangen = 4, Verloren = 0 (0% Verlust)'), 'PING: packets')
check(has('Minimum = 23ms, Maximum = 26ms, Mittelwert = 24ms'), 'PING: times')
check(sum(1 for x in net.log if x == ('cicmp', 'example.com')) == 4 and not any(x[0] == 'ctcpping' for x in net.log), 'PING: ICMP only')

cmd('cls'); cmd('ping -n 2 93.184.216.34'); show()
check(has('93.184.216.34:') and not has('[') and n('Antwort von') == 2 and has('Gesendet = 2'), 'PING -n 2 with a number')

card.seen[0x0D] = 0; card.after[0x0D] = (6, esc)
cmd('cls'); cmd('ping -t example.com'); show()
del card.after[0x0D]
check(n('Antwort von') >= 5 and has('Ping-Statistik') and has('Empfangen = '), 'PING -t runs until Esc, then the statistics')

# options behind the host, as Windows takes them (Rob, 11-28: "ping google.com -t" stopped at four)
card.seen[0x0D] = 0; card.after[0x0D] = (7, esc)
cmd('cls'); cmd('ping example.com -t'); show()
del card.after[0x0D]
check(has('example.com [93.184.216.34]:') and n('Antwort von') >= 6 and has('Ping-Statistik'), 'PING host -t runs until Esc')
cmd('cls'); cmd('ping example.com -n 2'); show()
check(has('example.com [93.184.216.34]:') and n('Antwort von') == 2 and has('Gesendet = 2'), 'PING host -n 2')
cmd('cls'); cmd('ping -n 3 example.com /n 1'); show()
check(n('Antwort von') == 1 and has('Gesendet = 1'), 'PING: the later option counts')
cmd('cls'); cmd('ping  example.com   -n   2  '); show()
check(n('Antwort von') == 2 and has('Gesendet = 2'), 'PING: spaces between the words')
cmd('cls'); cmd('ping -t')
check(not has('Statistik') and not has('Antwort von'), 'PING -t with no host asks for one')

cmd('cls'); cmd('ping quiet.test'); show()
check(n('ms (TCP-Port 80)') == 4 and has('Verloren = 0'), 'PING: TCP port 80 when no echo comes back')
cmd('cls'); cmd('ping -n 2 dead.test'); show()
check(n('Zeit') >= 2 and has('Gesendet = 2, Empfangen = 0, Verloren = 2 (100% Verlust)'), 'PING: nothing answers')
cmd('cls'); cmd('ping gibtsnicht.test')
check(has('nicht gefunden') and not has('Statistik'), 'PING: unknown name')
card.icmp = False
cmd('cls'); cmd('ping -n 3 example.com'); show()
check(n('ms (TCP-Port 80)') == 3 and sum(1 for x in net.log[-12:] if x[0] == 'cicmp') == 1, 'PING: a card without ICMP is asked once')
card.icmp = True

cmd('cls'); cmd('tracert example.com'); show()
r = scr()
check(has('Routenverfolgung zu example.com [93.184.216.34]') and has('maximal 30 Abschnitte'), 'TRACERT: heading')
check(any(x.startswith('  1') and x.endswith('192.168.2.1') for x in r) and any(x.startswith('  3     *') for x in r)
      and any(x.startswith('  5') and x.endswith('93.184.216.34') for x in r) and has('Ablaufverfolgung beendet'), 'TRACERT: five hops, one silent')
check(not any(x == ('ctrace', 'example.com', 6) for x in net.log), 'TRACERT: stops at the target')
cmd('cls'); cmd('tracert -h 2 example.com')
check(has('maximal 2 Abschnitte') and not any(x.startswith('  3') for x in scr()), 'TRACERT -h 2')

cmd('cls'); cmd('tracert example.com -h 2')
check(has('maximal 2 Abschnitte') and not any(x.startswith('  3') for x in scr()), 'TRACERT host -h 2')

cmd('cls'); cmd('nslookup example.com'); show()
check(has('Server:   192.168.2.1') and has('Name:     example.com') and has('Adresse:  93.184.216.34') and has('Adresse:  93.184.216.35'), 'NSLOOKUP: both addresses')
cmd('nslookup gibtsnicht.test')
check(has('nicht gefunden'), 'NSLOOKUP: unknown name')

cmd('cls'); cmd('portchk example.com 443'); cmd('portchk example.com 25'); cmd('tcping dead.test'); show()
check(has('Port 443 auf 93.184.216.34 ist offen (') and has('Port 25 ist geschlossen') and has('Port 80 antwortet nicht'), 'PORTCHK: open, closed, silent')

cmd('cls'); cmd('portchk gone.test 81'); show()
check(has('Port 81 antwortet nicht'), 'PORTCHK: no reply frame in 10 s reads as no answer')
card.frame(0x8C, bytes([3, 0, 0, 10, 9, 9, 9]))    # that probe's reply turns up late
cmd('portchk example.com 443')
check(n('Port 443 auf 93.184.216.34 ist offen') == 1, 'PORTCHK: a late reply is not taken for the next one')
k = len(net.log)
cmd('cls'); cmd('ping -n 3 gone.test'); show()
check(has('Gesendet = 3, Empfangen = 0, Verloren = 3 (100% Verlust)') and sum(1 for x in net.log[k:] if x[0] == 'ctcpping') == 1
      and sum(1 for x in net.log[k:] if x[0] == 'cicmp') == 3, 'PING: one TCP probe without a reply, then echoes only')

cmd('cls'); cmd('myip'); show()
check(has('Adresse im LAN. . . : 192.168.2.77') and has('ffentliche Adresse : 203.0.113.9'), 'MYIP')

cmd('cls'); cmd('nettest'); show()
check(has('DNS . . . . . . . . : in Ordnung, 93.184.216.34') and has('TCP, Port 80. . . . : in Ordnung, ')
      and has('TLS, Port 443 . . . : in Ordnung, Zertifikat gepr'), 'NETTEST')
check(('cconnect', 'example.com', 443, 1) in net.log, 'NETTEST: TLS connect went to the card')
card.certbad.add('example.com')
cmd('cls'); cmd('nettest')
check(has('Zertifikat ung'), 'NETTEST: bad certificate')
card.certbad.clear()

cmd('cls'); cmd('ipconfig'); show()
check(has('Netzwerkkarte . . . : CoGS in Slot 3, Firmware 1.31') and has('Verbindung. . . . . : WLAN "Labor", -56 dBm')
      and has('IP-Adresse. . . . . : 192.168.2.77') and has('Standardgateway . . : 192.168.2.1') and not has('Physische'), 'IPCONFIG')
card.gsip = bytes([192, 168, 2, 78])
cmd('cls'); cmd('ipconfig /all'); show()
check(has('DNS-Server. . . . . : 192.168.2.1') and any(x.strip() == '9.9.9.9' for x in scr())
      and has('Physische Adresse . : 02-C0-65-10-20-30') and has('Marinetti-Adresse GS: 192.168.2.78')
      and has('Kartenspeicher frei : 212 KB') and has('Offene Verbindungen : 0'), 'IPCONFIG /ALL')
cmd('cls'); cmd('ipconfig -all')
check(has('Physische Adresse . : 02-C0-65-10-20-30'), 'IPCONFIG -all')
render(cpu, 'tdoscogs.png', 3)

twbase.cpu.wr16(twbase.cpu.D + 0x54, 1)            # English
cmd('cls'); cmd('ping example.com'); show()
check(has('Pinging example.com [93.184.216.34]:') and n('Reply from 93.184.216.34: time=') == 4
      and has('Packets: Sent = 4, Received = 4, Lost = 0 (0% loss),') and has('Minimum = '), 'PING in English')
cmd('cls'); cmd('tracert example.com'); show()
check(has('Tracing route to example.com [93.184.216.34]') and has('over a maximum of 30 hops:') and has('Request timed out.') and has('Trace complete.'), 'TRACERT in English')
cmd('cls'); cmd('help'); show()
check(has('TRACERT') and has('PORTCHK') and has('NETTEST') and has('IPCONFIG') and has('FINGER') and has('colors'), 'HELP lists the tools')
print('ALLES OK' if twbase.ok else 'FAIL')
