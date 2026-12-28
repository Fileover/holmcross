#!/usr/bin/env python3
"""onedisc.py -- the game with a European disc alone, laid out as the American one (port/sys/relay.c)

    port/pk port/tests/onedisc.py [NAME...]

NAME picks checks by the start of their names; without one, all of them, JOBS side by side (8). The European discs are only read:

    EUROPEAN_DISCS=FOLDER   where their .bin files are (default: build/language), whatever they are called: each is known by the program that it starts
    LANGUAGE_DISC=FILE      one that lies elsewhere

In the names of the checks they are europe (the English one, SCES-00321), france, germany, italy and spain; what is not there is left out.

    data-NAME       every object of every program and overlay beside the one of the American disc: what is not equal is a text, where one stands, a letter, a
                    packed picture, or one of a few things that are counted by name below
    saves-NAME      a save of the American disc goes to this one and back: the names that the player gave stay, and each disc shows its own for the others
    states-NAME     a save state of each disc: this one's is taken up, and those of the others are refused with the name of the disc that they belong to
    maps-NAME       every map that another one leads to, by one entrance (it needs the listings of tools/dk make maps), with the exploring player: it does and says the same as with
                    the American disc, but on maps whose texts are others, and ends in the same place, or half a step from it there
    battles-NAME    some of every kind of battles.py: the same course as with the American disc
    patches-NAME    a patch for this very disc is put over it before it is laid out anew: a text, two addresses and a map come out right. One for the American
                    disc, one that does not say for which it is, and a file of the European disc are refused with the reason; a file that is made of the
                    American one is taken
    cards-NAME      every question and message of the memory card's screens, and the choice of the first character (cardscreens.play): each is whole and in the
                    middle of its window, and so are, with the English disc, texts that the test makes MORE per cent longer: the game says of none that words of it find no room.
                    The same for the helps in the menus of each, which have to stay in their line (longerhelp.play)
    cards-usa       with BEFORE=FILE, the program as it was before: with the American disc all those pictures, of both screens, are the same as there
    sum-NAME        RetroAchievements is asked for the sum of the disc's own first program, and a server that does not know it leads to nothing but a line
"""
import functools
import hashlib
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import threading
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import achieve                                      # noqa: E402
import battles                                      # noqa: E402
import cards                                        # noqa: E402
import compare                                      # noqa: E402
import music                                        # noqa: E402
import patches                                      # noqa: E402
import resolution                                   # noqa: E402
import states                                       # noqa: E402
from owncard import own_card                        # noqa: E402

OUT = Path('build/port/onedisc')
PROGRAM = os.environ.get('PROGRAM', 'build/port/wildarms')
OURS = Path('disc/Wild Arms (USA).bin')
NAMES = {b'SCES_003.21': 'europe', b'SCES_011.71': 'france', b'SCES_011.72': 'germany', b'SCES_011.73': 'italy', b'SCES_011.74': 'spain'}


def discs():
    """{name: file} of the European discs that there are"""
    result = {}
    for file in [*sorted(Path(os.environ.get('EUROPEAN_DISCS', 'build/language')).glob('*.bin')), *(Path(os.environ[one]) for one in ('LANGUAGE_DISC',) if one in os.environ)]:
        with open(file, 'rb') as image:             # its first directory and SYSTEM.CNF lie early
            start = image.read(0x20000)
        name = next((name for boot, name in NAMES.items() if boot in start), None)
        if name:
            result[name] = file
    return result


DISCS = discs()

HEAD = 0x800                                        # of a program: before what is loaded
PLACES = {'boot': ('EXE/SCUS_946.08', HEAD, 0), 'opening': ('EXE/OPENING.EXE', HEAD, 0), 'main': ('EXE/WILDARMS.EXE', HEAD, 0), 'ut0': ('SYS/UT0.OVR', 0, 0),
          'cdef': ('BIN/CDEF.BIN', 0, 0x7000), 'cdgd': ('BIN/CDGD.BIN', 0, 0x2D000), 'cdstg': ('BIN/CDSTG.BIN', 0, 0x91000)}
