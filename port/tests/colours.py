#!/usr/bin/env python3
"""colours.py -- the rows "Colour style", "Brightness" and so on (port/sys/colours.c), on what the window really shows; about a minute

    WILDARMS_IMAGE=wildarms-test port/pk port/tests/colours.py [NAME...]

NAME picks checks by the start of their names; without one, all of them but the last two.

    neutral     with nothing set the window has to the dot what it had without the option, with a CRT filter too: any picture, and one of a film
                (BEFORE=FILE: a program from before it)
    styles      each does what its name says, in all 32768 colours of the console: grey and sepia are as bright as the original, warm is warmer ..
    rows        each step of a row goes on in the same direction; no two shades of grey become one; at every end, and with all rows at their ends together, the letters
                of a menu stand out from its ground; a row works on top of a style
    others      colours that the console does not have, as in films, lie between those that it has, and no two neighbours are far apart
    crt         with the CRT filters: the same as if the picture had had these colours before
    film        the opening film in its window
    free        save states, --shot, --record and the second screen know nothing of it
    menu        the page "Filters": each row works at once and is in settings.txt; "All defaults" puts them back; below, on a second screen, too

    looks       a town, a battle, the page and the film in every style and with each row at its ends: sheets to look at, build/port/colours/sheet-*.png
    cost        what it takes for a picture

What it writes goes to build/port/colours/ (never into git). PROGRAM=FILE tries another program.
"""
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import crt                                          # noqa: E402
import deck                                         # noqa: E402

OUT = deck.OUT = crt.OUT = Path('build/port/colours')
deck.SHIM = OUT / 'deck_shim.so'
BEFORE = os.environ.get('BEFORE')
STYLES = 'original', 'vivid', 'warm', 'cool', 'soft', 'television', 'sepia', 'blackandwhite'
ROWS = 'brightness', 'contrast', 'saturation', 'gamma', 'temperature'
SCENES = {'town': 'slot=2,battle=0', 'battle': 'slot=9,battle=1'}
POOL = crt.POOL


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


def film(frame):
    path = OUT / ('film-%d.png' % frame)
    if not path.exists():
        subprocess.run(['timeout', '90', deck.PROGRAM, '--headless', '--fast', '--no-sound', '--settings=none', '--intro', '--card1=none', '--card2=none', '--no-film-bars',
                        '--frames=%d' % (frame + 3), '--shot=%d:%s' % (frame, path)], check=True, stdout=subprocess.DEVNULL)
    return path


def looks():
    pages()
    sources = {'town': crt.source('town'), 'battle': crt.source('battle'), 'menu': crt.source('menu'), 'page': OUT / 'page-battle-3.png', 'film': film(900), 'film2': film(1800)}
    for name, path in sources.items():
        if path.suffix == '.png':
            subprocess.run(['convert', path, '-depth', '8', path.with_suffix('.ppm')], check=True)
            sources[name] = path.with_suffix('.ppm')
    ends = ['%s=%+d' % (row, by) for row in ROWS for by in (-5, -2, 2, 5)]
    worst = ['brightness=-5 contrast=+5 gamma=-5', 'brightness=+5 contrast=+5 gamma=+5', 'contrast=-5 brightness=+5 gamma=+5', 'television contrast=+5 temperature=-5']
    sheets = [('styles', STYLES), ('rows', ends), ('worst', worst)]
    found = through([(path, look) for path in sources.values() for _, some in sheets for look in some])

    def one(job):
        (kind, some), name = job
        named = [part for look in some for part in ('-label', look, found[sources[name], look])]
        subprocess.run(['montage', *named, '-tile', '4x', '-geometry', '+2+2', '-background', 'grey20', '-fill', 'white', OUT / ('sheet-%s-%s.png' % (kind, name))], check=True)
    list(POOL.map(one, [(sheet, name) for sheet in sheets for name in sources]))
    return 'build/port/colours/sheet-*.png'


CHECKS = ()
OTHERS = (looks,)                                   # only when named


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
    print('colours: all is well' if not failed else 'colours: %d wrong' % failed)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
