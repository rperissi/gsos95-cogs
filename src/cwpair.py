# CoGS fork: tables for the CoGS Web page in the Internet window (cwwin.inc).
# The card's engine draws a page a byte a pixel in up to 256 colors; the
# desktop has 16. Each color becomes a pair of desktop colors laid as a
# checkerboard (the same color twice where one is near enough).
#   cw_rgbpair  4096 bytes: 4-bit red, green, blue -> pair (even << 4 | odd)
#   cw_pal0     256 bytes: the pair for each color of the page's first
#               palette (rows.h: 6 x 6 x 6 cube, 24 grays, 16 unused)
# python3 cwpair.py > cwpair.inc
# the desktop's 16 colors (assets.py PAL; importing that file would run it)
PAL = [0x000, 0x888, 0x841, 0x72C, 0x00F, 0x080, 0xF80, 0xF00, 0xFA9, 0xFF0, 0x0E0, 0x6AF, 0x088, 0x008, 0xCCC, 0xFFF]

RGB = [((c >> 8) & 15, (c >> 4) & 15, c & 15) for c in PAL]
LAMBDA = 0.08                 # what a pair of unlike colors costs (a coarse checkerboard)

def lum(c): return 3 * c[0] + 6 * c[1] + c[2]

PAIRS = []
for i in range(16):
    for j in range(i, 16):
        a, b = RGB[i], RGB[j]
        avg = tuple((a[k] + b[k]) / 2 for k in range(3))
        far = sum((a[k] - b[k]) ** 2 for k in range(3))
        lo, hi = (i, j) if lum(a) <= lum(b) else (j, i)
        PAIRS.append((avg, far, lo << 4 | hi))

def pair(r, g, b):
    best, code = None, 0
    for avg, far, c in PAIRS:
        # green counts most, blue least, as the eye has it
        d = 3 * (avg[0] - r) ** 2 + 6 * (avg[1] - g) ** 2 + (avg[2] - b) ** 2
        d = d / 3.3 + LAMBDA * far
        # and a gray stays gray: the tint of the two together is the color's own
        d += 1.5 * (((avg[0] - avg[1]) - (r - g)) ** 2 + ((avg[1] - avg[2]) - (g - b)) ** 2)
        if best is None or d < best: best, code = d, c
    return code

def table(name, vals):
    print('%s:' % name)
    for i in range(0, len(vals), 16):
        print('        .byte ' + ','.join('$%02X' % v for v in vals[i:i + 16]))

if __name__ == '__main__':
    print('; made by cwpair.py, do not edit')
    table('cw_rgbpair', [pair(i >> 8, (i >> 4) & 15, i & 15) for i in range(4096)])
    p0 = []
    for n in range(256):
        if n < 216:
            r, g, b = n // 36, (n // 6) % 6, n % 6
            p0.append(pair(r * 3, g * 3, b * 3))
        elif n < 240:
            v = (8 + 10 * (n - 216)) / 17.0
            p0.append(pair(v, v, v))
        else:
            p0.append(0)
    table('cw_pal0', p0)
