# CoGS fork: the boot picture (sys/GSOS95.SPL) with the fork's build line,
# "Build v2.1.47 CoGS 1.0" (splashgrad.LABEL, drawn from the sprite t_build
# that assets.py makes).
#
# boot95/mksplash.py makes the whole picture again. Its cloud retouching goes
# through OpenCV and gives other bytes on another OpenCV version (525 bytes
# against Marc's file with 5.0.0). So Marc's picture is kept as it is and
# only the box around the build line comes from the new render: the clouds
# under the old line, and the new line.
#
#   python3 assets.py && python3 split_assets.py      (the sprite)
#   python3 cogsspl.py [<Marc's GSOS95.SPL>] [<picture.png>]
#   (cd boot95x && ca65 boot95x.s -o boot95x.o && ld65 -C boot95x.cfg boot95x.o -o BOOT95)
#
# Without a file, Marc's picture is read from his image in ../image.
import glob, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, 'boot95'))
import mksplash as MS
from pdtool import Vol

args = sys.argv[1:]
if args and not args[0].lower().endswith('.png'):
    base = open(args.pop(0), 'rb').read()
else:
    img = sorted(glob.glob(os.path.join(HERE, '..', 'image', 'GSOS95_v*_System.hdv')))[-1]
    v = Vol(open(img, 'rb').read())
    base = v.read(v.lookup('SYSTEM/GSOS95.SPL')[2])[0]
assert len(base) == 32768

new = MS.build()
# line control bytes and palettes have to be the same, or a pixel value
# from the new render would be another color in Marc's picture
assert new[32000:] == base[32000:], 'palettes differ from Marc\'s picture'

s = MS.spr('t_build'); w, h = s[0], s[1]
assert w >= 48, 'the line is narrower than Marc\'s, his would show at the sides'
left = 160 - w // 2
x0 = (left - 2) & ~1                    # the line and its light rim, whole bytes
x1 = (left + w + 3) & ~1
y0, y1 = MS.BUILD_Y - 1, MS.BUILD_Y + h
out = bytearray(base)
for y in range(y0, y1 + 1):
    out[y * 160 + x0 // 2: y * 160 + x1 // 2] = new[y * 160 + x0 // 2: y * 160 + x1 // 2]
n = sum(1 for a, b in zip(out, base) if a != b)
open(os.path.join(HERE, 'sys', 'GSOS95.SPL'), 'wb').write(out)
if args: MS.render(bytes(out), args[0])
print('GSOS95.SPL: box x %d-%d, y %d-%d, %d bytes other than Marc\'s' % (x0, x1 - 1, y0, y1, n))
