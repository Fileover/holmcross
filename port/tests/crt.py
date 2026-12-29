#!/usr/bin/env python3
"""crt.py -- the option "CRT filter" (port/sys/crt.c), on what the window really shows; about a minute

    WILDARMS_IMAGE=wildarms-test port/pk port/tests/crt.py [NAME...]

NAME picks checks by the start of their names; without one, all of them but the last two.

    off         switched off the window has to the dot what it had without the option: at seven sizes, small and large dots, whole numbers, wider shapes
    lines       "Scanlines" over plain grey, at eight sizes: a line for each of the console's, the darkest place between two of them, no part of the screen
                with stronger lines or more light than another, and none at all where they do not fit
    bright      a town, a battle, a menu, the title: as much light as without
    television  the mask's stripes, a light spot's glow, edges soft sideways and sharp up and down
    curved      all of the picture is there, where it has to be, and the corners are dark; without SDL_RenderGeometry it is flat, and nothing else happens
    free        the black sides with the buttons for fingers; save states, pictures, films and the second screen know nothing of it
    menu        the two rows in the settings menu work at once and are in settings.txt
    lost        there again after the graphics are lost

    looks       pictures of all kinds by OpenGL to look at, build/port/crt/look-*.png, and their light (SIZES="1280x800 .."; RESOLUTIONS="1 3")
    cost        what the program itself needs for a picture, what drawing it takes when the processor has to do that (OpenGL without a graphics card), and
                how long a glass takes to make

What it writes goes to build/port/crt/ (never into git). PROGRAM=FILE tries another program, BEFORE=FILE is one to compare with.
"""
import cmath
import math
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ['port/tests']
import deck                                         # noqa: E402

OUT = deck.OUT = Path('build/port/crt')
deck.SHIM = OUT / 'deck_shim.so'
PLAYS = 'port/tests/touch/scene.play,scene=%d,slot=%d'
SCENES = {'town': PLAYS % (0, 2), 'battle': PLAYS % (1, 9), 'menu': PLAYS % (2, 2), 'saves': PLAYS % (4, 2), 'title': 'port/tests/crt/title.play',
          'change': 'port/tests/crt/change.play'}         # and 'logos': the start of the game, which has 480 lines for some seconds, without a play
KINDS = {'off': (), 'lines': ('--crt=lines',), 'television': ('--crt=television',), 'lines-curved': ('--crt=lines', '--curved'),
         'television-curved': ('--crt=television', '--curved')}
LIGHT = [(value / 255) ** 2.2 for value in range(256)]
RESOLUTIONS = [int(by) for by in os.environ.get('RESOLUTIONS', '1 3').split()]
POOL = ThreadPoolExecutor(int(os.environ.get('RUNS', 4)))


class Shown(deck.Game):
    """the program with a window of that size, waiting in that scene"""

    def __init__(self, title, size, scene, *options, screen=None, begin=True, **more):
        play = [] if scene == 'logos' else ['--play=' + SCENES[scene]] + ([] if scene == 'title' else ['--skip-intro'])
        env = dict(screen, SDL_VIDEODRIVER='x11', SDL_RENDER_DRIVER='opengl', LIBGL_ALWAYS_SOFTWARE='1') if screen else {}
        super().__init__(title, '--no-sound', *([] if any(o.startswith('--settings') for o in options) else ['--settings=none']), *play, *options,
                         size=size, card=deck.copy_card(title), env=dict(env, **more.pop('env', {})), **more)
        if begin:
            self.begins(scene)

    def begins(self, scene):
        if scene != 'logos':
            self.wait('it stands', limit=60)

    def file(self, what, name):
        """shot: the window; source: the picture that the program made for it"""
        path = OUT / (name + '.ppm')
        path.unlink(missing_ok=True)
        return self.wait_for(path, '%s %s' % (what, path))

    def wait_for(self, path, order):
        path.unlink(missing_ok=True)
        self.tell(order)
        end = time.monotonic() + 30
        while not path.exists():
            assert time.monotonic() < end and self.program.poll() is None, self.title + ': no picture'
            time.sleep(0.02)
        return path

    def give(self, path):
        """this picture for the window, until the next one"""
        own = OUT / (self.title + '.given.ppm')             # others may be given the same
        own.unlink(missing_ok=True)
        own.symlink_to(path.name)
        self.wait_for(Path(str(own) + '.given'), 'picture %s' % own)


