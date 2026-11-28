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
#   - the CoGS control panel goes to *:System:CDevs, next to Apple's, when
#     a CoGS disk is given (--cogsdisk). Settings > More opens Apple's
#     Control Panel, which lists it
#   - a short list of what the system loads at every start and nobody
#     has a use for is set inactive, and one icon file goes to a folder of
#     its own (TRIM below; --no-trim leaves all of it as it is). Drivers,
#     file systems and Marinetti's link layers are left as Marc has them
#
#   - GSOS95.INIT, BOOT95, START.GS.OS and the boot picture GSOS95.SPL are
#     replaced by the ones built in this tree when the image has other
#     bytes. The picture carries the fork's build line (cogsspl.py)
#
#   python3 mkcogsimg.py [--cogsdisk <cogsall.2mg>] [--cdev <file>] [--no-trim]
#                        <image in> <image out> <CoGS.Web file> [GSOS95.S16]
#
# --cdev takes a control panel as a file on the Mac with its resource fork
# (what the ORCA build leaves) in place of the one on the CoGS disk.
#
# The image given is not changed. CoGS.Web and the control panel are not
# part of this repository; they are on the CoGS disk.
import struct, sys
sys.path.insert(0, sys.path[0])
from pdtool import Vol
from cogsicon import icon_file

LNKSZ = 72                      # plist.s: type, aux type, path (length word + characters)
LNKMAX, PRGMAX = 6, 12
APPNAME = 'CoGS.Web'
INACTIVE = ['SYSTEM/DESK.ACCS/MR.APPLE', 'SYSTEM/DESK.ACCS/DESKMAKER']

# Read at every start of the 2.1.47 image. The numbers are the blocks each
# one cost in a start on a ROM 01 IIgs from a CoGS card (3,163 block reads
# in all, about 55 seconds of reading). Inactive is the Finder's Inactive
# box (bit 15 of the aux type): the file stays and one tick in the Finder
# brings it back.
#
# Rob, 11-28: this image should suit anyone with GS/OS95, so nothing that
# stands for hardware or disks a user may own is switched off. The SCSI
# drivers (87 blocks), HS.FST (22), the DOS 3.3, DOS 3.2 and RDOS file
# systems (112) and Marinetti's PPP, SLIP, Direct Connect and MacIP link
# layers (152) stay as Marc ships them.
TRIM_INACTIVE = [
    # AppleShare aliases; there is no AppleShare FST on the image
    ('SYSTEM/SYSTEM.SETUP/EASYMOUNT', 20),
    # desk accessories: a sound chip viewer, the ZipGS panel, a game
    # patcher, the ShadowWrite editor. Control Panel stays
    ('SYSTEM/DESK.ACCS/DOCVU.CDA', 39),
    ('SYSTEM/DESK.ACCS/FTA.SUPERZIP', 25),
    ('SYSTEM/DESK.ACCS/GAMEHACKER', 6),
    ('SYSTEM/DESK.ACCS/HERMES', 79),
]
# Icon files have no inactive. GS/OS95 reads every one in *:Icons at its
# start and keeps it in memory; this one is 69 KB of icons for shareware
# games that are not on the image. It goes to a folder next to Icons, and
# dragging it back brings it back
TRIM_MOVE = [
    ('ICONS/SWAREGAME.ICONS', 'Icons.Extra', 138),
]
CDEV = 'SYSTEM/CDEVS/COGS'
CDEVNAME = 'CoGS'

def prodos_part(d):
    # a 2IMG file carries the volume behind a header
    if d[:4] == b'2IMG':
        off, ln = struct.unpack_from('<II', d, 0x18)
        return d[off:off + ln]
    return d

def case_bits(name):
    # GS/OS keeps lower case in the two version bytes: bit 15 set, bit 14 the first character
    w = 0x8000
    for i, c in enumerate(name):
        if c.islower(): w |= 0x4000 >> i
    return w

