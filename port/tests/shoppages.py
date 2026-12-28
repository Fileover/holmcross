#!/usr/bin/env python3
"""shoppages.py -- the shops, the smith, the Magic Guild, the questions of a talk, names and saves as pages on the second screen; some minutes

    port/pk port/tests/shoppages.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=8 runs so many games at a time (else one).

    same        something is done in every shop: once with a finger, once with the buttons and the page below, and once in the game's own windows. The money, the goods, what
                everybody wears, their ARMs and spells are the same at the end; with the buttons all of the game's memory is, but for what it draws. So it goes with a new
                game from the title, with loading and saving, and with an empty card that is to be formatted: the card is the same too, but for a few frames of the time
                played when a finger saves
    pictures    every page at every size: all that a finger needs is there. They stay in build/port/shoppages/

What it writes goes to build/port/shoppages/ (never into git). WILDARMS_DISC=FILE plays with another disc, a European one.
"""
import os
import re
import sys
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import lower                                        # noqa: E402
import patches                                      # noqa: E402
from lower import ON, POOL                          # noqa: E402

OUT = Path('build/port/shoppages')
PLACES = {name: int(at, 16) & 0x1FFFFF for at, name in re.findall(r'^V (\w+) \w+ (\w+)$', Path('port/names.txt').read_text(), re.M)}
SHOPS = 'buy', 'refuse', 'sell', 'smith', 'guild', 'known', 'inn', 'name', 'title', 'load', 'save', 'cards'
WAYS = dict(finger=((), 1), buttons=((), 0), windows=(('--main-menu=ingame',), 0))
SIZES = '320x320', '640x480', '480x854', '1920x1080', '2160x1920'


def scripts():
    """where the scripts of town.play's people begin, which another language has moved: known by their first commands"""
    town, first = 4, 0x8014F000
    block = patches.Disc(Path(os.environ.get('WILDARMS_DISC', 'disc/Wild Arms (USA).bin'))).read('BIN/CDSTG.BIN', town * 0x91000, 0x15000)
    result = {}
    for name, before, begins in (('atItems', b'', rb'\x08\x13\x10\0\0\x10\0\0\x01..\x01.\x09\0\x08\x13\x10\0\0\x10\x01\0\x01'), ('atGuild', b'', rb'\x01..\x08\x13\x10\x53\0\x10\0\0\x01'),
                                 ('atSmith', rb'\x0a\x13\x10\0\0\x10\x01\0', rb'\x01..\x01..\0\x01..\x01..\0'), ('atName', b'', rb'\x16\x02\x03\x01\x0b\0\x13\x10\x03\0\x10')):
        found = [match.start(1) for match in re.finditer(before + b'(' + begins + b')', block, re.S)]
        assert len(found) == 1, '%s: %d places' % (name, len(found))
        result[name] = hex(first + found[0])
    return dict(result, inName=int(result['atName'], 16) - first)


SCRIPTS = scripts()


def run(title, play, *options, **names):
    if play == 'cards':                             # an empty one, never formatted, in the second place
        second = OUT / (title + '-second.mcd')
        second.write_bytes(bytes(0x20000))
        options = *options, '--card2=%s' % second
    return lower.run(title, 'port/tests/shoppages/%s.play' % play, *options, intro=play == 'title', keep=True, card=play == 'save', **SCRIPTS, **names)


def goods(memory):
    """of gameState: the three of the party, and the items, ARMs, Fast Draws, spells and money; then the names of the three and of the spell of name.play"""
    at, names, spell = (PLACES[name] for name in ('gameState', 'charNames', 'spellNames'))
    spell = int.from_bytes(memory[spell + 20:spell + 24], 'little') & 0x1FFFFF
    return memory[at + 8:at + 0xB0], memory[at + 0x174:at + 0x408], memory[names:names + 0x33] + memory[spell:spell + 12]


def played(card, at):
    """whether this is a byte of the time played, which save.play makes so many frames just before; a finger takes some frames more or less"""
    return 1000000 <= int.from_bytes(card[at & ~3:(at & ~3) + 4], 'little') < 1000100


def same():
    cards = {}

    def one(job):
        shop, way = job
        options, fingers = WAYS[way]
        title = '%s-%s' % job
        run(title, shop, *ON, *options, fingers=fingers)
        memory = (OUT / (title + '.ram')).read_bytes()
        (OUT / (title + '.ram')).unlink()
        if shop in ('save', 'cards'):
            card = OUT / (title + ('.mcd' if shop == 'save' else '-second.mcd'))
            cards[shop, way] = card.read_bytes()
            card.unlink()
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
    for (shop, way), card in cards.items():
        wanted = cards[shop, 'windows']
        differ = [hex(at) for at, (a, b) in enumerate(zip(card, wanted)) if a != b and not (way == 'finger' and played(card, at) and played(wanted, at))]
        assert not differ, '%s: with the %s %d bytes of the card are other ones, from %s on' % (shop, way, len(differ), differ[0])
    assert cards['save', 'windows'] != lower.BEST.read_bytes() and cards['cards', 'windows'][:2] == b'MC', 'nothing has been saved, or formatted'
    for shop, other, part in ('title', 'load', 0), ('buy', 'smith', 1), ('sell', 'known', 1), ('guild', 'known', 1), ('buy', 'smith', 0), ('name', 'buy', 2):
        assert goods(found[shop, 'windows'])[part] != goods(found[other, 'windows'])[part], '%s: nothing has been done' % shop
    return '%d visits; the same with a finger, with the buttons and in the game\'s own windows' % len(SHOPS)


def pictures():
    list(POOL.map(lambda job: run('%s-%s' % job, job[0], '--second=' + job[1], '--second-screen', fingers=1), [(shop, size) for shop in SHOPS for size in SIZES]))
    for left in list(OUT.glob('*.ram')) + list(OUT.glob('*.mcd')):
        left.unlink()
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
