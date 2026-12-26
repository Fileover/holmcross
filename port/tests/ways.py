#!/usr/bin/env python3
"""ways.py -- from page to page of the menus on the second screen: nothing between the old page and the new one; about four minutes

    port/pk port/tests/ways.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=4 runs so many games at a time (else one).

Each check is a film of both screens (--record, record.c), so it has every picture that there is. A play (port/tests/lower/ways*.play) goes from page to page and says where each
way begins ("say", and "say moves" for what is between two of them). Below, a way may have only these pictures: the old page, with the button that is pressed; the old page; and the new one, from its first picture on as it stays.
Above, nothing may move while the main menu is below. In a battle the ring of icons glows by itself, and what is above goes on.

    menu        every way in the main menu and the tools, with a finger
    wide        the same at 16:9 and with fast forward
    small       and on a second screen of 640 x 480
    port        the port's own pages: from the main menu's icons and Options, from each other, and from the bar on a map
    battle      every way in a battle's menu, with a finger
    buttons     the main menu and a battle's menu with the buttons

What it writes goes to build/port/ways/ (never into git): the log, and of a way that is not so all of its pictures.
"""
import hashlib
import os
import re
import shutil
import sys
import threading
import zlib
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import compare                                      # noqa: E402
import lower                                        # noqa: E402
from lower import FOUR, ON, POOL                    # noqa: E402

OUT = Path('build/port/ways')
MOVES = 'open', 'close', 'port-open', 'port-close', 'open-tools', 'open-tools-2', 'close-tools', 'tool-given'      # the field above stops, or goes on
GLOWS = 0.03                                        # of the picture: two icons of the ring, one that glows no longer and one that begins


def watch(pipe, numbers, pictures, is_kept):
    """reads a film: the number of each picture by what is on it"""
    with open(pipe, 'rb') as film:
        while film.readline() == b'P6\n':
            w, h = map(int, film.readline().split())
            film.readline()
            dots = film.read(w * h * 3)
            number = hashlib.md5(dots).digest()
            if is_kept and number not in pictures:
                pictures[number] = (w, h, zlib.compress(dots, 1))
            numbers.append(number)


def film(title, play, *options, is_battle=False, **names):
    """the films of both screens, their pictures, and the ways: name, first picture, the one in which the finger goes up, end"""
    pipes = [OUT / (title + '.film'), OUT / (title + '.film.lower')]
    above, below, pictures, threads = [], [], {}, []
    for pipe, numbers in zip(pipes, (above, below)):
        pipe.unlink(missing_ok=True)
        os.mkfifo(pipe)
        threads.append(threading.Thread(target=watch, args=(pipe, numbers, pictures, numbers is below or not is_battle), daemon=True))
        threads[-1].start()
    try:
        lower.run(title, play, *options, keep=True, film=pipes[0], **names)
        for thread in threads:
            thread.join(60)
    finally:
        for pipe in pipes:
            pipe.unlink()
    log = (OUT / (title + '.log')).read_text(errors='replace')
    marks = [(name, int(at)) for name, at in re.findall(r'play: (\S+)\n(?:.*\n)*?.*record: picture (\d+) is next', log)]
    lifts = [int(at) for at in re.findall(r'record: finger up at .* in picture (\d+)', log)]
    ways = [(name, at, max([lift for lift in lifts if at <= lift < end], default=at), end) for (name, at), (_, end) in zip(marks, marks[1:]) if name != 'moves']
    return above, below, pictures, ways


def glows(one, other):
    """whether two pictures differ only in one icon of the ring, about the middle"""
    (w, h, a), (_, _, b) = one, other
    a, b, count = zlib.decompress(a), zlib.decompress(b), 0
    for y in range(0, h, 2):
        row, same = a[y * w * 3:(y + 1) * w * 3], b[y * w * 3:(y + 1) * w * 3]
        if row != same:
            for x in range(0, w, 2):
                if row[x * 3:x * 3 + 3] != same[x * 3:x * 3 + 3]:
                    if not (w * 0.27 < x < w * 0.73 and h * 0.18 < y < h * 0.78):
                        return False
                    count += 1
    return count < GLOWS * w * h / 4


