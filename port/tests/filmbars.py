#!/usr/bin/env python3
"""filmbars.py -- the setting "Opening film" (CutBars in port/sys/screen.c): the film without its own black bars; about a minute, eight with BEFORE

    WILDARMS_IMAGE=wildarms-test port/pk port/tests/filmbars.py [NAME...]

NAME picks checks by the start of their names; without one, all of them.

    edges       where the pictures of both films begin, over every picture (--film-edges): the opening film has 192 rows and something in the first and the
                last of them, the ending 240. WILDARMS_DISC=FILE looks at another disc
    cut         the pictures of the opening film with and without its bars: the same dots, and what is missing is black; the ending, the logos and the title
                are the same to the dot
    window      a window of any shape, a whole multiple, wider shapes and a finer picture: as large as fits, its shape kept, in the middle, nothing of
                it outside; and "Original" is what it was
    glass       with the CRT filters and the curved screen: all of the picture is there, and no part of the glass is empty
    sign        a message of the port's over the film is there as a whole
    record      a film of the game (--record) has it as large as the window

What it writes goes to build/port/filmbars/ (never into git). PROGRAM=FILE tries another program, BEFORE=FILE is one from before the setting to compare with.
"""
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ['port/tests']
import crt                                          # noqa: E402
import deck                                         # noqa: E402

OUT = deck.OUT = crt.OUT = Path('build/port/filmbars')
deck.SHIM = OUT / 'deck_shim.so'
BEFORE = os.environ.get('BEFORE')
PLAYS = '--play=port/tests/filmbars/%s.play'
ROWS, TOP = 192, 24                                 # of the opening film, in the console's 240
WINDOWS = {                                         # the window, the options, and how large the picture has to be: as large as fits at 5 to 3
    'deck': ('1280x800', (), 1280, 768), 'hd': ('1920x1080', (), 1800, 1080), 'laptop': ('1366x768', (), 1280, 768), 'small': ('640x480', (), 640, 384),
    'ultra': ('2560x1080', (), 1800, 1080), 'tall': ('1080x1920', (), 1080, 648), '4k': ('3840x2160', (), 3600, 2160),
    'whole': ('1280x800', ('--scale=whole',), 1280, 768), 'whole-hd': ('1920x1080', ('--scale=whole',), 1600, 960),
    'wide': ('1920x1080', ('--aspect=16:9', '--fill-strips'), 1800, 1080), 'fine': ('1280x800', ('--aspect=screen', '--resolution=4'), 1280, 768),
}