def set_case(v, path, name):
    b, off, _ = v.lookup(path)
    w = case_bits(name)
    v.d[b * 512 + off + 0x1C] = w & 0xFF        # a word, low byte first
    v.d[b * 512 + off + 0x1D] = w >> 8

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
    args = sys.argv[1:]
    trim, cogsdisk, cdevfile = True, None, None
    while args and args[0].startswith('--'):
        o = args.pop(0)
        if o == '--no-trim': trim = False
        elif o == '--cogsdisk' and args: cogsdisk = args.pop(0)
        elif o == '--cdev' and args: cdevfile = args.pop(0)
        else: print('unknown option %s' % o); sys.exit(1)
    if len(args) < 3:
        print('usage: mkcogsimg.py [--cogsdisk <cogsall.2mg>] [--cdev <file>] [--no-trim] <image in> <image out> <CoGS.Web> [GSOS95.S16]'); sys.exit(1)
    src, dst, web = args[0:3]
    app = args[3] if len(args) > 3 else 'GSOS95.S16'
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

    # the CoGS control panel, both forks, as it is on the CoGS disk
    if cogsdisk or cdevfile:
        ctmpl, caux = None, 0x0000
        if cogsdisk:
            cv = Vol(prodos_part(open(cogsdisk, 'rb').read()))
            ce = cv.lookup(CDEV)
            assert ce, '%s is not on %s' % (CDEV, cogsdisk)
            cb, coff, ci = ce
            ctmpl = bytes(cv.d[cb * 512 + coff:cb * 512 + coff + 39])
            cdata, crsrc = cv.read(ci)
            assert ci['st'] == 5 and ci['type'] == 0xC7 and crsrc, 'not a control panel file'
            caux = ci['aux']
        if cdevfile:
            cdata = open(cdevfile, 'rb').read()
            crsrc = open(cdevfile + '/..namedfork/rsrc', 'rb').read()
            assert crsrc, '%s has no resource fork' % cdevfile
        if v.lookup(CDEV): v.delete(CDEV)
        v.add_ext_file('SYSTEM/CDEVS', CDEVNAME.upper(), 0xC7, caux, cdata, crsrc, template=ctmpl)
        set_case(v, CDEV, CDEVNAME)
        d2, r2 = v.read(v.lookup(CDEV)[2])
        assert d2 == cdata and r2 == crsrc
        print('control panel: %s (%d bytes of resources)' % (CDEV, len(crsrc)))

    # the trim
    saved = 0
    if trim:
        for name, blocks in TRIM_INACTIVE:
            e = v.lookup(name)
            if not e: print('not in the image: %s' % name); continue
            b, off, _ = e
            v.d[b * 512 + off + 0x20] |= 0x80
            saved += blocks
        for name, folder, blocks in TRIM_MOVE:
            e = v.lookup(name)
            if not e: print('not in the image: %s' % name); continue
            if not v.lookup(folder.upper()):
                tb, toff, _ = v.lookup(name.split('/')[0])
                v.mkdir('', folder, template=bytes(v.d[tb * 512 + toff:tb * 512 + toff + 39]))
                set_case(v, folder.upper(), folder)
            before = v.read(e[2])
            v.move(name, folder.upper())
            moved = folder.upper() + '/' + name.split('/')[-1]
            assert not v.lookup(name) and v.read(v.lookup(moved)[2]) == before
            saved += blocks
        print('trim: %d inactive, %d moved out of Icons, about %d block reads less at a start' % (len(TRIM_INACTIVE), len(TRIM_MOVE), saved))

    # the system files built in this tree, when the image has other bytes:
    # the boot picture (boot95x.s, early.s, cogsspl.py) and GSOS95.INIT (init95/).
    # File type, aux type and dates stay
    here = sys.path[0]
    for bpath, fn in (('SYSTEM/BOOT95', 'boot95x/BOOT95'), ('SYSTEM/START.GS.OS', 'sys/START.GS.OS.95'),
                      ('SYSTEM/GSOS95.SPL', 'sys/GSOS95.SPL'),
                      ('SYSTEM/SYSTEM.SETUP/GSOS95.INIT', 'init95/GSOS95.INIT')):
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
