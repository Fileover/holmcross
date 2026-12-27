#!/usr/bin/env python3
"""shoppages.py -- the shops, the smith, the Magic Guild, the questions of a talk, names and saves as pages on the second screen; some minutes

    port/pk port/tests/shoppages.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=8 runs so many games at a time (else one).

    same        something is done in every shop: once with a finger, once with the buttons and the page below, and once in the game's own windows. The money, the goods, what
                everybody wears, their ARMs and spells are the same at the end; with the buttons all of the game's memory is, but for what it draws
    pictures    every page at every size: all that a finger needs is there. They stay in build/port/shoppages/

What it writes goes to build/port/shoppages/ (never into git).
"""
import re
import sys
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import lower                                        # noqa: E402
from lower import ON, POOL                          # noqa: E402

OUT = Path('build/port/shoppages')
PLACES = {name: int(at, 16) & 0x1FFFFF for at, name in re.findall(r'^V (\w+) \w+ (\w+)$', Path('port/names.txt').read_text(), re.M)}
SHOPS = 'buy', 'refuse', 'sell', 'smith', 'guild', 'known', 'inn', 'name'
WAYS = dict(finger=((), 1), buttons=((), 0), windows=(('--main-menu=ingame',), 0))
SIZES = '320x320', '640x480', '480x854', '1920x1080', '2160x1920'


def run(title, play, *options, **names):
    return lower.run(title, 'port/tests/shoppages/%s.play' % play, *options, keep=True, **names)


def goods(memory):
    """of gameState: the three of the party, and the items, ARMs, Fast Draws, spells and money; then the names of the three and of the spell of name.play"""
    at, names, spell = (PLACES[name] for name in ('gameState', 'charNames', 'spellNames'))
    spell = int.from_bytes(memory[spell + 20:spell + 24], 'little') & 0x1FFFFF
    return memory[at + 8:at + 0xB0], memory[at + 0x174:at + 0x408], memory[names:names + 0x33] + memory[spell:spell + 12]


def same():
    def one(job):
        shop, way = job
        options, fingers = WAYS[way]
        title = '%s-%s' % job
        run(title, shop, *ON, *options, fingers=fingers)
        memory = (OUT / (title + '.ram')).read_bytes()
        (OUT / (title + '.ram')).unlink()
        return memory

    jobs = [(shop, way) for shop in SHOPS for way in WAYS]
    found = dict(zip(jobs, POOL.map(one, jobs)))
    for shop in SHOPS:
        memory = {way: found[shop, way] for way in WAYS}
        for way in 'finger', 'buttons':
            other = ['%d+%x' % (k, at) for k in (0, 1, 2) for at, (a, b) in enumerate(zip(goods(memory[way])[k], goods(memory['windows'])[k])) if a != b]
            assert not other, '%s: with the %s it ends in another way: %s' % (shop, way, ' '.join(other[:9]))
        differ = [hex(at) for at in range(0x10000, len(memory['windows'])) if memory['buttons'][at] != memory['windows'][at]]
        assert not differ, '%s: %d bytes of the memory are other ones with the page, from %s on' % (shop, len(differ), differ[0])
    for shop, other, part in ('buy', 'smith', 1), ('sell', 'known', 1), ('guild', 'known', 1), ('buy', 'smith', 0), ('name', 'buy', 2):
        assert goods(found[shop, 'windows'])[part] != goods(found[other, 'windows'])[part], '%s: nothing has been done' % shop
    return '%d visits; the same with a finger, with the buttons and in the game\'s own windows' % len(SHOPS)


def pictures():
    list(POOL.map(lambda job: run('%s-%s' % job, job[0], '--second=' + job[1], '--second-screen', fingers=1), [(shop, size) for shop in SHOPS for size in SIZES]))
    return 'a finger finds all it needs at %s' % ', '.join(SIZES)


CHECKS = [same, pictures]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    lower.OUT = OUT
    failed = 0
    for check in CHECKS:
        if sys.argv[1:] and not any(check.__name__.startswith(wanted) for wanted in sys.argv[1:]):
            continue
        try:
            print('%-14s ok    %s' % (check.__name__, check()), flush=True)
        except (AssertionError, KeyError) as error:
            failed += 1
            print('%-14s FAILS %s' % (check.__name__, error), flush=True)
    sys.exit(failed > 0)


if __name__ == '__main__':
    main()
