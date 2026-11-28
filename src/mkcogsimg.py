# Makes the CoGS edition of a GS/OS95 image:
#   - *:System:GSOS95 is replaced by the app built here (GSOS95.S16)
#   - CoGS.Web goes to the root of the volume (type S16)
#   - a desktop shortcut points at it (*:System:GSOS95.LNK, list 0 of
#     plist.s). Start > Programs > Internet > CoGS Web is in the app
#   - its icon goes to *:Icons as a Finder icon file (cogsicon.py)
#   - the desk accessory Mr.Apple is set inactive (the file stays). It
#     installs a heartbeat task that turns color 1 of palettes 1 to 5 round
#     every ten ticks in any program that starts the Desk Manager. CoGS Web
#     gives those palettes to the pictures on a page, so they flashed
#   - DeskMaker is set inactive too. It draws the Finder's desktop picture
#     in any program that starts the Window Manager, so it came up when
#     CoGS Web started and stayed until GS/OS95 was back
#
#   python3 mkcogsimg.py <image in> <image out> <CoGS.Web file> [GSOS95.S16]
#
# The image given is not changed. CoGS.Web is not part of this repository;
# it is the program from the CoGS Web disk.
import struct, sys
sys.path.insert(0, sys.path[0])
from pdtool import Vol
from cogsicon import icon_file

LNKSZ = 72                      # plist.s: type, aux type, path (length word + characters)
LNKMAX, PRGMAX = 6, 12
APPNAME = 'CoGS.Web'
INACTIVE = ['SYSTEM/DESK.ACCS/MR.APPLE', 'SYSTEM/DESK.ACCS/DESKMAKER']

def case_bits(name):
    # GS/OS keeps lower case in the two version bytes: bit 15 set, bit 14 the first character
    w = 0x8000
    for i, c in enumerate(name):
        if c.islower(): w |= 0x4000 >> i
    return w

def set_case(v, path, name):
    b, off, _ = v.lookup(path)
    w = case_bits(name)
    v.d[b * 512 + off + 0x1C] = w >> 8
    v.d[b * 512 + off + 0x1D] = w & 0xFF

def entry(ftype, aux, path):
    p = path.encode()
    assert len(p) <= 64
    return struct.pack('<HHH', ftype, aux, len(p)) + p.ljust(LNKSZ - 6, b'\0')

def add_to_list(v, fname, maxn, ent, path):
    # count word, then entries; ours goes in if no entry has the path yet
    old = v.lookup('SYSTEM/' + fname)
    items = []
    if old:
        data, _ = v.read(old[2])
        n = struct.unpack_from('<H', data, 0)[0] if len(data) >= 2 else 0
        items = [bytes(data[2 + i * LNKSZ:2 + (i + 1) * LNKSZ]) for i in range(n)]
        v.delete('SYSTEM/' + fname)
    def path_of(e):
        n = struct.unpack_from('<H', e, 4)[0]
        return e[6:6 + n].decode('latin-1').upper()
    if not any(path_of(e) == path.upper() for e in items):
        if len(items) >= maxn:
            print('%s is full (%d), no entry added' % (fname, maxn))
        else:
            items.append(ent)
    data = struct.pack('<H', len(items)) + b''.join(items)
    v.add_file('SYSTEM', fname.upper(), 0x06, 0x0000, data)
    set_case(v, 'SYSTEM/' + fname, fname)

def main():
    if len(sys.argv) < 4:
        print(__doc__ or 'usage: mkcogsimg.py <image in> <image out> <CoGS.Web> [GSOS95.S16]'); sys.exit(1)
    src, dst, web = sys.argv[1:4]
    app = sys.argv[4] if len(sys.argv) > 4 else 'GSOS95.S16'
    v = Vol(open(src, 'rb').read())

    # the app, as update_app.py does it
    b, off, _ = v.lookup('SYSTEM/GSOS95')
    tmpl = bytes(v.d[b * 512 + off:b * 512 + off + 39])
    v.delete('SYSTEM/GSOS95')
    v.add_file('SYSTEM', 'GSOS95', 0xB3, 0xDB03, open(app, 'rb').read(), template=tmpl)

    # CoGS.Web at the root
    if v.lookup(APPNAME.upper()): v.delete(APPNAME.upper())
    v.add_file('', APPNAME.upper(), 0xB3, 0x0000, open(web, 'rb').read())
    set_case(v, APPNAME.upper(), APPNAME)

    # the shortcut and the Start menu entry carry the full path, as act_link stores it
    path = ':%s:%s' % (v.name, APPNAME)
    ent = entry(0x00B3, 0x0000, path)
    add_to_list(v, 'GSOS95.LNK', LNKMAX, ent, path)

    # the icon: a Finder icon file that names the program
    ICN = 'CoGS.Web.Icons'
    if v.lookup('ICONS/' + ICN.upper()): v.delete('ICONS/' + ICN.upper())
    v.add_file('ICONS', ICN.upper(), 0xCA, 0x0000, icon_file(APPNAME.upper(), 0xB3, 0))
    set_case(v, 'ICONS/' + ICN.upper(), ICN)

    # desk accessories inactive: bit 15 of the aux type, as the Finder's Inactive box sets it
    for name in INACTIVE:
        e = v.lookup(name)
        if e:
            b, off, _ = e
            v.d[b * 512 + off + 0x20] |= 0x80
            print('inactive: %s' % name)

    # the boot picture files built in this tree (boot95x.s, early.s), when
    # the image has other bytes. File type, aux type and dates stay
    here = sys.path[0]
    for bpath, fn in (('SYSTEM/BOOT95', 'boot95x/BOOT95'), ('SYSTEM/START.GS.OS', 'sys/START.GS.OS.95')):
        new = open(here + '/' + fn, 'rb').read()
        e = v.lookup(bpath)
        if not e:
            print('not in the image: %s' % bpath); continue
        if v.read(e[2])[0] == new: continue
        b, off, _ = e
        tmpl = bytes(v.d[b * 512 + off:b * 512 + off + 39])
        v.delete(bpath)
        folder, name = bpath.rsplit('/', 1)
        v.add_file(folder, name, tmpl[16], tmpl[31] | tmpl[32] << 8, new, template=tmpl)
        b2, off2, _ = v.lookup(bpath)
        v.d[b2 * 512 + off2 + 28:b2 * 512 + off2 + 30] = tmpl[28:30]
        assert v.read(v.lookup(bpath)[2])[0] == new
        print('replaced: %s (%d bytes)' % (bpath, len(new)))

    d, _ = v.read(v.lookup('SYSTEM/GSOS95')[2])
    assert d == open(app, 'rb').read()
    d, _ = v.read(v.lookup(APPNAME.upper())[2])
    assert d == open(web, 'rb').read()
    open(dst, 'wb').write(v.d)
    print('ok: %s, shortcut to %s, free blocks %d' % (dst, path, v.free_count()))

main()