def headless(title, *options, limit=100):
    done = subprocess.run(['timeout', str(limit), deck.PROGRAM, '--headless', '--fast', '--no-sound', '--settings=none', '--card1=none', '--card2=none', *options],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = done.stdout.decode('latin1')
    (OUT / (title + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d' % (title, done.returncode)
    return log


def edges():
    def one(film):
        log = headless('edges-' + film, '--film-edges=\\STR\\%s.STR;1' % film)
        size = re.search(r'(\d+) pictures of (\d+) x (\d+)', log).groups()
        found = re.findall(r'(rows|columns) (\d+) to (\d+) of (\d+) have a picture, the first in (\d+) of them and the last in (\d+)', log)
        return tuple(map(int, size)), {what: tuple(map(int, numbers)) for what, *numbers in found}

    words = []
    for film, high in ('WAOP', ROWS), ('WAEND', 240):
        (pictures, w, h), lit = one(film)
        assert (w, h) == (320, high), '%s: pictures of %d x %d' % (film, w, h)
        for what, count in ('rows', h), ('columns', w):
            assert lit[what][:3] == (0, count - 1, count) and min(lit[what][3:]) > pictures // 5, '%s: %s: %s' % (film, what, lit[what])
        words.append('%s: %d pictures of %d x %d, nothing black all along' % (film, pictures, w, h))
    return '; '.join(words)


def read(path):
    """(width, height, the rows) of a PNG or a PPM"""
    path = Path(path)
    if path.suffix == '.png':
        subprocess.run(['convert', path, '-depth', '8', path.with_suffix('.ppm')], check=True)
    w, h, dots = crt.read(path.with_suffix('.ppm'))
    return w, h, [dots[y * w * 3:(y + 1) * w * 3] for y in range(h)]


def cut():
    frames = list(range(60, 3200, 70))              # the logos, the film
    last = {}

    def one(job):
        name, options, looked = job
        shots = ','.join('%d:%s' % (frame, OUT / ('cut-%s-%d.png' % (name, frame))) for frame in looked)
        log = headless('cut-' + name, '--intro', '--frames=%d' % (looked[-1] + 5), '--shot=' + shots, *options)
        last[name] = [read(OUT / ('cut-%s-%d.png' % (name, frame))) for frame in looked]
        return log

    list(ThreadPoolExecutor(2).map(one, [('usual', ('--film-bars',), frames), ('large', ('--no-film-bars',), frames)]))
    same = films = 0
    for frame, (w, h, rows), (large_w, large_h, large) in zip(frames, last['usual'], last['large']):
        if (w, h) == (large_w, large_h):
            assert rows == large, 'frame %d differs' % frame
            same += 1
            continue
        assert (w, h, large_w, large_h) == (320, 240, 320, ROWS), 'frame %d: %d x %d, without bars %d x %d' % (frame, w, h, large_w, large_h)
        assert rows[TOP:TOP + ROWS] == large, 'frame %d: another picture' % frame
        assert not any(map(any, rows[:TOP] + rows[TOP + ROWS:])), 'frame %d: what is cut off is not black' % frame
        films += 1
    assert films >= 20 and same >= 5, '%d pictures of the film, %d others' % (films, same)
    for name, option in ('ending-usual', '--film-bars'), ('ending-large', '--no-film-bars'):
        headless('cut-' + name, option, '--intro', '--card1=%s' % deck.copy_card(name), '--log=dots', '--play=port/tests/filmbars/ending.play,slot=2')
    usual, large = (re.findall(r'picture (\d+ x \d+, \w+)', (OUT / ('cut-ending-%s.log' % name)).read_text().split('the ending')[-1]) for name in ('usual', 'large'))
    assert len(usual) > 500 and usual == large, 'the ending differs: %d and %d pictures' % (len(usual), len(large))
    return '%d pictures of the opening film, %d of the logos and the title, %d with the ending' % (films, same, len(usual))


def watch(title, size, *options, program=None, play='film'):
    with crt.STARTS:
        usual, deck.PROGRAM = deck.PROGRAM, program or deck.PROGRAM
        try:
            return Film(title, '--no-sound', '--settings=none', PLAYS % play, '--intro', *options, size=size)
        finally:
            deck.PROGRAM = usual


class Film(deck.Game):
    """the opening film in a window"""
    file, wait_for, give = crt.Shown.file, crt.Shown.wait_for, crt.Shown.give


def marked(w, h):
    """grey with a white edge, two dots thick: so one sees whether all of it is there"""
    return crt.drawn('marked', w, h, lambda x, y: (255,) * 3 if x < 2 or y < 2 or x >= w - 2 or y >= h - 2 else (90, 90, 90))


def look(title, size, *options, program=None):
    """what a window shows of a picture with a white edge in the place of the film's"""
    game = watch(title, size, *options, program=program)
    try:
        game.wait('it plays', limit=60)
        w, h, _ = crt.read(game.file('source', title + '-source'))
        game.give(marked(w, h))
        return (w, h), read(game.file('shot', title))
    finally:
        game.stop()


def box(w, h, rows, least=24):
    """the part of the window that is not black: left, top, width, height"""
    lit = [y for y in range(h) if max(rows[y]) > least]
    some = rows[lit[0]:lit[-1] + 1:20]
    columns = [x for x in range(w) if any(max(row[x * 3:x * 3 + 3]) > least for row in some)]
    return columns[0], lit[0], columns[-1] - columns[0] + 1, lit[-1] - lit[0] + 1


def window():
    def one(name):
        size, options, width, height = WINDOWS[name]
        source, (w, h, rows) = look('window-' + name, size, '--no-film-bars', *options)
        assert source == (320, ROWS), '%s: a picture of %d x %d' % ((name,) + source)
        left, top, wide, high = box(w, h, rows)
        assert abs(wide - width) <= 2 and abs(high - height) <= 2, '%s: %d x %d, not %d x %d' % (name, wide, high, width, height)
        assert abs(2 * left + wide - w) <= 2 and abs(2 * top + high - h) <= 2, name + ': not in the middle'
        # the white edge is there on all four sides, as thick as two dots of this size, and nowhere cut
        dot, middle, across = wide / 320, rows[h // 2], rows
        for side in ([middle[(left + i) * 3] for i in range(int(4 * dot))], [middle[(left + wide - 1 - i) * 3] for i in range(int(4 * dot))],
                     [across[top + i][w // 2 * 3] for i in range(int(4 * dot))], [across[top + high - 1 - i][w // 2 * 3] for i in range(int(4 * dot))]):
            thick = sum(value > 172 for value in side) / dot
            assert 1.5 <= thick <= 2.5, '%s: an edge of %.1f dots' % (name, thick)
        if BEFORE:
            now, before = (look('window-%s-%s' % (which, name), size, *options, program=program)
                           for which, program in (('usual', None), ('before', BEFORE)))
            assert now == before, name + ': another picture without the setting'
        return name

    names = list(crt.POOL.map(one, WINDOWS))
    return '%d windows%s' % (len(names), '; without the setting the same to the dot as before' if BEFORE else '')


def glass():
    def one(job):
        name, kind = job
        size, options, width, height = WINDOWS[name]
        (_, _), (w, h, rows) = look('glass-%s-%s' % (name, kind), size, '--no-film-bars', *options, *crt.KINDS[kind])
        left, top, wide, high = box(w, h, rows, 40)
        assert abs(wide - width) <= width // 80 and abs(high - height) <= height // 60, '%s, %s: %d x %d, not %d x %d' % (name, kind, wide, high, width, height)
        middle = [rows[h // 2][x * 3 + 1] for x in range(w)]
        assert max(middle[left:left + wide // 40]) > 150 and max(middle[left + wide - wide // 40:left + wide]) > 150, '%s, %s: the edge is gone' % job
        corner = max(max(rows[y][left * 3:(left + 6) * 3]) for y in range(top, top + 6))
        assert (corner < 60) == ('curved' in kind), '%s, %s: a corner of %d' % (name, kind, corner)
    jobs = [(name, kind) for name in ('deck', 'hd', 'wide') for kind in crt.KINDS if kind != 'off']
    list(crt.POOL.map(one, jobs))
    return '%d glasses' % len(jobs)


def sign():
    """a save state is asked for: the port says that there is none in a film"""
    found = {}
    for name, option in ('usual', '--film-bars'), ('large', '--no-film-bars'):
        game = watch('sign-' + name, '1280x800', option, '--states=%s' % (OUT / 'states'), play='sign')
        try:
            game.wait('it is told', limit=60)
            found[name] = read(game.file('source', 'sign-' + name))
        finally:
            game.stop()

    def message(w, h, rows):
        """the box in the lower right corner (QuickSave_Draw), and the row below it"""
        dots = [[row[x * 3:x * 3 + 3] for x in range(w)] for row in rows]
        right, below = w - 12, 206 - (240 - h) // 2
        frame = dots[below - 1][right - 1]
        left, top = right - 1, below - 1
        while dots[below - 1][left - 1] == frame:
            left -= 1
        while dots[top - 1][right - 1] == frame:
            top -= 1
        assert right - left > 40 and below - top > 10, 'no message, or not all of it: %d x %d' % (right - left, below - top)
        return [row[left:right] for row in dots[top:below]]

    boxes = {name: message(*picture) for name, picture in found.items()}
    assert found['large'][1] == ROWS and found['usual'][1] == 240 and boxes['usual'] == boxes['large'], 'the message is another one'
    return '%d x %d dots, all of them there' % (len(boxes['large'][0]), len(boxes['large']))


def record():
    words = []
    for shape, w, h, width, height in ('16:9', 1704, 960, 1600, 960), ('4:3', 1280, 960, 1280, 768):
        path = OUT / 'record.ppm'
        headless('record', '--intro', '--no-film-bars', '--aspect=' + shape, '--play=port/tests/filmbars/record.play,file=' + str(path))
        data = path.read_bytes()
        size = tuple(map(int, data[:20].split(b'\n')[1].split()))
        one = len(b'P6\n%d %d\n255\n' % size) + size[0] * size[1] * 3
        last = OUT / 'record-last.ppm'
        last.write_bytes(data[-one:])
        path.unlink()
        at = box(*read(last))
        assert abs(size[0] - w) <= 8 and size[1] == h and abs(at[2] - width) <= 2 and abs(at[3] - height) <= 2, '%s: %s in %s' % (shape, at, size)
        words.append('%s: %d x %d of %d x %d' % (shape, *at[2:], *size))
    return ', '.join(words)


CHECKS = (edges, cut, window, glass, sign, record)


def main():
    names = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    deck.build_shim()
    failed = 0
    for check in CHECKS:
        if names and not any(check.__name__.startswith(name) for name in names):
            continue
        start = time.monotonic()
        try:
            good, text = True, check()
        except AssertionError as error:
            good, text = False, str(error)
        print('%-9s%s %s (%.0f s)' % (check.__name__, 'ok:' if good else 'FAILS:', text, time.monotonic() - start), flush=True)
        failed += not good
    print('filmbars: all is well' if not failed else 'filmbars: %d wrong' % failed)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
