#!/usr/bin/env python3
"""makeicon.py -- draws the program's icon

    port/tools/makeicon.py                                      all that lie in the source: Windows' (port/sys/windows/wildarms.ico), Linux' and the Mac's (port/package/)
    port/tools/makeicon.py --android GROUND.png FIGURE.png      for make-apk.sh: a launcher moves these two over each other and cuts them to a shape of its own
    port/tools/makeicon.py --line DOTS FILE.png                 the name on one line, so many dots wide, for the trailer

The name, cut into a slab of sandstone, in the manner of the game's title (user, 2026-12-26). It is our own drawing: the letters are the shapes below, the stone is
reckoned, and nothing of the game's pictures is in it. A small icon has the first letter alone.
"""
import random
import struct
import sys
import zlib

ANDROID = 432                   # dots; a launcher shows the middle two thirds, or less, in a shape of its own
MASTER = 1024                   # dots of the drawing that the sizes are made from

LIGHT, DARK, SPOT = (226, 168, 150), (150, 92, 86), (206, 160, 112)     # the stone
CUT, CUT_DARK = (78, 42, 36), (18, 8, 10)                             # the bottom of the letters, and the shadow in them

# Letters, 100 high: (width, what is there, what is taken out of it), polygons
STEM = [(0, 0), (16, 0), (16, 100), (0, 100)]
ROUND = [(9, 0), (33, 0), (42, 9), (42, 91), (33, 100), (9, 100), (0, 91), (0, 9)]
SLOT = [(16, 19), (18, 16), (24, 16), (26, 19), (26, 81), (24, 84), (18, 84), (16, 81)]
LETTERS = {
    'H': (42, [STEM, [(26, 0), (42, 0), (42, 100), (26, 100)], [(10, 41), (32, 41), (32, 58), (10, 58)]], []),
    'O': (42, [ROUND], [SLOT]),
    'L': (35, [STEM, [(0, 83), (35, 83), (35, 100), (0, 100)]], []),
    'M': (58, [[(0, 0), (19, 0), (29, 48), (39, 0), (58, 0), (58, 100), (43, 100), (43, 44), (33, 88), (25, 88), (15, 44), (15, 100), (0, 100)]], []),
    'C': (42, [ROUND], [SLOT, [(22, 37), (50, 37), (50, 63), (22, 63)]]),
    'R': (43, [STEM, [(10, 0), (33, 0), (42, 9), (42, 46), (36, 53), (42, 60), (43, 100), (27, 100), (26, 64), (22, 60), (10, 60)]],
          [[(16, 16), (24, 16), (26, 19), (26, 42), (24, 45), (16, 45)]]),
    'S': (42, [[(9, 0), (33, 0), (42, 9), (42, 34), (26, 34), (26, 19), (24, 16), (18, 16), (16, 19), (16, 32), (40, 56), (42, 61), (42, 91), (33, 100), (9, 100), (0, 91), (0, 64),
                (16, 64), (16, 81), (18, 84), (24, 84), (26, 81), (26, 66), (3, 43), (0, 37), (0, 9)]], []),
}
GAP = 5


def noise(size, cells, seed):
    """rows of numbers from 0 to 1 that change softly, so many cells across"""
    chance = random.Random(seed)
    grid = [[chance.random() for _ in range(cells + 2)] for _ in range(cells + 2)]
    steps = [(int(i * cells / size), (lambda t: t * t * (3 - 2 * t))(i * cells / size % 1)) for i in range(size)]
    rows = []
    for at, t in steps:
        line = [a + (b - a) * t for a, b in zip(grid[at], grid[at + 1])]
        rows.append([line[i] + (line[i + 1] - line[i]) * u for i, u in steps])
    return rows


