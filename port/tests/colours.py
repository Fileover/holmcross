#!/usr/bin/env python3
"""colours.py -- the rows "Colour style", "Brightness" and so on of the page "Filters" (port/sys/colours.c); about a minute

    WILDARMS_IMAGE=wildarms-test port/pk port/tests/colours.py [NAME...]

NAME picks checks by the start of their names; without one, all of them but the last two. The first three are about colours.c alone (colours_test.c), the others about
what the window really shows.

    styles      each does what its name says, over all 32768 colours of the console: grey and sepia are as bright as the original, warm is warmer ..
    rows        each step of a row goes on in the same direction, in every style; no two shades of grey become one, in no style and at no end
    ends        with all rows at their ends together, in every style: the letters of a menu stand out from its ground
    others      colours that the console does not have, as in films, lie between those that it has: a slow change of colour has no steps
    neutral     with nothing set the window has to the dot what it had without the option (BEFORE=FILE: a program from before it)
    window      a menu in the window, in each style and with the rows, is what colours.c makes of the plain one; a CRT filter comes after it
    film        the opening film in black and white
    free        the buttons beside the picture, save states, pictures, films and the second screen know nothing of it
    menu        on the page "Filters" each row works and is in settings.txt; "All defaults" puts them back
    below       chosen on the second screen, the game above is in other colours at once, though it stands still

    looks       a town, a battle, the page and the film in every style and with each row at its ends: sheets to look at, build/port/colours/sheet-*.png
    cost        what it takes for a picture

What it writes goes to build/port/colours/ (never into git). PROGRAM=FILE tries another program.
"""
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import crt                                          # noqa: E402
import filmbars                                     # noqa: E402
import deck                                         # noqa: E402
from crt import LIGHT, POOL, read, total            # noqa: E402

OUT = deck.OUT = crt.OUT = filmbars.OUT = Path('build/port/colours')
deck.SHIM = OUT / 'deck_shim.so'
BEFORE = os.environ.get('BEFORE')
STYLES = 'original', 'vivid', 'warm', 'cool', 'soft', 'television', 'sepia', 'blackandwhite'
ROWS = 'brightness', 'contrast', 'saturation', 'gamma', 'temperature'
SCENES = {'town': 'slot=2,battle=0', 'battle': 'slot=9,battle=1'}
MANY = 'warm brightness=+2 contrast=-1 saturation=+1 gamma=-2 temperature=+3'      # all of it at once
crt.KINDS['colours'] = tuple('--' + (word if '=' in word else 'colours=' + word) for word in MANY.split())
crt.KINDS['colours-crt'] = crt.KINDS['colours'] + ('--crt=television',)


def options(look):
    """'warm gamma=-3': the command line for it"""
    return ['--%s' % word if '=' in word else '--colours=' + word for word in look.split()]


def built():
    test = OUT / 'test'
    subprocess.run(['gcc', '-m32', '-std=gnu11', '-D_FILE_OFFSET_BITS=64', '-O2', '-msse2', '-mfpmath=sse', '-Wall', '-o', test, 'port/tests/colours_test.c',
                    'port/sys/colours.c', '-lm'], check=True)
    return test


def through(jobs):
    """(picture, look) -> the picture that the program makes of it, by port/sys/colours.c alone"""
    text, to = '', {}
    for number, (picture, look) in enumerate(jobs):
        to[picture, look] = OUT / ('through-%s-%s.ppm' % (Path(picture).stem, re.sub(r'\W+', '_', look.replace('-', 'm'))))
        style = [STYLES.index(word) for word in look.split() if '=' not in word]
        rows = dict(word.split('=') for word in look.split() if '=' in word)
        text += '%s %s %d %s\n' % (picture, to[picture, look], *(style or [0]), ' '.join(rows.get(row, '0').lstrip('+') for row in ROWS))
    subprocess.run([built(), 'pictures'], input=text.encode(), check=True)
    return to


# ===== What colours.c does =====

def picture(name, dots):
    """a list of colours as a picture of one row"""
    path = OUT / (name + '.ppm')
    path.write_bytes(b'P6\n%d 1\n255\n' % len(dots) + b''.join(map(bytes, dots)))
    return path


def dots_of(path):
    data = read(path)[2]
    return [tuple(data[i:i + 3]) for i in range(0, len(data), 3)]


def become(name, dots, looks):
    """look -> what these colours become in it"""
    path = picture(name, dots)
    return {look: dots_of(made) for (_, look), made in through([(path, look) for look in looks]).items()}