FONT = range(0x8001F110, 0x8001F110 + 0x1800)
# What a European disc has of its own besides texts, in words: packed pictures (the publisher's lines and the letters of the logo, which end with zeros), what stands in
# front of an object of the libraries and nobody reads, and windows with other places or widths
PICTURES = {('boot', 'D_80011940'): 1833, ('boot', 'D_800139A4'): 412, ('opening', 'fontImage'): 1833}
LIBRARIES = {('boot', 'D_80021F98'): 2, ('boot', 'D_80024034'): 2, ('boot', 'D_80026AFC'): 2, ('opening', 'D_8014DCCC'): 2, ('opening', 'D_80150288'): 2,
             ('opening', 'D_80152FD4'): 2, ('opening', 'D_8015F0BC'): 1, ('main', 'D_800B62B8'): 2, ('main', 'D_800B97C4'): 2, ('main', 'D_800BBDFC'): 2}
WINDOWS = {('main', 'startCharRects'): 6, ('main', 'cardAskRect'): 2, ('main', 'saveAskRect'): 2}
OWN = {name: {**PICTURES, **LIBRARIES, **WINDOWS} for name in NAMES.values()}
for name in ('france', 'germany', 'italy', 'spain'):    # not the English one
    OWN[name]['main', 'D_800C8868'] = 2


def need(name):
    if name not in DISCS:
        raise LookupError('left out: that disc is not in the folder')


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


UNPACKING = threading.Lock()