def source(scene, resolution=1):
    """the picture that the program has in that scene, without a window"""
    title = 'source-%s-%d' % (scene, resolution)
    path = OUT / (title + '.ppm')

    def run(*options):
        intro = [] if scene == 'title' else ['--skip-intro']
        return subprocess.run(['timeout', '60', deck.PROGRAM, '--headless', '--fast', '--no-sound', '--settings=none', '--card2=none', '--card1=%s' % deck.copy_card(title),
                               '--play=' + SCENES[scene], '--resolution=%d' % resolution, *intro, *options], stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout.decode('latin1')

    if not path.exists():
        frame = int(re.search(r'\[ *(\d+)\].*it stands', run('--frames=5000'))[1]) + 30
        picture = OUT / (title + '.png')
        run('--frames=%d' % (frame + 2), '--shot=%d:%s' % (frame, picture))
        # the title is given to a window with the logos, which are wider: 640 dots, not 512; at every resolution
        wider = ['-resize', '640x480!'] if scene == 'title' else []
        subprocess.run(['convert', picture, *wider, '-depth', '8', path], check=True)
    return path


def light(path, box=None):
    """the mean light of a picture, each colour by itself: what the eye makes of rows and stripes that it cannot tell apart"""
    w, h, dots = read(path)
    x0, y0, x1, y1 = box or (0, 0, w, h)
    rows = b''.join(dots[(y * w + x0) * 3:(y * w + x1) * 3] for y in range(y0, y1))
    return [sum(LIGHT[value] * count for value, count in Counter(rows[i::3]).items()) / (len(rows) // 3) for i in range(3)]


def read(path):
    data = Path(path).read_bytes()
    w, h = map(int, data[:20].split(b'\n')[1].split())
    return w, h, data[-w * h * 3:]


def looks():
    """for the eye: every scene in every kind, by OpenGL; and how much light there is"""
    jobs = [(scene, resolution) for scene in SCENES if scene != 'change' for resolution in RESOLUTIONS]
    sources = dict(zip(jobs, POOL.map(lambda job: source(*job), jobs)))
    text = []
    for number, size in enumerate(os.environ.get('SIZES', '1280x800 1920x1080').split()):
        desk = subprocess.Popen(['Xvfb', ':%d' % (40 + number), '-screen', '0', size + 'x24'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(1)

        def one(job):
            kind, resolution, title = job
            game = Shown('look-%s-%d-%s-%d' % (size, resolution, kind, title), size, 'logos' if title else 'saves', '--resolution=%d' % resolution, *KINDS[kind],
                         screen=dict(DISPLAY=':%d' % (40 + number)))
            found = {}
            try:
                for scene in ['title'] if title else ['town', 'battle', 'menu', 'saves']:
                    name = 'look-%s-%s-%d-%s' % (size, scene, resolution, kind)
                    game.give(sources[scene, resolution])
                    path = game.file('shot', name)
                    found[scene, kind, resolution] = light(path)
                    subprocess.run(['convert', path, OUT / (name + '.png')], check=True)
                    path.unlink()
                return found, [line for _, line in game.lines if 'CRT' in line or 'window: ' in line]
            finally:
                game.stop()
        try:
            found, lines = {}, []
            for some, said in POOL.map(one, [(kind, resolution, title) for kind in KINDS for resolution in RESOLUTIONS for title in (0, 1)]):
                found.update(some)
                lines = said or lines
        finally:
            desk.kill()
        text.append(size + ': ' + '; '.join(lines))
        for (scene, kind, resolution), now in found.items():
            if kind != 'off':
                text.append('%-8s%d %-18s light, of that without: %s' % (scene, resolution, kind, ' '.join('%.2f' % (a / b) for a, b in zip(now, found[scene, 'off', resolution]))))
    return '\n'.join(text)


# ===== What the window shows =====

BEFORE = os.environ.get('BEFORE')
DRAWING = threading.Lock()
STARTS = threading.Lock()                           # one at a time, for each may be another program
SIZES = {                                           # the window, the options
    'deck': ('1280x800',), 'hd': ('1920x1080',), '4k': ('3840x2160',), 'laptop': ('1366x768',), 'small': ('640x480',),
    'whole': ('1280x800', '--scale=whole'), 'wide': ('1280x800', '--aspect=16:10', '--fill-strips'), 'ultra': ('2560x1080', '--aspect=screen', '--resolution=2'),
}


def drawn(name, w, h, dot):
    """a picture by a function of the place, made once"""
    path = OUT / ('%s-%dx%d.ppm' % (name, w, h))
    with DRAWING:
        if not path.exists():
            path.write_bytes(b'P6\n%d %d\n255\n' % (w, h) + b''.join(bytes(dot(x, y)) for y in range(h) for x in range(w)))
    return path


def shot(title, name, *options, scene='town', give=None, program=None, **more):
    """one picture of the window at that size, of what give makes of the size of the program's own"""
    size, *given = SIZES[name]
    title = '%s-%s' % (title, name)
    with STARTS:
        usual, deck.PROGRAM = deck.PROGRAM, program or deck.PROGRAM
        try:
            game = Shown(title, size, scene, *given, *options, begin=False, **more)
        finally:
            deck.PROGRAM = usual
    try:
        game.begins(scene)
        w, h, dots = read(game.file('source', title + '-source'))
        if give:
            game.give(give(w, h))
        path = game.file('shot', title)
        return (w, h), path, [line for _, line in game.lines if 'CRT' in line or 'curved' in line]
    finally:
        game.stop()


def pattern(w, h):
    """anything: every dot another colour"""
    return drawn('pattern', w, h, lambda x, y: ((x * 37 + y * 101) % 256, (x * y) % 251, (x * 5 + y * 3) % 256))


def off():
    assert BEFORE, 'BEFORE=PROGRAM says with which one to compare'

    def one(name):
        now, before = (shot('off' + which, name, give=pattern, program=program)[1] for which, program in (('', None), ('-before', BEFORE)))
        same = now.read_bytes() == before.read_bytes()
        assert same, name + ': another picture'
        with_it = shot('off-with', name, '--crt=lines', give=pattern)[1]
        assert name == 'small' or with_it.read_bytes() != now.read_bytes(), name + ': the filter does nothing'

    list(POOL.map(one, SIZES))
    return '%d sizes, the same to the dot' % len(SIZES)


def grey(w, h):
    return drawn('grey', w, h, lambda x, y: (128, 128, 128))


def column(path, x=None):
    """the light of the rows with a picture in the middle of the window, or at x"""
    w, h, dots = read(path)
    x = w // 2 if x is None else x
    rows = [LIGHT[dots[(y * w + x) * 3 + 1]] for y in range(h)]
    inside = [y for y in range(h) if rows[y] > 0.001]
    return rows[inside[0]:inside[-1] + 1]


def lines():
    def one(job):
        name, scene = job
        (_, high), path, _ = shot('lines-' + scene, name, '--crt=lines', scene=scene, give=grey)
        rows, usual = column(path), LIGHT[128]
        high = high // 2 if name == 'ultra' else high       # it has 2 x the dots
        for_line = len(rows) / high
        mean = sum(rows) / len(rows) / usual
        assert abs(mean - 1) < 0.02, '%s: %.3f times the light' % (name, mean)
        if for_line <= 2.01:
            assert max(rows) - min(rows) < 0.01 * usual, '%s: a pattern where no lines fit' % name
            return '%s: none' % name
        # each part of the picture by itself: how strong its wave is, and whether it is darkest where one of the console's lines ends
        parts, waves, lights = 8, [], []
        for part in range(parts):
            first, last = (round(k * high / parts) * for_line for k in (part, part + 1))
            wave = light = 0
            for y in range(round(first), round(last)):
                wave += rows[y] / usual * cmath.exp(-2j * math.pi * (y + 0.5) / for_line)
                light += rows[y] / usual
            count = round(last) - round(first)
            waves.append(2 * wave / count)
            lights.append(light / count)
        strong = [abs(wave) for wave in waves]
        assert min(strong) > 0.08, '%s: no lines: %s' % (name, strong)
        assert max(strong) - min(strong) < 0.05, '%s: stronger lines in one part: %s' % (name, strong)
        assert max(lights) - min(lights) < 0.03, '%s: bands: %s' % (name, lights)
        assert all(abs(cmath.phase(-wave)) < 0.4 for wave in waves), '%s: the dark is not between the lines: %s' % (name, waves)
        # and nothing slower than the lines themselves: that would be bands
        slow = max(abs(sum(row / usual * cmath.exp(-2j * math.pi * k * y / len(rows)) for y, row in enumerate(rows))) * 2 / len(rows) for k in range(1, 60))
        assert slow < 0.015, '%s: a band of %.3f' % (name, slow)
        return '%s: %.2f rows a line, wave %.2f, light %.3f' % (name, for_line, sum(strong) / parts, mean)

    jobs = [(name, 'town') for name in SIZES] + [('deck', 'logos'), ('4k', 'logos')]
    return '; '.join(POOL.map(one, jobs))


def total(colours):
    return 0.2126 * colours[0] + 0.7152 * colours[1] + 0.0722 * colours[2]


def bright():
    scenes = 'town', 'battle', 'menu', 'title'

    def one(job):
        kind, some = job
        game = Shown('bright-%s-%s' % (kind, some[0]), '1280x800', 'logos' if some[0] == 'title' else 'town', *KINDS[kind])
        try:
            for scene in some:
                game.give(sources[scene])
                yield (scene, kind), total(light(game.file('shot', 'bright-%s-%s' % (scene, kind))))
        finally:
            game.stop()

    sources = dict(zip(scenes, POOL.map(source, scenes)))
    kinds = 'off', 'lines', 'television'
    found = dict(pair for pairs in POOL.map(lambda job: list(one(job)), [(kind, some) for kind in kinds for some in (scenes[:3], scenes[3:])]) for pair in pairs)
    text = []
    for scene in scenes:
        ways = [found[scene, kind] / found[scene, 'off'] for kind in kinds[1:]]
        assert abs(ways[0] - 1) < 0.02 and abs(ways[1] - 1) < 0.1, '%s: %s' % (scene, ways)
        text.append('%s %.2f and %.2f' % (scene, *ways))
    return 'the light with lines and as a television, of that without: ' + ', '.join(text)


def spot(w, h):
    """a white square on black"""
    return drawn('spot', w, h, lambda x, y: (255,) * 3 if w * 3 // 8 <= x < w * 5 // 8 and h // 4 <= y < h * 3 // 4 else (0,) * 3)


def television():
    (_, high), path, _ = shot('television', 'hd', '--crt=television', give=grey)
    w, h, dots = read(path)
    middle = [dots[(h // 2 * w + x) * 3:(h // 2 * w + x) * 3 + 3] for x in range(w // 2, w // 2 + 60)]
    strongest = [max(range(3), key=lambda i: dot[i]) for dot in middle]
    assert strongest == [(strongest[0] + i) % 3 for i in range(60)], 'no stripes in red, green and blue: %s' % strongest
    _, path, _ = shot('television-spot', 'hd', '--crt=television', give=spot)
    w, h, dots = read(path)

    def at(x, y):
        """the mean of three columns and one line"""
        some = [dots[((y + j) * w + x + i) * 3 + 1] for i in range(-1, 2) for j in range(-2, 3)]
        return sum(some) / len(some)

    left = next(x for x in range(w) if dots[(h // 2 * w + x) * 3 + 1] > 128)
    near, far, inside = (at(left + dx, h // 2) for dx in (-8, -200, 60))
    assert 6 < near < 70 and far < 1 and inside > 180, 'the glow: %.0f beside the light, %.0f far from it, %.0f in it' % (near, far, inside)
    ramp = [x for x in range(left - 8, left + 9) if 70 < dots[(h // 2 * w + x) * 3 + 1] < 170]
    assert ramp, 'its edge is not soft'
    return 'three stripes, 60 of 60 dots; %.0f of 255 beside a white square, %.0f far from it' % (near, far)


def white(w, h):
    return drawn('white', w, h, lambda x, y: (255, 255, 255))


def curved():
    _, path, _ = shot('curved', 'wide', '--crt=lines', '--curved', give=white)
    w, h, dots = read(path)

    def ends(values):
        lit = [i for i, value in enumerate(values) if value > 60]
        return lit[0], len(values) - 1 - lit[-1]

    def across(y):
        return ends([max(dots[((y + j) * w + x) * 3 + 1] for j in range(4)) for x in range(w)])

    def down(x):
        return ends([dots[(y * w + x) * 3 + 1] for y in range(h)])

    assert max(across(h // 2 - 2)) <= 3 and max(down(w // 2)) <= 4, 'the middles of the edges: %s %s' % (across(h // 2 - 2), down(w // 2))
    corner = across(h // 12), down(w // 12)
    assert all(3 < place < 30 for place in (*corner[0], *corner[1])), 'the bulge near the corners: %s' % (corner,)
    assert abs(corner[0][0] - corner[0][1]) <= 2 and abs(corner[1][0] - corner[1][1]) <= 4, 'not the same on both sides: %s' % (corner,)
    assert not any(dots[:9]), 'the corners are not dark'
    # what lies at a place of the picture is where the glass shows it: the spot's upper left corner
    (pw, ph), path, _ = shot('curved-spot', 'wide', '--crt=lines', '--curved', give=spot)
    w, h, dots = read(path)
    row = [dots[(h // 2 * w + x) * 3 + 1] for x in range(w)]
    left, right = ends(row)
    assert abs(left - w * 3 / 8) < 3 and abs(right - w * 3 / 8) < 3, 'the picture is not where it was: %d, %d' % (left, right)
    # an older SDL2
    lack = dict(env=dict(SHIM_LACKS='SDL_RenderGeometry'))
    _, without, said = shot('curved-lack', 'deck', '--crt=television', '--curved', give=pattern, **lack)
    _, flat, _ = shot('curved-flat', 'deck', '--crt=television', give=pattern)
    assert without.read_bytes() == flat.read_bytes(), 'without the function it is not the flat one'
    assert sum('no curved screen' in line for line in said) == 1, 'not said once: %s' % said
    return 'near the corners the edge is %d dots further in and %d down; without SDL_RenderGeometry it is flat, and the log says so' % (corner[0][0], corner[1][0])


def free(kind='television-curved', said='CRT filter'):
    """also for the colours (colours.py), with another line of KINDS"""
    def sides(kind):
        name = 'free-%s' % kind
        game = Shown(name, '2400x1080', 'town', '--touch=always', '--touch-screen=400,90,0,0,0', *KINDS[kind])
        try:
            w, h = 2400, 1080
            game.wait('touch buttons: shown')
            game.give(spot(*read(game.file('source', name + '-source'))[:2]))
            _, _, dots = read(game.file('shot', name))
            return [dots[y * w * 3:(y * w + 470) * 3] + dots[(y * w + w - 470) * 3:(y + 1) * w * 3] for y in range(h)]
        finally:
            game.stop()

    def made(kind):
        base, folder = OUT / ('free-own-' + kind), OUT / ('free-states-' + kind)
        shutil.rmtree(folder, ignore_errors=True)
        game = deck.Game('free-own-' + kind, '--fast', '--no-sound', '--settings=none', '--second=1240x1080', '--second-screen', '--states=%s' % folder, *KINDS[kind], size='1280x800',
                         play='port/tests/crt/free.play,slot=2,name=%s' % base, card=deck.copy_card('free-own-' + kind))
        try:
            game.program.wait(60)
            log = game.save()
        finally:
            game.stop()
        assert game.program.returncode == 0, log[-300:]
        files = [Path(str(base) + end) for end in ('.png', '-lower.png', '.film')] + sorted(path for path in folder.rglob('*') if path.is_file())
        assert len(files) > 3, 'no save state'
        return [path.read_bytes() for path in files], said in log

    plain, filtered = POOL.map(sides, ('off', kind))
    assert any(any(row) for row in plain), 'no buttons there'
    assert plain == filtered, 'the black sides with the buttons differ'
    (plain, _), (filtered, was) = POOL.map(made, ('off', kind))
    assert was, 'it was not on'
    same = [a == b for a, b in zip(plain, filtered)]
    assert all(same), 'differ: %s of picture, second screen, film, state' % same
    return 'the buttons beside the picture, a picture, one of the second screen, a film and a save state are the same with it and without'


def menu():
    path = OUT / 'menu.txt'
    path.write_text('volume = 4\n')
    game = Shown('menu', '1280x800', 'change', '--settings=%s' % path)
    try:
        size = read(game.file('source', 'menu-source'))[:2]
        game.wait('CRT filter: a glass', limit=20)
        game.wait('changed')
        time.sleep(1)
        game.give(pattern(*size))
        shown = game.file('shot', 'menu').read_bytes()
        game.end()
    finally:
        game.stop()
    text = path.read_text()
    assert re.search('^crt = television ', text, re.M) and re.search('^curved = on ', text, re.M), text
    assert shown == shot('menu-again', 'deck', '--settings=%s' % path, scene='saves', give=pattern)[1].read_bytes(), 'not the same at the next start'
    return 'at once, and at the next start from the file'


def lost():
    game = Shown('lost', '1280x800', 'town', '--crt=television', '--curved')
    try:
        game.give(pattern(*read(game.file('source', 'lost-source'))[:2]))
        before = game.file('shot', 'lost').read_bytes()
        game.wait('made anew', game.tell('away 1 1'))
        time.sleep(0.5)
        assert game.file('shot', 'lost').read_bytes() == before, 'another picture afterwards'
    finally:
        game.stop()
    return 'the same picture before and after'


def cost():
    """one at a time: nothing else should run"""
    seconds = 6
    desk = subprocess.Popen(['Xvfb', ':39', '-screen', '0', '3840x2160x24'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)

    def used(pid):
        return sum(int(field) for field in Path('/proc/%d/stat' % pid).read_text().rsplit(')', 1)[1].split()[11:13]) / os.sysconf('SC_CLK_TCK')

    try:
        for size in '1280x800', '1920x1080', '3840x2160':
            for way, more in ('the program', dict(draw='none')), ('drawing too', dict(screen=dict(DISPLAY=':39'))):
                found = []
                for kind in 'off', 'lines', 'television', 'television-curved':
                    game = Shown('cost', size, 'town', '--resolution=%d' % RESOLUTIONS[-1], *KINDS[kind], hz=60, **more)
                    try:
                        time.sleep(1)
                        before = used(game.program.pid)
                        time.sleep(seconds)
                        found.append('%s %.2f' % (kind, (used(game.program.pid) - before) * 1000 / 60 / seconds))
                        made = [line.split('made in ')[1] for _, line in game.lines if 'CRT filter: a glass' in line]
                        if made and way == 'the program':
                            found[-1] += ' (glass %s)' % made[0]
                    finally:
                        game.stop()
                print('%s, %s: %s' % (size, way, ', '.join(found)), flush=True)
    finally:
        desk.kill()
    return 'milliseconds of the processor for each of 60 pictures a second, at %d x' % RESOLUTIONS[-1]


CHECKS = (off, lines, bright, television, curved, free, menu, lost)
OTHERS = (looks, cost)                              # only when named


def main():
    names = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    deck.build_shim()
    failed = 0
    for check in CHECKS + OTHERS:
        if not (any(check.__name__.startswith(name) for name in names) if names else check in CHECKS):
            continue
        start = time.monotonic()
        try:
            good, text = True, check()
        except AssertionError as error:
            good, text = False, str(error)
        print('%-11s%s %s (%.0f s)' % (check.__name__, 'ok:' if good else 'FAILS:', text, time.monotonic() - start), flush=True)
        failed += not good
    print('crt: all is well' if not failed else 'crt: %d wrong' % failed)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