def bright(dot):
    """0 to 255, as bright as grey with that number"""
    return 255 * total([LIGHT[value] for value in dot]) ** (1 / 2.2)


def mean(values):
    values = list(values)
    return sum(values) / len(values)


def colourful(dots):
    return mean(max(dot) - min(dot) for dot in dots)


def warmth(dots):
    """red against blue, in light"""
    return mean(LIGHT[dot[0]] for dot in dots) / mean(LIGHT[dot[2]] for dot in dots)


def spread(dots):
    """how far the middle of the shades lies apart: those are first pale and then strong ones"""
    values = sorted(bright(dot) for dot in dots)
    return values[len(values) * 7 // 10] - values[len(values) * 3 // 10]


def eight(five):
    return five << 3 | five >> 2


OWN = [tuple(map(eight, (r, g, b))) for r in range(32) for g in range(32) for b in range(32)]      # the console's
GREYS = [(eight(five),) * 3 for five in range(32)]


def styles():
    to = become('own', OWN, STYLES)
    assert to['original'] == OWN, 'the original is another one'
    for style in 'blackandwhite', 'sepia':
        off = max(abs(bright(a) - bright(b)) for a, b in zip(OWN, to[style]))
        assert off < 2, '%s: a colour is %.1f of 255 brighter or darker' % (style, off)
    assert all(r == g == b for r, g, b in to['blackandwhite']), 'black and white has colours'
    assert all(r >= g >= b for r, g, b in to['sepia']) and warmth(to['sepia']) > 1.5, 'sepia is not brown'
    colour, warm, contrast = ({style: of(to[style]) for style in STYLES} for of in (colourful, warmth, spread))
    assert colour['vivid'] > colour['original'] * 1.05 and contrast['vivid'] > contrast['original'] * 1.05, 'vivid: %s' % colour
    assert warm['warm'] > 1.2 and warm['cool'] < 0.8, 'warm and cool: %s' % warm
    assert colour['soft'] < colour['original'] * 0.9 and contrast['soft'] < contrast['original'] * 0.9, 'soft: %s' % colour
    black, white = to['television'][0], to['television'][-1]
    assert 8 < bright(black) < 40 and 200 < bright(white) < 245 and colour['television'] < colour['original'] * 0.8, 'television: from %s to %s' % (black, white)
    for style in STYLES:
        most = dict(television=40, soft=20).get(style, 0)               # these two have less between black and white
        assert max(to[style][0]) <= most, '%s: black is %s' % (style, to[style][0])
    return 'colour %s; red against blue %s' % tuple(', '.join('%s %.2f' % (style, of[style] / of['original']) for style in STYLES[1:6]) for of in (colour, warm))


def rows():
    some = OWN[::13]
    of_row = dict(brightness=lambda dots: mean(map(bright, dots)), contrast=spread, saturation=colourful, gamma=lambda dots: mean(map(bright, dots)), temperature=warmth)
    looks = {(style, row): ['%s %s=%+d' % (style, row, by) for by in range(-5, 6)] for style in STYLES for row in ROWS}
    every = [look for some_looks in looks.values() for look in some_looks]
    to, greys = become('some', some, every), become('greys', GREYS, every)
    ranges = {}
    for (style, row), steps in looks.items():
        found = [of_row[row](to[look]) for look in steps]
        assert to[steps[5]] == become('some', some, [style])[style], '%s: %s in the middle does something' % (style, row)
        if row == 'saturation' and style in ('sepia', 'blackandwhite'):
            continue                                    # there is no colour left to be stronger
        assert all(a < b for a, b in zip(found, found[1:])), '%s, %s: not up all the way: %s' % (style, row, ['%.2f' % value for value in found])
        ranges.setdefault(row, (found[0] / found[5], found[10] / found[5]))
    assert colourful(to['original saturation=-5']) == 0, 'there is colour left'
    for look in every:
        shades = [bright(dot) for dot in greys[look]]
        assert all(a < b for a, b in zip(shades, shades[1:])), '%s: two shades of grey are one' % look
        assert shades[0] < 45 and shades[-1] > 150, '%s: from %.0f to %.0f' % (look, shades[0], shades[-1])
    return 'at the ends, of the middle: ' + ', '.join('%s %.2f and %.2f' % (row, *found) for row, found in ranges.items())


def ends():
    letters, ground = [(206, 206, 206), (206, 206, 8)], [(41, 57, 57), (57, 74, 74), (0, 0, 0)]        # of the menus; the usual ones and their shadow
    looks = ['%s %s' % (style, ' '.join('%s=%+d' % pair for pair in zip(ROWS, by))) for style in STYLES for by in product((-5, 5), repeat=len(ROWS))]
    least = 100, ''
    for look, dots in become('letters', letters + ground, looks).items():
        lights = [total([LIGHT[value] for value in dot]) + 0.05 for dot in dots]                 # as one measures whether a text can be read
        least = min(least, (min(lights[:2]) / max(lights[2:]), look))
    assert least[0] > 1.8, 'at %s the letters have %.1f times the light of their ground' % least[::-1]
    return '%d ways; at worst the letters have %.1f times the light of their ground (%s)' % (len(looks), *least)


def others():
    ramps = [[(v, v, v) for v in range(256)], [(v, 0, 0) for v in range(256)], [(0, v, 0) for v in range(256)], [(0, 0, v) for v in range(256)],
             [(255 - v, v, 128) for v in range(256)], [(v, 128, 255 - v) for v in range(256)]]
    looks = [*STYLES, *('%s %s=%+d' % (style, row, by) for style in ('original', 'vivid', 'television') for row in ROWS for by in (-5, 5))]
    most = 0.0, ''
    for number, ramp in enumerate(ramps):
        for look, dots in become('ramp', ramp, looks).items():
            steps = [abs(bright(a) - bright(b)) for a, b in zip(dots, dots[1:])]
            most = max(most, (max(steps[8:]), look), key=lambda found: found[0])                # the darkest ones are not to be told apart
            single = max(abs(x - y) for a, b in zip(dots, dots[1:]) for x, y in zip(a, b))      # a little light beside much of another colour is a large number
            assert single < 40, '%s: a step of %d in ramp %d' % (look, single, number)
            assert number or all(a[1] <= b[1] for a, b in zip(dots, dots[1:])), '%s: grey goes down' % look
    assert most[0] < 4, 'a step of %.1f with %s' % most
    return 'of 1 in 255 becomes at most one of %.1f (%s)' % most


# ===== What the window has =====

def neutral():
    assert BEFORE, 'BEFORE=PROGRAM says with which one to compare'
    middle = ['--colours=original', *('--%s=0' % row for row in ROWS)]

    def one(job):
        number, (size, more) = job
        ways = [('', middle, None), ('-plain', [], None), ('-before', [], BEFORE)]
        shots = [crt.shot('neutral%s-%d' % (which, number), size, *options, *more, give=crt.pattern, program=program)[1].read_bytes() for which, options, program in ways]
        assert shots[0] == shots[1] == shots[2], '%s %s: another picture' % (size, more)

    some = [(size, more) for size in ('deck', 'wide', 'ultra') for more in ((), ('--crt=television',))]
    list(POOL.map(one, enumerate(some)))
    # and what it gives to the graphics card is one of the pictures that the program before gave it
    with_it, before = (still('neutral-still' + which, options, program) for which, options, program in (('', middle, None), ('-old', [], BEFORE)))
    assert with_it & before, 'the picture itself is another one'
    return '%d windows, the same to the dot' % len(some)


def still(title, options=(), program=None, scene='saves', count=12):
    """the pictures that the program makes in a place where hardly anything moves: only the cursor"""
    with crt.STARTS:
        usual, deck.PROGRAM = deck.PROGRAM, program or deck.PROGRAM
        try:
            game = crt.Shown(title, '1280x800', scene, *options, begin=False)
        finally:
            deck.PROGRAM = usual
    try:
        game.begins(scene)
        time.sleep(0.5)
        found = set()
        for _ in range(count):
            found.add(game.file('source', title + '-source').read_bytes())
            time.sleep(0.07)
        return found
    finally:
        game.stop()


def window():
    looks = [*STYLES[1:], MANY]
    plain = still('window-plain', count=30)
    paths = []
    for number, data in enumerate(plain):
        paths.append(OUT / ('window-plain-%d.ppm' % number))
        paths[-1].write_bytes(data)
    want = {}
    for (_, look), path in through([(path, look) for path in paths for look in looks]).items():
        want.setdefault(look, set()).add(path.read_bytes())

    def one(look):
        found = still('window-' + re.sub(r'\W+', '_', look), options(look), count=6)
        assert found & want[look], '%s: not what colours.c makes of it' % look
        assert not found & plain, '%s: nothing has changed' % look

    list(POOL.map(one, looks))
    # the filter works on the picture in its colours: the same as if the game had these
    game = crt.Shown('window-crt', '1280x800', 'saves', *crt.KINDS['colours-crt'])
    try:
        time.sleep(0.5)
        for _ in range(20):
            before, shown, after = game.file('source', 'window-crt-1'), game.file('shot', 'window-crt'), game.file('source', 'window-crt-2')
            if before.read_bytes() == after.read_bytes() and before.read_bytes() in want[MANY]:
                break
        assert before.read_bytes() in want[MANY], 'with the filter it is another picture'
    finally:
        game.stop()
    _, path, _ = crt.shot('window-given', 'deck', '--crt=television', scene='saves', give=lambda w, h: before)
    assert path.read_bytes() == shown.read_bytes(), 'the filter makes something else of these colours'
    return '%d looks, and one with a CRT filter' % len(looks)


def film():
    def one(look):
        game = filmbars.watch('film-' + look, '1280x800', *options(look))
        try:
            game.wait('it plays', limit=60)
            pictures = []
            for number in range(8):
                time.sleep(1)
                pictures += dots_of(game.file('source', 'film-%s-%d' % (look, number)))[::7]
            return set(pictures)
        finally:
            game.stop()

    plain, grey = POOL.map(one, ('original', 'blackandwhite'))
    assert any(max(dot) - min(dot) > 40 for dot in plain), 'the film has no colours'
    assert all(r == g == b for r, g, b in grey), 'the film has colours'
    assert len(grey) > 64, 'only %d greys' % len(grey)
    return '%d colours; in black and white %d greys' % (len(plain), len(grey))


def free():
    return crt.free('colours', 'colours: made')


def menu():
    path = OUT / 'menu.txt'

    def go(back, *more):
        path.write_text('volume = 4\n')
        picture = OUT / ('menu-%d.png' % back)
        picture.unlink(missing_ok=True)
        crt.SCENES['colours'] = 'port/tests/colours/change.play,back=%d,name=%s' % (back, picture)
        game = crt.Shown('menu-%d' % back, '1280x800', 'colours', '--settings=%s' % path, *more)
        try:
            game.wait('it stands')
            found = {game.file('source', 'menu-source').read_bytes() for _ in range(10)}
            game.wait('all is back' if back else 'the game goes on', limit=30)
            time.sleep(0.3)
            log = game.end()[1]
        finally:
            game.stop()
        subprocess.run(['convert', picture, '-depth', '8', picture.with_suffix('.ppm')], check=True)
        return found, picture.with_suffix('.ppm'), log

    found, plain, log = go(0)
    text = re.sub(' +#.*', '', path.read_text())
    wanted = 'colours = warm\nbrightness = +2\ncontrast = -1\nsaturation = +1\ngamma = -2\ntemperature = +5\n'
    assert sorted(text.split('\n')) == sorted(('volume = 4\n' + wanted).split('\n')), text
    look = 'warm brightness=+2 contrast=-1 saturation=+1 gamma=-2 temperature=+5'
    assert through([(plain, look)])[plain, look].read_bytes() in found, 'the page is not in the colours that it shows'
    kept = path.read_text()
    again = subprocess.run([deck.PROGRAM, '--headless', '--fast', '--frames=1', '--log=sys', '--card1=none', '--card2=none', '--settings=%s' % path], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT).stdout.decode('latin1')
    values = dict(re.findall(r'settings: (\w+) is (\d+)', again))
    assert [values.get(name) for name in ('colours', *ROWS)] == ['2', '7', '4', '6', '3', '10'], 'at the next start: %s' % values
    go(1)
    assert path.read_text() != kept and '=' not in path.read_text(), 'after "All defaults": ' + path.read_text()
    return 'six rows, in the window and in the file; and back'


def below():
    crt.SCENES['below'] = 'port/tests/colours/below.play,slot=2'
    game = crt.Shown('below', '1280x800', 'below', '--second=1240x1080', '--second-screen')
    try:
        # above there is no new picture while the menu is open below: the next one that the window gets is there because of the row
        text = []
        for name, said in ('grey', 'colours is 7'), ('colours', 'colours is 0'):
            path = game.file('source', 'below-' + name)
            arrived, dots = time.monotonic(), dots_of(path)
            late = arrived - game.wait(said, limit=1)
            assert (max(max(dot) - min(dot) for dot in dots) > 8) == (name == 'colours'), 'above it is not in ' + name
            assert late < 0.5, 'above it takes %.1f s' % late
            text.append('%.2f' % late)
    finally:
        game.stop()
    return 'black and white, and back; above after %s s' % ' and '.join(text)


# ===== To look at =====

def pages():
    """the sources: the game and the page over it, without a window"""
    def one(scene):
        base = OUT / ('page-' + scene)
        done = subprocess.run(['timeout', '90', deck.PROGRAM, '--headless', '--fast', '--no-sound', '--settings=none', '--skip-intro', '--card2=none',
                               '--card1=%s' % deck.copy_card('page-' + scene), '--play=port/tests/colours/page.play,%s,name=%s' % (SCENES[scene], base)],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        assert done.returncode == 0, done.stdout.decode('latin1')[-600:]
    list(POOL.map(one, SCENES))


def film_of(frame):
    path = OUT / ('film-%d.png' % frame)
    if not path.exists():
        subprocess.run(['timeout', '90', deck.PROGRAM, '--headless', '--fast', '--no-sound', '--settings=none', '--intro', '--card1=none', '--card2=none', '--no-film-bars',
                        '--frames=%d' % (frame + 3), '--shot=%d:%s' % (frame, path)], check=True, stdout=subprocess.DEVNULL)
    return path


def looks():
    pages()
    sources = {'town': crt.source('town'), 'battle': crt.source('battle'), 'menu': crt.source('menu'), 'page': OUT / 'page-battle-3.png', 'film': film_of(900), 'film2': film_of(1800)}
    for name, path in sources.items():
        if path.suffix == '.png':
            subprocess.run(['convert', path, '-depth', '8', path.with_suffix('.ppm')], check=True)
            sources[name] = path.with_suffix('.ppm')
    ends = ['%s=%+d' % (row, by) for row in ROWS for by in (-5, -2, 2, 5)]
    worst = ['brightness=-5 contrast=+5 gamma=-5', 'brightness=+5 contrast=+5 gamma=+5', 'contrast=-5 brightness=+5 gamma=+5', 'soft brightness=-5 contrast=-5 saturation=+5 gamma=+5 temperature=-5']
    sheets = [('styles', STYLES), ('rows', ends), ('worst', worst)]
    found = through([(path, look) for path in sources.values() for _, some in sheets for look in some])

    def one(job):
        (kind, some), name = job
        named = [part for look in some for part in ('-label', look, found[sources[name], look])]
        subprocess.run(['montage', *named, '-tile', '4x', '-geometry', '+2+2', '-background', 'grey20', '-fill', 'white', OUT / ('sheet-%s-%s.png' % (kind, name))], check=True)
    list(POOL.map(one, [(sheet, name) for sheet in sheets for name in sources]))
    return 'build/port/colours/sheet-*.png'


def cost():
    """one at a time: nothing else should run"""
    text = ['colours.c alone, for a picture of the console\'s colours, of 4000 others as in a fade, and of any:']
    for size in '320x240', '428x240', '960x720', '1284x720', '2560x1920':
        text.append('%s: %s' % (size, subprocess.run([built(), 'cost', *size.split('x')], stdout=subprocess.PIPE, check=True).stdout.decode().strip()))

    def used(pid):
        return sum(int(field) for field in Path('/proc/%d/stat' % pid).read_text().rsplit(')', 1)[1].split()[11:13]) / os.sysconf('SC_CLK_TCK')

    text.append('the program, milliseconds of the processor for each of 60 pictures a second:')
    for scene in 'town', 'battle':
        for by in 1, 3:
            found = []
            for look in 'original', 'vivid', MANY:
                game = crt.Shown('cost', '1280x800', scene, '--resolution=%d' % by, *options(look), hz=60, draw='none')
                try:
                    time.sleep(1)
                    before = used(game.program.pid)
                    time.sleep(6)
                    found.append('%s %.2f' % (look.split()[0] if look != MANY else 'with all rows', (used(game.program.pid) - before) * 1000 / 360))
                finally:
                    game.stop()
            text.append('%s, %d x: %s' % (scene, by, ', '.join(found)))
    return '\n    '.join(text)


CHECKS = (styles, rows, ends, others, neutral, window, film, free, menu, below)
BESIDE = window, film, free, menu, below            # these mostly wait: side by side
OTHERS = (looks, cost)                                   # only when named


def tried(check):
    start = time.monotonic()
    try:
        good, text = True, check()
    except AssertionError as error:
        good, text = False, str(error)
    print('%-11s%s %s (%.0f s)' % (check.__name__, 'ok:' if good else 'FAILS:', text, time.monotonic() - start), flush=True)
    return good


def main():
    names = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    deck.build_shim()
    picked = [check for check in CHECKS + OTHERS if (any(check.__name__.startswith(name) for name in names) if names else check in CHECKS)]
    beside = [check for check in picked if check in BESIDE]
    good = [tried(check) for check in picked if check not in beside]
    good += ThreadPoolExecutor(len(BESIDE)).map(tried, beside)
    failed = good.count(False)
    print('colours: all is well' if not failed else 'colours: %d wrong' % failed)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