def files_of(disc, name):
    """the files of a disc as the port sees them"""
    to = OUT / 'files' / name
    with UNPACKING:                                 # several checks want them
        if not to.exists():
            to.mkdir(parents=True)
            subprocess.run(['timeout', '100', PROGRAM, '--disc=%s' % disc, '--card1=none', '--disc-files=%s' % to], check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return to


def records(block, at):
    """the sounds of a map; none where something else stands, an address"""
    result = []
    while block[at] != 0xFF and block[at + 3] != 0x80:
        result.append(block[at:at + 8])
        at += 8
    return result


def check_tables(ours, theirs, plans):
    """what a map's head leads to: nothing of it is where the program stands, the sounds are the same, and so are the small tables of the sounds"""
    moved = 0
    with open(ours / 'BIN/CDSTG.BIN', 'rb') as a, open(theirs / 'BIN/CDSTG.BIN', 'rb') as b:
        for name, what in plans.items():
            if not name.startswith('cdstg'):
                continue
            first, heads = min(one[0] for one in what['ranges']) - 0x8014F000, []
            for file in a, b:
                file.seek(int(name[5:]) * 0x91000)
                block = file.read(0x15000)
                heads.append((block, [at and at - 0x8014F000 for at in struct.unpack_from('<18I', block, 0x40)]))
            (old, was), (new, now) = heads
            wrong = [i for i in range(18) if i != 15 and now[i] and first <= now[i] < what['end'] - 0x8014F000]
            wrong += [9] if was[9] and old[was[9]] != new[now[9]] else []
            wrong += [10] if was[10] and records(old, was[10]) != records(new, now[10]) else []
            assert not wrong and [not at for at in was] == [not at for at in now], '%s: the tables %s of its head' % (name, wrong)
            if not was[16]:
                continue
            offsets = [list(iter(functools.partial(next, iter(struct.unpack_from('<33i', block, head[16]))), -1)) for block, head in heads]
            for i, at in enumerate(offsets[0]):
                size = min([one for one in offsets[0] if one > at], default=at + 100) - at
                assert old[was[17] + at:was[17] + at + size] == new[now[17] + offsets[1][i]:][:size], '%s: sound %d' % (name, i)
            moved += offsets[0] != offsets[1]
    return moved


def data(name):
    need(name)
    ours, theirs = files_of(OURS, 'usa'), files_of(DISCS[name], name)
    check_tables(ours, theirs, modules())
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


# ===== The game =====

BATTLES = ThreadPoolExecutor(int(os.environ.get('JOBS', 8)))     # apart from the checks, which wait for these
BEFORE, TOURS = threading.Lock(), {}
WAR, WARS = threading.Lock(), {}

CARD = Path('build/port/cards/wild-arms.14496.mcd')
SEAL = 1                                            # a save of it, on a seal
SPELLS, ARM, SLOT = 0xF14, 0x1494, 22               # of a save (port/game/savenames.c)


def run(name, disc, script, *options, program=None):
    """runs the game with one disc, in a folder where no other lies; gives its log"""
    folder = OUT / 'alone'
    folder.mkdir(exist_ok=True)
    link = folder / 'port'
    if not link.is_symlink():
        try:
            link.symlink_to(Path('port').resolve())
        except FileExistsError:
            pass
    done = subprocess.run(['timeout', '120', str(Path(program or PROGRAM).resolve()), '--disc=%s' % disc.resolve(), '--headless', '--fast', '--log=sys,cd', '--card2=none',
                           '--play=port/tests/' + script, *options], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=folder)
    log = done.stdout.decode('latin1')
    (OUT / (name + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d: %s' % (name, done.returncode, '; '.join(re.findall(r'STOP.*|play: \w+\.play:\d+: .*', log)[-2:]))
    return log


def write_name(card, slot, place, size, name):
    """gives a spell in a save another name, as the player does"""
    data = bytearray(card.read_bytes())
    block = cards.files(bytes(data))['BASCUS-94608WILDARM%X' % slot][0][0]
    at = block * 8192 + 0x200 + place
    assert data[at] < 2 and len(name) + 2 <= size
    data[at + 1:at + size] = name.ljust(size - 1, b'\0')
    card.write_bytes(data)


def save_of(card, slot):
    data = cards.files(card.read_bytes())['BASCUS-94608WILDARM%X' % slot][1]
    return data[0x200:]


def names_of(save, sizes):
    """icon and letters of each name in an American save; what the American disc has behind an end is nobody's"""
    result = []
    for start, size in [(SPELLS + sum(sizes[:i]), sizes[i]) for i in range(64)] + [(ARM, SLOT)]:
        slot = save[start:start + size]
        result.append(slot[:1] + slot[1:].partition(b'\0')[0])
    return result


def saves(name):
    """a save of the American game goes to a European disc, is saved there, and comes back"""
    need(name)
    card = (OUT / ('saves-%s.mcd' % name)).resolve()
    shutil.copy(CARD, card)
    sizes = [int(size) for size in re.findall(r'\{ (\d+), 0x\w+ \}', Path('port/sys/relaylist.c').read_text().partition('relayNames_t relayNames')[2])]
    write_name(card, SEAL, SPELLS + sum(sizes[:2]), sizes[2], b'Testy')
    before = save_of(card, SEAL)
    for number, disc in enumerate((DISCS[name], OURS)):
        log = run('saves-%s-%d' % (name, number), disc, 'save.play,slot=%d,to=%d' % ((SEAL, 13)[number], 13 + number), '--card1=%s' % card, '--skip-intro')
        assert 'saved to slot' in log
    subprocess.run([sys.executable, 'port/tools/cards.py', 'check', str(card)], check=True, stdout=subprocess.DEVNULL)
    there, back = save_of(card, 13), save_of(card, 14)
    assert names_of(back, sizes) == names_of(before, sizes), 'the names have changed on the way'
    slots = [there[SPELLS + i * SLOT:SPELLS + (i + 1) * SLOT] for i in range(64)]
    is_same = there[SPELLS:ARM + SLOT] == before[SPELLS:ARM + SLOT]
    marked = sum(slot[slot.find(0, 1) + 1] == 1 for slot in slots if 0 < slot.find(0, 1) < SLOT - 1)
    assert is_same or (marked == 63 and slots[2][1:6] == b'Testy'), '%d names of the disc' % marked
    card.unlink()
    return 'there and back, with a name that the player gave; %s' % ('to the byte the American one' if is_same else '%d names were the disc\'s own' % marked)


def kept(name, check):
    """the file of a state that is kept with this disc"""
    folder = OUT / ('kept-%s-%s' % (name, check))
    card = folder.with_suffix('.mcd')
    shutil.rmtree(folder, ignore_errors=True)
    own_card(resolution.CARD, card)
    subprocess.run(['timeout', '120', PROGRAM, '--disc=%s' % DISCS.get(name, OURS), '--headless', '--fast', '--card1=%s' % card, '--card2=none', '--skip-intro',
                    '--states=%s' % folder, '--play=port/tests/states/keep.play,slot=%d,name=%s' % (resolution.FIELD, folder)],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    card.unlink()
    return folder / 'state-01.wastate'


BELONGS = {'usa': 'It belongs to the American disc.', 'europe': 'It belongs to the European disc SCES-00321.', 'france': 'It belongs to the French disc SCES-01171.',
           'germany': 'It belongs to the German disc SCES-01172.', 'italy': 'It belongs to the Italian disc SCES-01173.', 'spain': 'It belongs to the Spanish disc SCES-01174.'}


def states_(name):
    need(name)
    states.OUT.mkdir(parents=True, exist_ok=True)
    of = ['usa', *DISCS]
    for other in of:
        folder = OUT / ('states-%s-%s' % (name, other))
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
        shutil.copy(kept(other, name), folder)
        code, log, _ = states.take('onedisc-%s-%s' % (name, other), folder, 3, PROGRAM, '--disc=%s' % DISCS[name])
        assert not code, '%s: exit %d' % (other, code)
        assert ('state: taken up' in log) == (other == name) and (other == name or BELONGS[other] in log), 'of %s: %s' % (other, re.findall(r'states?: (.*)', log)[-2:])
        shutil.rmtree(folder)
    return 'its own is taken up, and %d others are refused' % (len(of) - 1)


def in_order(log, *left_out):
    """what a run has said, without times and places of its own"""
    lines = []
    for line in log.splitlines():
        if not re.search('|'.join(('drawing:', 'laid out as', 'disc:', 'port program', 'of the data from', 'the table at', r'\.bin: ', 'STOP', *left_out)), line):
            lines.append(re.sub(r'\d+(\.\d+)? ms|0x801[4-6]\w+|0x00[45]\w+|build/\S+', '', line))
    return lines


def tour(name, disc):
    """{map: (what it said, its last picture)}"""
    folder = OUT / ('maps-' + name)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(exist_ok=True)
    places = {}
    for listing in sorted(Path('build/maps').glob('map*.txt')):
        for place in re.findall(r'GoTo (\d+), (\d+), (\d+), (-?\d+)', listing.read_text()):
            if int(place[0]) < 128 and int(place[1]) < 65534 and int(place[2]) < 65534:
                places.setdefault(int(place[0]), place)
    if not places:
        raise LookupError('left out: no listings of the maps')

    def visit(place):
        number, x, z, facing = place
        title = folder / ('m' + number)
        card = title.with_suffix('.mcd')
        shutil.copy(CARD, card)
        script = title.with_suffix('.play')
        script.write_text('include port/tests/load.play\nwait 10\ninclude port/tests/goto.play\nwait 60\nshot %s-a.png\nexplore 300 %s\n'
                          'show map leaderX leaderZ running screens\nshot %s-b.png\nstop\n' % (title, number, title))
        done = subprocess.run(['timeout', '100', PROGRAM, '--disc=%s' % disc, '--headless', '--fast', '--skip-intro', '--log=sys,snd', '--card1=%s' % card, '--card2=none',
                               '--play=%s,slot=12,toMap=%s,toX=%s,toZ=%s,toDir=%d' % (script, number, x, z, max(0, int(facing)))],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        log = done.stdout.decode('latin1')
        title.with_suffix('.log').write_text(log)
        card.unlink()
        assert done.returncode == 0, 'map %s: exit %d %s' % (number, done.returncode, re.findall(r'STOP.*|play: \w+\.play:\d+: .*', log)[-1:])
        return int(number), (in_order(log), Path('%s-b.png' % title).read_bytes())

    return dict(list(BATTLES.map(visit, places.values())))


STEP = 8                                            # dots: a longer text takes a moment more, and then the last step is not done yet
OTHER_SCENES = {'italy': {91}}                      # the script of that map has a scene less there, with 42 commands


def maps(name):
    need(name)
    with BEFORE:                                    # both checks want it
        if 'usa' not in TOURS:
            TOURS['usa'] = tour('usa', OURS)
    ours, theirs = TOURS['usa'], tour(name, DISCS[name])
    said = [number for number in ours if ours[number][0] != theirs[number][0]]
    shown = [number for number in ours if ours[number][1] != theirs[number][1]]
    blocks = [files_of(*one) / 'BIN/CDSTG.BIN' for one in ((OURS, 'usa'), (DISCS[name], name))]
    with open(blocks[0], 'rb') as a, open(blocks[1], 'rb') as b:
        reworded = [number for number in range(128) if a.read(0x91000) != b.read(0x91000)]
    ends = [{number: re.search(r'play: map = (\d+) .* leaderX = (\d+) .* leaderZ = (\d+) ', '\n'.join(one[number][0])) for number in ours} for one in (ours, theirs)]
    assert all(all(one.values()) for one in ends), 'no end on %s' % [number for number in ours if not all(one[number] for one in ends)]
    ends = [{number: [int(part) for part in end.groups()] for number, end in one.items()} for one in ends]
    away = [number for number in ours if ends[0][number][0] != ends[1][number][0]
            or max(abs(a - b) for a, b in zip(ends[0][number], ends[1][number])) > (STEP if number in reworded else 0)]
    assert set(away) <= OTHER_SCENES.get(name, set()), 'the walk ends elsewhere on %s' % away
    assert set(said) <= set(reworded), 'another course on the maps %s' % sorted(set(said) - set(reworded))
    return '%d maps, of which %d have other words; %d took another course to the frame and %d end with another picture' % (len(ours), len(reworded), len(said), len(shown))


SOME = ('attack', 'defend_1', 'arm_3', 'draw_06', 'learn_11', 'spell_0', 'spell_4', 'item_00', 'mystic_02', 'force_', 'guardian_1', 'high_0', 'skill_01', 'skill_12',
        'scene_', 'event_2', 'state_1', 'auto_2_150', 'encounter_1')


def fight(name, disc):
    """{battle: (what it said, how it failed or nothing)}"""
    def one(action):
        title = 'battle-%s-%s' % (name, action[0])
        said = battles.run((title, *action[1:]), False, 0, 1, '', ['--disc=%s' % disc])
        fails = '' if ' ok: ' in said else said.replace(title, action[0])
        log = in_order((OUT / (title + '.log')).read_text(encoding='latin1').replace(title, action[0]))
        for file in OUT.glob(title + '*'):
            file.unlink()
        return action[0], (log, fails)

    battles.OUT, battles.PROGRAM = OUT, PROGRAM
    return dict(BATTLES.map(one, [action for action in battles.actions() + battles.scenes() if action[0].startswith(SOME)][::2]))


def battles_(name):
    need(name)
    with WAR:
        if 'usa' not in WARS:
            WARS['usa'] = fight('usa', OURS)
    ours, theirs = WARS['usa'], fight(name, DISCS[name])
    others = [battle for battle in ours if ours[battle] != theirs[battle]]
    assert not others, 'another course in %s' % others
    fails = [battle for battle in ours if theirs[battle][1]]
    assert all(ours[battle][1] for battle in fails), 'ends nowhere, and with the American disc it does: %s' % fails
    assert len(fails) <= 1, [theirs[battle][1] for battle in fails]
    # scene_menu does not come to its end in the 64-bit program, whichever the disc is; nor in a 32-bit one whose unset variables are 0
    return '%d battles, all with the same course' % len(ours) + (', but %s ends nowhere with any disc' % ', '.join(fails) if fails else '')


def look_at(name, disc, files):
    """what --check-mods says of each of these"""
    folder = OUT / ('mods-' + name)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    for file, data in files.items():
        (folder / file).parent.mkdir(exist_ok=True)
        (folder / file).write_bytes(data)
    done = subprocess.run(['timeout', '100', PROGRAM, '--disc=%s' % disc, '--mods=%s' % folder, '--check-mods'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    said = done.stdout.decode('latin1')
    return folder, {file.split('/')[0]: re.search(r'^%s\n((?:  .*\n)*)' % re.escape(file.split('/')[0]), said, re.M)[1] for file in files}


def patches_(name):
    need(name)
    disc, american = patches.Disc(DISCS[name]), patches.Disc(OURS)
    program, start = 'EXE/WILDARMS.EXE', 0x80011420 - HEAD
    names_at = dict((one, at) for at, one in modules()['main']['names'])['itemNames']
    exe, laid = disc.read(program), (files_of(DISCS[name], name) / program).read_bytes()

    def word(data, at):
        return struct.unpack_from('<I', data, at - start)[0]

    def text(data, at):
        return data[at - start:data.index(0, at - start)]

    first, second = (text(laid, word(laid, names_at + i * 4)) for i in (1, 2))
    own = start + exe.index(b'\0' + first + b'\0') + 1
    table = start + next(at for at in range(HEAD, len(exe), 4) if struct.unpack_from('<I', exe, at)[0] == own)
    assert text(exe, word(exe, table + 4)) == second, 'the table of this disc is not where it should be'
    pointers = struct.pack('<II', word(exe, table + 4), own)
    maps = disc.read('BIN/CDSTG.BIN', 0, 16)
    changes = disc.raw_changes(program, [(own - start, b'Z'), (table - start, pointers)]) + disc.raw_changes('BIN/CDSTG.BIN', [(8, bytes(8 * [0x77]))])
    unsigned = disc.raw_changes(program, [(own - start, b'Z')], sums=False)
    theirs = american.raw_changes(program, [(0x9000, b'Zz')])
    whole = american.read('SYS/PC0.BIN')
    folder, said = look_at(name, DISCS[name], {
        'right.ppf': patches.ppf3(changes, disc), 'sums.ppf': patches.ppf1(changes), 'silent.ppf': patches.ppf1(unsigned), 'american.ppf': patches.ppf3(theirs, american),
        'american-1.ppf': patches.ppf1(theirs), 'own-file/WILDARMS.EXE': exe, 'file/PC0.BIN': whole[:-1] + bytes([whole[-1] ^ 1])})
    refused = {file: 'cannot be used' in text for file, text in said.items()}
    assert refused == {'right.ppf': False, 'sums.ppf': False, 'silent.ppf': True, 'american.ppf': True, 'american-1.ppf': True, 'own-file': True, 'file': False}, said
    assert 'another disc' in said['american.ppf'] and 'for which disc' in said['silent.ppf'] and 'that of the European disc' in said['own-file'], said
    ram = OUT / ('patches-%s.ram' % name)
    run('patches-' + name, DISCS[name], 'load.play,slot=2', '--card1=none', '--skip-intro', '--mods=%s' % folder.resolve(), '--mod=right.ppf', '--dump=200:%s' % ram.resolve(),
        '--frames=210')
    memory = ram.read_bytes()

    def there(i):
        at = struct.unpack_from('<I', memory, names_at + i * 4 - 0x80000000)[0] - 0x80000000
        return memory[at:memory.index(0, at)]

    assert (there(1), there(2)) == (second, b'Z' + first[1:]), 'the texts did not change places'
    assert disc.read('BIN/CDSTG.BIN', 0, 16) == maps
    ram.unlink()

    # whatever such a patch writes where the port looks for its tables, addresses and sizes, it is said to be of use or not, and nothing stops
    chance, damaged = random.Random(name), {}
    files = ['EXE/WILDARMS.EXE', 'EXE/OPENING.EXE', 'BIN/CDSTG.BIN', 'BIN/CDEF.BIN', 'BIN/CDGD.BIN', 'SYS/UT0.OVR', *(one for one in disc.files if 'SCES' in one)]
    for i in range(60):
        file = chance.choice(files)
        places = [chance.randrange(0, 0x40) if chance.random() < 0.05 else chance.randrange(disc.files[file][1] // 4 - 1) for _ in range(300)]
        damaged['%02d.ppf' % i] = patches.ppf1(disc.raw_changes(file, sorted((at * 4, struct.pack('<I', chance.choice(
            (chance.getrandbits(32), 0x80010000 + chance.getrandbits(20), 0xFFFFFFFF, 0x7FFFFFFF)))) for at in set(places))))
    _, said = look_at(name + '-damaged', DISCS[name], damaged)
    good = sum('cannot be used' not in text for text in said.values())
    return 'one for this disc works; of the others %d are refused; of %d damaged ones %d can be used' % (sum(refused.values()), len(said), good)


def sum_(name):
    need(name)
    disc = patches.Disc(DISCS[name])
    boot = re.search(r'cdrom:\\*([^\s;]*)', disc.read('SYSTEM.CNF').decode())[1]
    exe = disc.read(boot.replace('\\', '/'))
    size = struct.unpack_from('<I', exe, 0x1C)[0] + HEAD
    right = hashlib.md5(boot.encode() + exe[:size]).hexdigest()
    achieve.OUT.mkdir(parents=True, exist_ok=True)
    server = achieve.Server()
    server.say = 'nogame'
    log = achieve.run('onedisc-' + name, 'wait 200\n' + achieve.PAGE + achieve.shot('page'), '--disc=%s' % DISCS[name], server=server)
    asked = {fields.get('m') for fields in server.of('achievementsets')}
    server.close()
    assert asked == {right}, 'asked for %s, and the disc has %s' % (asked, right)
    assert 'the server does not know this disc' in log and 'STOP' not in log
    return 'its own, and quiet when it is not known'


MORE = 41                                           # per cent: the longest texts of another European disc against the English ones
FULL_CARD = Path('build/port/cards/SCEVMC0-SCUS94608.mcd')
INFO, ASK, SAVE_ASK = (24, 160, 296, 194), (48, 88, 272, 150), (56, 80, 264, 130)      # inside the windows: left, top, right, bottom
# the pictures of cardscreens.play that have a text in the middle of a window; where, and whether it is wider than the two pictures below it
SCENES = {'01-checking': (INFO, 1), '02-format': (SAVE_ASK, 0), '03-formatting': (INFO, 1), '06-empty': (INFO, 1), '07-other': (INFO, 1), '08-ask1': (SAVE_ASK, 0), '08-ask2': (SAVE_ASK, 0),
          '09-run1': (SAVE_ASK, 1), '09-run2': (SAVE_ASK, 1), '10-failed1': (SAVE_ASK, 1), '10-failed2': (SAVE_ASK, 1), '14-failed2': (ASK, 1), '14-failed4': (ASK, 1), '15-failed': (ASK, 1)}


def bright(picture, area):
    """left and right of what is written there; 0, 0: nothing"""
    left, top, right, bottom = area
    columns = [x for x in range(left, right) if any(max(picture[y][x]) > 144 for y in range(top, bottom))]
    return (columns[0], columns[-1] + 1) if columns else (0, 0)


def show_cards(name, disc, longer, own, *second, program=None):
    """the pictures of every message, by their names, and the log"""
    folder = (OUT / ('cards-%s-%d%s' % (name, longer, '-before' * bool(program) + '-lower' * bool(second)))).resolve()
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    own_card(FULL_CARD, folder / 'card.mcd')
    log = run(folder.name, disc, 'cardscreens.play,name=%s/x,places=0,longer=%d,own=%d' % (folder, longer, own), '--skip-intro', '--card1=%s' % (folder / 'card.mcd'),
              '--second=1240x1080', *second, program=program)
    return {file.stem[2:]: file for file in sorted(folder.glob('x-*.png'))}, log


def cards_usa():
    before = os.environ.get('BEFORE')
    if not before:
        raise LookupError('left out: no BEFORE=FILE')
    count = 0
    for second in (), ('--second-screen',):         # with it the windows with questions are below, and not above
        ours, theirs = show_cards('usa', OURS, 0, 0, *second)[0], show_cards('usa', OURS, 0, 0, *second, program=before)[0]
        other = [one for one in theirs if one not in ours or compare.read_png(ours[one]) != compare.read_png(theirs[one])]
        assert ours.keys() == theirs.keys() and not other, 'other pictures than before: %s' % ', '.join(other)
        count += len(ours)
    return '%d pictures as before' % count


def cards_(name):
    need(name)
    lengths = (0, MORE) if name == 'europe' else (0,)
    for longer in lengths:
        pictures, log = show_cards(name, DISCS[name], longer, 1)
        assert 'does not fit' not in log, 'words are left out: %s' % re.findall(r'a text of \d+ letters', log)[:3]
        for scene, (area, is_middle) in SCENES.items():
            left, right = bright(compare.read_png(pictures[scene]), area)
            assert left > area[0] and right < area[2], '%s, %d%%: from %d to %d' % (scene, longer, left, right)
            assert not is_middle or abs(left + right - area[0] - area[2]) <= 10, '%s, %d%%: not in the middle, from %d to %d' % (scene, longer, left, right)
        log = show_cards(name, DISCS[name], longer, 1, '--second-screen')[1]
        assert 'does not fit' not in log, 'words are left out below'
    helps = []
    for longer in 0, MORE:
        card = OUT / ('cards-help-%s-%d.mcd' % (name, longer))
        own_card(resolution.CARD, card)
        shots = (OUT / ('cards-help-%s-%d' % (name, longer))).resolve()
        log = run(shots.name, DISCS[name], 'longerhelp.play,slot=%d,longer=%d,name=%s' % (resolution.FIELD, longer, shots), '--skip-intro', '--card1=%s' % card.resolve())
        assert 'does not fit' not in log
        helps.append([compare.read_png('%s-%d.png' % (shots, number)) for number in range(5)])
    for number, (short, long) in enumerate(zip(*helps)):
        other = {(x, y) for y, rows in enumerate(zip(short, long)) for x, (a, b) in enumerate(zip(*rows)) if a != b}
        x, y = zip(*other)
        assert min(x) >= 24 and max(x) < 272 and min(y) >= 192, 'the help of item %d leaves its line: from %d, %d to %d, %d' % (number, min(x), min(y), max(x), max(y))
    return '%d pictures%s' % (2 * len(lengths) * len(pictures) + 10, ', with the texts of the disc and %d%% longer ones' % MORE if len(lengths) > 1 else '')


CHECKS = [('data-' + name, data, (name,)) for name in NAMES.values()] + [('saves-' + name, saves, (name,)) for name in NAMES.values()]
CHECKS += [('states-' + name, states_, (name,)) for name in NAMES.values()] + [('patches-' + name, patches_, (name,)) for name in NAMES.values()]
CHECKS += [('maps-' + name, maps, (name,)) for name in NAMES.values()] + [('battles-' + name, battles_, (name,)) for name in NAMES.values()]
CHECKS += [('cards-' + name, cards_, (name,)) for name in NAMES.values()] + [('cards-usa', cards_usa, ())]
CHECKS += [('sum-' + name, sum_, (name,)) for name in NAMES.values()]


def main(names):
    OUT.mkdir(parents=True, exist_ok=True)
    shutil.rmtree(OUT / 'files', ignore_errors=True)
    if not DISCS:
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