def cloud(size, first, count, seed):
    total = [[0.] * size for _ in range(size)]
    whole = sum(.6 ** i for i in range(count))
    for i in range(count):
        part = .6 ** i / whole
        total = [[a + b * part for a, b in zip(p, q)] for p, q in zip(total, noise(size, min(first << i, size // 2), seed + i))]
    return total


def soften(rows, radius):
    """the mean of so many dots to all sides, twice"""
    if radius < 1:
        return rows
    for _ in range(4):
        done = []
        for row in rows:
            wide = [row[0]] * (radius + 1) + row + [row[-1]] * radius
            now, line = sum(wide[:2 * radius + 1]), []
            for i in range(len(row)):
                now += wide[i + 2 * radius + 1] - wide[i]
                line.append(now / (2 * radius + 1))
            done.append(line)
        rows = [list(line) for line in zip(*done)]
    return rows


def fill(mask, polygon, value):
    """all dots whose middle is in the polygon"""
    size = len(mask)
    ends = list(zip(polygon, polygon[1:] + polygon[:1]))
    for y in range(max(0, int(min(p[1] for p in polygon))), min(size, int(max(p[1] for p in polygon)) + 1)):
        cuts = sorted(a[0] + (y + .5 - a[1]) * (b[0] - a[0]) / (b[1] - a[1]) for a, b in ends if (a[1] <= y + .5) != (b[1] <= y + .5))
        for left, right in zip(cuts[::2], cuts[1::2]):
            left, right = max(0, round(left)), min(size, round(right))
            mask[y][left:right] = [value] * max(0, right - left)


def write(mask, word, x, y, wide, high):
    """the word, so large; not two letters of it stand quite alike, as on the title"""
    chance = random.Random(word)
    unit = wide / (sum(LETTERS[c][0] for c in word) + GAP * (len(word) - 1))
    for c in word:
        width, there, away = LETTERS[c]
        low, tall = chance.uniform(-.012, .012) * high, high / 100 * chance.uniform(.97, 1.03)
        for polygons, value in (there, 1.), (away, 0.):
            for polygon in polygons:
                fill(mask, [(x + px * unit, y + low + py * tall) for px, py in polygon], value)
        x += (width + GAP) * unit


def crumble(mask, seed, by, cells=28):
    """edges as a chisel leaves them: each dot is taken from a little beside"""
    size = len(mask)
    across, down = cloud(size, cells, 3, seed), cloud(size, cells, 3, seed + 50)
    return [[mask[min(size - 1, max(0, int(y + (down[y][x] - .5) * by)))][min(size - 1, max(0, int(x + (across[y][x] - .5) * by)))] for x in range(size)] for y in range(size)]


def mix(a, b, t):
    t = min(1., max(0., t))
    return [p + (q - p) * t for p, q in zip(a, b)]


def slab(size, words, rim, only=None, grain=1):
    """rows of (r, g, b, a). words: (text, x, y, width, height) in thousandths. rim: the stone's outline, a polygon, or None for all of it. grain: how many times as fine the stone is. only: 'stone' or 'letters', for Android"""
    k = size / 1000
    mask = [[0.] * size for _ in range(size)]
    for text, x, y, wide, high in words:
        write(mask, text, x * k, y * k, wide * k, high * k)
    mask = soften(crumble(mask, 7, 13 * k / grain, 28 * grain), 1)
    shadow = soften(mask, max(1, round(7 * k)))
    if rim:
        body = [[0.] * size for _ in range(size)]
        fill(body, [(p * k, q * k) for p, q in rim], 1.)
        body = soften(crumble(body, 31, 46 * k / grain, 28 * grain), 1)
    else:
        body = [[1.] * size for _ in range(size)]
    border = soften(body, max(1, round(9 * k)))
    large, fine, spots = cloud(size, 4 * grain, 6, 100), cloud(size, 40 * grain, 4, 200), cloud(size, 5 * grain, 3, 300)
    off, far = max(1, round(9 * k)), max(1, round(3 * k / grain))
    rows = []
    for y in range(size):
        row = []
        up, near = max(0, y - off), max(0, y - far)
        for x in range(size):
            left, by = max(0, x - off), max(0, x - far)
            rough = large[y][x] * .55 + fine[y][x] * .45
            slope = (large[y][x] - large[near][by]) * 5 + (fine[y][x] - fine[near][by]) * 2.2          # light from the upper left
            colour = mix(DARK, LIGHT, (rough - .28) * 2.1)
            colour = mix(colour, SPOT, (spots[y][x] - .52) * 2.4)
            shade = 1 - slope + .34 * (border[y][x] - border[up][left]) * 2 - .5 * (1 - border[y][x])
            m = mask[y][x]
            shade += (1 - m) * .75 * shadow[up][left]                                                  # the edge that the light falls on
            colour = [c * shade for c in colour]
            if m:
                deep = mix(CUT, CUT_DARK, 1.5 * (1 - shadow[up][left]) + (.5 - fine[y][x]) * 1.1)
                colour = mix(colour, deep, m)
            seen = body[y][x]
            if only == 'letters':
                seen = max(m, min(1., shadow[up][left] * 1.2) * (1 - m) * .5)
                if m < .5:
                    colour = (255, 226, 206)
            row.append((*(min(255, max(0, round(c))) for c in colour), min(255, round(255 * seen))))
        rows.append(row)
    return rows


def smaller(rows, size):
    """each dot the mean of those it covers"""
    old = len(rows)
    if size == old:
        return rows
    spans = [(i * old // size, max(i * old // size + 1, (i + 1) * old // size)) for i in range(size)]
    done = []
    for top, bottom in spans:
        line = []
        for left, right in spans:
            dots = [dot for row in rows[top:bottom] for dot in row[left:right]]
            whole = sum(dot[3] for dot in dots)
            line.append((*(round(sum(dot[i] * dot[3] for dot in dots) / whole) if whole else 0 for i in range(3)), round(whole / len(dots))))
        done.append(line)
    return done


SQUARE = ((26, 40), (190, 26), (700, 34), (742, 62), (800, 50), (836, 24), (930, 28), (972, 78), (966, 500), (976, 930), (940, 974), (420, 966), (60, 976), (28, 940), (34, 520))
STRIP = ((20, 372), (180, 362), (470, 368), (500, 384), (540, 378), (566, 360), (900, 364), (980, 380), (976, 500), (984, 628), (950, 640), (610, 634), (590, 622), (420, 638), (60, 640), (18, 626), (24, 510))
NAME = [('HOLM', 92, 130, 816, 352), ('CROSS', 92, 528, 816, 352)]
LETTER = [('H', 210, 130, 580, 740)]
masters = {}


def draw(size):
    words = LETTER if size < 48 else NAME
    if id(words) not in masters:
        masters[id(words)] = slab(512 if words is LETTER else MASTER, words, SQUARE)
    return smaller(masters[id(words)], size)


def png(rows):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    data = b''.join(b'\0' + bytes(n for dot in row for n in dot) for row in rows)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(rows[0]), len(rows), 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(data, 9)) + chunk(b'IEND', b'')


def bitmap(rows):
    """as an icon has it: upside down, blue first, and behind it a mask of one bit a dot that nobody needs any more"""
    size = len(rows)
    head = struct.pack('<IiiHHIIiiII', 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    dots = b''.join(bytes((b, g, r, a)) for row in reversed(rows) for r, g, b, a in row)
    return head + dots + bytes((size + 31) // 32 * 4 * size)


def android(ground, figure):
    words = [('HOLM', 266, 304, 468, 188), ('CROSS', 266, 512, 468, 188)]
    open(ground, 'wb').write(png(slab(ANDROID, [], None)))
    open(figure, 'wb').write(png(slab(ANDROID, words, None, 'letters')))


def windows(path, sizes=(16, 20, 24, 32, 40, 48, 64, 128, 256)):
    pictures = {size: draw(size) for size in sizes}
    images = [png(rows) if size >= 128 else bitmap(rows) for size, rows in pictures.items()]
    at = 6 + 16 * len(images)
    with open(path, 'wb') as out:
        out.write(struct.pack('<HHH', 0, 1, len(images)))
        for size, image in zip(sizes, images):
            out.write(struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32, len(image), at))
            at += len(image)
        out.write(b''.join(images))


def mac(path):
    """a PNG for each size, up to 512: stone does not pack well; the Mac's icons have a rim of a tenth around them, where the shadow of others is"""
    parts = b''
    for kind, size in (b'ic11', 32), (b'ic12', 64), (b'ic07', 128), (b'ic08', 256), (b'ic09', 512):
        inner = size * 13 // 16 // 2 * 2
        rim = (size - inner) // 2
        nothing = (0, 0, 0, 0)
        rows = [[nothing] * size] * rim + [[nothing] * rim + row + [nothing] * rim for row in draw(inner)] + [[nothing] * size] * rim
        image = png(rows)
        parts += kind + struct.pack('>I', len(image) + 8) + image
    open(path, 'wb').write(b'icns' + struct.pack('>I', len(parts) + 8) + parts)


if sys.argv[1:2] == ['--android']:
    android(*sys.argv[2:4])
elif sys.argv[1:2] == ['--line']:
    drawn = slab(int(sys.argv[2]), [('HOLMCROSS', 62, 404, 876, 194)], STRIP, None, 3)
    open(sys.argv[3], 'wb').write(png([row for row in drawn if any(dot[3] for dot in row)]))
else:
    windows('port/sys/windows/wildarms.ico')
    mac('port/package/mac/Holmcross.icns')
    open('port/package/Holmcross.png', 'wb').write(png(draw(256)))