def between(numbers, pictures, at, lift, end, has_ring):
    """the pictures of a way that are neither the old page nor the new one"""
    olds, new, wrong, is_new = {numbers[at], numbers[lift]}, numbers[end - 1], [], False
    known = {}

    def like(one, other):
        if one == other or not has_ring:
            return one == other
        if (one, other) not in known:
            known[one, other] = glows(pictures[one], pictures[other])
        return known[one, other]

    for i in range(lift + 1, end):
        if like(numbers[i], new):
            is_new = True
        elif is_new or not any(like(numbers[i], old) for old in olds):
            wrong.append(i)
    return wrong


def ways(title, play, *options, is_battle=False, **names):
    above, below, pictures, found = film(title, play, *options, is_battle=is_battle, **names)
    assert len(found) > 5 and len(above) == len(below), '%d ways, %d pictures above and %d below' % (len(found), len(above), len(below))
    faults, most = [], (0, '')
    for name, at, lift, end in found:
        wrong = between(below, pictures, at, lift, end, is_battle)
        moved = [i for i in range(at, end) if above[i] != above[at]] if not is_battle and name not in MOVES else []
        if wrong or moved:
            faults.append('%s (%s)' % (name, ', '.join('%d %s' % (len(set(numbers[i] for i in which)), where)
                                                          for which, numbers, where in ((wrong, below, 'below'), (moved, above, 'above')) if which)))
            for numbers, where in ((below, 'below'), (above, 'above'))[:2 - is_battle]:
                for i in range(at, end):
                    if i == at or numbers[i] != numbers[i - 1]:
                        w, h, dots = pictures[numbers[i]]
                        dots = zlib.decompress(dots)
                        compare.write_png(OUT / ('%s-%s-%s-%03d.png' % (title, name, where, i - at)), [[dots[x:x + 3] for x in range(y * w * 3, (y + 1) * w * 3, 3)] for y in range(h)])
        elif below[at] != below[end - 1]:
            most = max([most] + [(i - lift, name) for i in range(lift + 1, end) if below[i] == below[end - 1]][:1])
    assert not faults, '%d of %d ways have other pictures: %s' % (len(faults), len(found), '; '.join(faults))
    return '%d ways, the new page at the latest %d pictures after the finger (%s)' % (len(found), *most)


def menu():
    return ways('menu', 'ways', *ON)


def wide():
    return ways('wide', 'ways', *ON, '--aspect=16:9', '--fast-forward=2')


def small():
    return ways('small', 'ways', '--second=640x480', '--second-screen')


def port():
    shutil.rmtree(OUT / 'states', ignore_errors=True)
    return ways('port', 'waysport', *ON, '--states=%s' % (OUT / 'states'), '--mods=port/mods') + '; and ' + ways('port-small', 'waysport', '--second=640x480', '--second-screen')


def battle():
    return ways('battle', 'waysbattle', *ON, is_battle=True, **FOUR)


def buttons():
    return ways('buttons0', 'waysbuttons', *ON, battle=0, **FOUR) + '; and ' + ways('buttons1', 'waysbuttons', *ON, is_battle=True, battle=1, **FOUR)


CHECKS = [menu, wide, small, port, battle, buttons]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for path in OUT.glob('*.png'):
        path.unlink()
    lower.OUT = OUT
    failed = 0
    chosen = [check for check in CHECKS if not sys.argv[1:] or any(check.__name__.startswith(wanted) for wanted in sys.argv[1:])]
    for check, result in [(check, POOL.submit(check)) for check in chosen]:
        try:
            print('%-14s ok    %s' % (check.__name__, result.result()), flush=True)
        except (AssertionError, KeyError) as error:
            failed += 1
            print('%-14s FAILS %s' % (check.__name__, error), flush=True)
    sys.exit(failed > 0)


if __name__ == '__main__':
    main()
