# CoGS fork: about:engine on a machine with no CoGS card is Marc's start page,
# as any about: name he does not know, and the network is not started for it
from twbase import *
import twbase
cpu = boot()
settle()
click(101, 193)
check(w('WIN') == 21, 'the Internet window is open')
typ('about:engine'); key(0x0D)
check(bstr(0xFC00) == b'GS/OS95 Internet' and w('NLINES') > 20, 'about:engine: the start page (%r, %d lines)' % (bstr(0xFC00), w('NLINES')))
check(w('NSTATE') == 0, 'the network was not started (%d)' % w('NSTATE'))
typ('about:start'); key(0x0D)
check(bstr(0xFC00) == b'GS/OS95 Internet', 'about:start as before')
print('ALLES OK' if twbase.ok else 'FAIL tcwhome')
