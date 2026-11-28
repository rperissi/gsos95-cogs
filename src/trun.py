# Start > Run takes typing (run.inc): keys, Delete, Cancel, OK with a folder
# path, the text is kept, and the message when nothing of that name is there.
src=open('t21.py').read().split("click(12,193)                      # Start")[0]
exec(src)
DP=cpu.D
dp=lambda a: cpu.rd16(DP+a)                 # WIN $B4, ERRMSG $4A, COUNT $1A
w=lambda n: cpu.rd16(ADDR+lbl[n])
def gstr(n):
    a=ADDR+lbl[n]; return bytes(cpu.mem[a+2:a+2+cpu.rd16(a)]).decode('latin-1')
def open_run():
    click(12,193); click(60,150)            # Start, Run...
bad=[]
def check(what, ok):
    print(('ok   ' if ok else 'FAIL ')+what)
    if not ok: bad.append(what)

open_run()
check('Run is open (window kind 8)', dp(0xB4)==8)
for c in 'gsos95/spiele/': key(ord(c))
check('typed text is in the field: %r' % gstr('runbuf'), gstr('runbuf')=='gsos95/spiele/')
key(0x7F)
check('Delete takes the last character', gstr('runbuf')=='gsos95/spiele')
render(cpu,'trun_a.png',3)
click(240,157)                              # Cancel
check('Cancel closes the box', w('NWIN')==0)
open_run()
check('the text is still there', gstr('runbuf')=='gsos95/spiele')
click(170,157)                              # OK
check('OK opens the folder: window kind %d, path %r, %d entries' % (dp(0xB4), gstr('pathbuf'), dp(0x1A)),
      dp(0xB4)==1 and gstr('pathbuf').upper()==':GSOS95:SPIELE' and dp(0x1A)==2)
render(cpu,'trun_b.png',3)
n0=w('NWIN')
open_run()
for i in range(20): key(0x7F)
check('Delete to empty', gstr('runbuf')=='')
for c in '*:nothing.here': key(ord(c))
key(0x0D)                                   # Return
check('nothing of that name: message %d over the Run box' % dp(0x4A), dp(0xB4)==9 and dp(0x4A)==24)
render(cpu,'trun_c.png',3)
key(0x0D)
check('the Run box is back with its text', dp(0xB4)==8 and gstr('runbuf')=='*:nothing.here')
key(0x1B)
check('Esc closes it', w('NWIN')==n0)
print('OK' if not bad else 'FAIL')
