# The CoGS Web icon as a Finder icon file (file type $CA) for *:Icons.
# GS/OS95 reads the icon files there (icons.s) and shows a program's own
# icon in the Explorer and, in this fork, on a desktop shortcut.
#
# The art is drawn for GS/OS95's palette (assets.py PAL): a steel gear,
# black line round it and light from the top left, a globe in the hole.
# Apple's Finder reads the same pixels through its 640 mode colors and
# shows a yellowish gear; the file is made for GS/OS95.
#
#   python3 cogsicon.py <out file>      writes the icon file
import struct, sys

# letters as in assets.py CM: color numbers of the GS/OS95 palette
CM = {'.': None, 'k': 0, 'd': 1, 'b': 4, 'c': 11, 'n': 13, 'g': 14, 'w': 15}

BIG = """
......kkk......
...k..kwk..k...
..kwk.kgk.kgk..
.kwggkgggkggdk.
..kwggggggggk..
...kwgcwbgdk...
kkkwgccwbbgdkkk
kwgggwwwwwggddk
kkkwgbbwbbgdkkk
...kggbwbgdk...
..kgggggggddk..
.kggdkdddkdddk.
..kgk.kdk.kdk..
...k..kdk..k...
......kkk......
"""

SMALL = """
...nnn...
.n.nnn.n.
..nnnnn..
nnnwwwnnn
nnnwcwnnn
nnnwwwnnn
..nnnnn..
.n.nnn.n.
...nnn...
"""

def icon(art):
    rows = art.strip('\n').split('\n')
    w, h = len(rows[0]), len(rows)
    assert all(len(r) == w for r in rows)
    bpr = (w + 1) // 2
    img, mask = bytearray(), bytearray()
    for r in rows:
        pi = [CM[c] for c in r] + [None] * (bpr * 2 - w)
        for i in range(0, bpr * 2, 2):
            a, b = pi[i], pi[i + 1]
            img.append((a or 0) << 4 | (b or 0))
            mask.append((0xF0 if a is not None else 0) | (0x0F if b is not None else 0))
    # iconType (bit 15: color), iconSize, iconHeight, iconWidth, image, mask
    return struct.pack('<HHHH', 0x8000, len(img), h, w) + bytes(img) + bytes(mask)

def pstr(s, n):
    b = s.encode()
    assert len(b) < n
    return bytes([len(b)]) + b.ljust(n - 1, b'\0')

def icon_file(name='COGS.WEB', ftype=0xB3, aux=0):
    # one record: iDataLen, iDataBoss (64), iDataName (16), iDataType, iDataAux, big, small
    body = pstr('', 64) + pstr(name, 16) + struct.pack('<HH', ftype, aux) + icon(BIG) + icon(SMALL)
    rec = struct.pack('<H', len(body) + 2) + body
    # iBlkNext, iBlkID = 1, iBlkPath, iBlkName (16), records, a zero length ends the list
    return struct.pack('<IHI', 0, 1, 0) + bytes(16) + rec + struct.pack('<H', 0)

if __name__ == '__main__':
    if len(sys.argv) != 2:
        print('usage: cogsicon.py <out file>'); sys.exit(1)
    open(sys.argv[1], 'wb').write(icon_file())
