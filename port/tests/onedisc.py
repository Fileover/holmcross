#!/usr/bin/env python3
"""onedisc.py -- the game with a European disc alone, laid out as the American one (port/sys/relay.c)

    port/pk port/tests/onedisc.py [NAME...]

NAME picks checks by the start of their names; without one, all of them, JOBS side by side (8). The European discs are only read:

    LANGUAGE_DISC=FILE      the English one (default: build/language/europe.bin, if that is there)
    SPANISH_DISC=FILE       the Spanish one (build/language/spain.bin)

    data-NAME       every object of every program and overlay beside the one of the American disc: what is not equal is a text, where one stands, a letter, a
                    packed picture, or one of a few things that are counted by name below
"""
import os
import re
import shutil
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import music                                        # noqa: E402

OUT = Path('build/port/onedisc')
PROGRAM = os.environ.get('PROGRAM', 'build/port/wildarms')
OURS = Path('disc/Wild Arms (USA).bin')
DISCS = {'europe': Path(os.environ.get('LANGUAGE_DISC', 'build/language/europe.bin')), 'spain': Path(os.environ.get('SPANISH_DISC', 'build/language/spain.bin'))}

HEAD = 0x800                                        # of a program: before what is loaded
PLACES = {'boot': ('EXE/SCUS_946.08', HEAD, 0), 'opening': ('EXE/OPENING.EXE', HEAD, 0), 'main': ('EXE/WILDARMS.EXE', HEAD, 0), 'ut0': ('SYS/UT0.OVR', 0, 0),
          'cdef': ('BIN/CDEF.BIN', 0, 0x7000), 'cdgd': ('BIN/CDGD.BIN', 0, 0x65800), 'cdstg': ('BIN/CDSTG.BIN', 0, 0x91000)}
FONT = range(0x8001F110, 0x8001F110 + 0x1800)
# What a European disc has of its own besides texts, in words: packed pictures (the publisher's lines and the letters of the logo, which end with zeros), what stands in
# front of an object of the libraries and nobody reads, and windows with other places or widths
PICTURES = {('boot', 'D_80011940'): 1833, ('boot', 'D_800139A4'): 412, ('opening', 'fontImage'): 1833}
LIBRARIES = {('boot', 'D_80021F98'): 2, ('boot', 'D_80024034'): 2, ('boot', 'D_80026AFC'): 2, ('opening', 'D_8014DCCC'): 2, ('opening', 'D_80150288'): 2,
             ('opening', 'D_80152FD4'): 2, ('opening', 'D_8015F0BC'): 1, ('main', 'D_800B62B8'): 2, ('main', 'D_800B97C4'): 2, ('main', 'D_800BBDFC'): 2}
WINDOWS = {('main', 'startCharRects'): 6, ('main', 'cardAskRect'): 2, ('main', 'saveAskRect'): 2}
OWN = {'europe': {**PICTURES, **LIBRARIES, **WINDOWS}, 'spain': {**PICTURES, **LIBRARIES, **WINDOWS, ('main', 'D_800C8868'): 2}}


def need(name):
    if not DISCS[name].exists():
        raise LookupError('left out: no %s' % DISCS[name])


# ===== What there is =====

def modules():
    """{name: {'ranges': [(from, to)] that nobody reads, 'names': [(address, name)], 'end': address}} of port/names.txt"""
    result, now = {}, None
    for line in Path('port/names.txt').read_text().splitlines():
        words = line.split()
        if not words or words[0] == '#':
            continue
        if words[0] == 'module':
            now = result[words[1]] = {'ranges': [], 'names': [], 'end': 0}
        elif now is None:
            continue
        elif words[0] == 'end':
            now['end'] = int(words[1], 16)
        elif words[0] in ('code', 'jumps', 'fixed'):
            now['ranges'].append((int(words[1], 16), int(words[2], 16)))
        elif words[0] in 'vV':
            now['names'].append((int(words[1], 16), words[3]))
    for module in result.values():
        module['names'].sort()
    return result


def layout():
    """{module: (areas of texts, {address of a word that leads to one}, end of the data)} of port/sys/relaylist.c"""
    result = {}
    for name, body in re.findall(r'/\* ===== (\w+) ===== \*/\n(.*?)(?=/\* =====|const relayModule_t relayModules)', Path('port/sys/relaylist.c').read_text(), re.S):
        lists = {kind: [[int(n, 0) for n in one.split(',')] for one in re.findall(r'\{ ([^}]*?,[^}]*?) \}', rows)]
                 for kind, rows in re.findall(r'relay(Part|Piece|Word|Text)_t \w+\[\] = \{(.*?)\n\};', body, re.S)}
        areas = [(part[2], part[1]) for part in lists.get('Part', ()) if part[2]] + [(to, to + room) for _, to, room in lists.get('Text', ())]
        words = {at for at, *_ in lists.get('Text', ())}
        for at, to in lists.get('Word', ()):
            words.update(range(at, at + to * 4, 4) if to < 0x80000000 else ())
        until = max([part[1] for part in lists.get('Part', ())] + [piece[1] for piece in lists.get('Piece', ())])
        result[name] = areas, words, until
    return result


def files_of(disc, name):
    """the files of a disc as the port sees them"""
    to = OUT / 'files' / name
    if not (to / 'done').exists():
        shutil.rmtree(to, ignore_errors=True)
        to.mkdir(parents=True)
        subprocess.run(['timeout', '100', PROGRAM, '--disc=%s' % disc, '--card1=none', '--disc-files=%s' % to], check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (to / 'done').touch()
    return to


def data(name):
    need(name)
    ours, theirs = files_of(OURS, 'usa'), files_of(DISCS[name], name)
    plans, kinds, strange, objects = layout(), Counter(), Counter(), 0
    for module, what in modules().items():
        kind = re.match(r'[a-z]+(?:0$)?', module)[0]
        path, start, stride = PLACES[kind]
        number = int(module[len(kind):] or 0) if stride else 0
        base = min([one[0] for one in what['ranges']] + [one[0] for one in what['names']])
        base = {'boot': 0x80011420, 'main': 0x80011420, 'opening': 0x80140000, 'ut0': 0x801B0000, 'cdstg': 0x8014F000}.get(kind, 0x8017C000)
        parts = []
        for folder in ours, theirs:
            with open(folder / path, 'rb') as file:
                file.seek(start + number * stride)
                parts.append(file.read(what['end'] - base))
        areas, words, until = plans.get(module, ((), (), what['end']))
        unread = [False] * (len(parts[0]) // 4)
        for a, b in what['ranges']:
            unread[(a - base) // 4:(b - base) // 4] = [True] * ((b - a) // 4)
        first = what['ranges'][0][0] if kind == 'cdstg' else base
        names = [one for one in what['names'] if base <= one[0] < what['end']]
        at_name, seen = 0, set()
        for i in range((first - base) // 4, min(len(parts[0]), len(parts[1])) // 4):
            at = base + i * 4
            while at_name < len(names) and names[at_name][0] <= at:
                at_name += 1
            if unread[i]:
                continue
            owner = names[at_name - 1][1] if at_name else '?'
            seen.add(owner)
            if parts[0][i * 4:i * 4 + 4] == parts[1][i * 4:i * 4 + 4]:
                continue
            if kind in ('cdef', 'cdgd') and at >= until:
                kinds['left there by the makers'] += parts[1][i * 4:i * 4 + 4] == bytes(4)
                strange[module, owner] += parts[1][i * 4:i * 4 + 4] != bytes(4)
            elif at in words:
                kinds['address of a text'] += 1
            elif any(a <= at < b for a, b in areas):
                kinds['text'] += 1
            elif module == 'main' and at in FONT:
                kinds['letter'] += 1
            else:
                strange[module, owner] += 1
        objects += len(seen)
    strange = {one: count for one, count in strange.items() if count}
    assert strange == OWN[name], 'other than expected: %s' % sorted(set(strange.items()) ^ set(OWN[name].items()))
    return '%d objects; words that differ: %s; of packed pictures %d, before libraries %d, of windows %d' % (
        objects, ', '.join('%s %d' % one for one in kinds.items()), sum(PICTURES.values()), sum(LIBRARIES.values()),
        sum(OWN[name].values()) - sum(PICTURES.values()) - sum(LIBRARIES.values()))


CHECKS = [('data-' + name, data, (name,)) for name in DISCS]


def main(names):
    OUT.mkdir(parents=True, exist_ok=True)
    shutil.rmtree(OUT / 'files', ignore_errors=True)
    if not DISCS['europe'].exists() and not DISCS['spain'].exists():
        print('left out: no European disc')
        return 0
    files_of(OURS, 'usa')

    def run(check):
        name, what, given = check
        try:
            return 'ok: %s' % what(*given), 0
        except LookupError as why:
            return str(why), 0
        except AssertionError as error:
            return 'FAILS: %s' % error, 1

    checks = [one for one in CHECKS if not names or any(one[0].startswith(start) for start in names)]
    failed = 0
    for check, (said, is_wrong) in zip(checks, music.POOL.map(run, checks)):
        print('%-16s%s' % (check[0], said), flush=True)
        failed += is_wrong
    print('\n%d of %d without a fault' % (len(checks) - failed, len(checks)))
    return failed != 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
