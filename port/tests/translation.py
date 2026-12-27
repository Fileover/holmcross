#!/usr/bin/env python3
"""translation.py -- the game with the texts of a European disc (port/sys/translation.c, port/game/words.c); some minutes with JOBS=5

    port/pk port/tests/translation.py [NAME...]          (the image wildarms-test)

NAME picks checks by the start of their names; without one, all of them. It wants the English European disc, the only one that we have:

    LANGUAGE_DISC=FILE      its .bin (default: build/language/europe.bin, if that is there). It is only read

Most is done with one made of that disc, on which every text has accents, so letters above 7F, and most are longer: it can be told from both at a glance.

    foreign     makes that disc, and a second one, "turned": there each vowel is another one of ours. The American program with the same turned vowels in its tables
                shows what has to be seen, to the dot
    talk        texts of the maps from the turned disc, on all their pages, as when a script of ours says them; a quarter of their lines is longer than here
    menus       pages of the main menu and a battle with its messages, from the turned disc, as in the turned American program
"""
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import compare                                      # noqa: E402
import language                                     # noqa: E402
import mods                                         # noqa: E402
import music                                        # noqa: E402
import patches                                      # noqa: E402
import words                                        # noqa: E402
from deck import PROGRAM                            # noqa: E402

OUT = Path('build/port/translation')
words.OUT = OUT
ACCENTS = bytes.maketrans(b'aeiouAEOU', bytes((0x85, 0x82, 0xA1, 0x93, 0x81, 0x8E, 0x90, 0x99, 0x9A)))
TURNED = bytes.maketrans(b'aeiouAEOU', b'eiouaEOUA')
HEAD, AT, TABLES = language.HEAD, language.AT, language.TABLES


# ===== The discs =====

def with_letters(old, letters):
    """the first part of a program with other letters in the texts of its tables; and the marks before tables without addresses"""
    american = patches.Disc(language.OURS).read(language.EXE, HEAD, TABLES)
    marks = language.marks(old)
    new, sized = bytearray(old), []

    def change(at, lead=1):
        stop = old.index(0, at + lead)
        new[at + lead:stop] = old[at + lead:stop].translate(letters)

    for one in language.SIZED:                      # these have no addresses
        at = old.index(american[one - AT:one - AT + 12])
        sized.append(max(mark for mark in marks if mark <= at))
        for text in re.finditer(rb'[ -~]+', old[at:min(mark for mark in marks if mark > at)]):
            change(at + text.start(), 0)
    for mark in marks[:-1]:
        places = language.places(old, marks, mark)
        for place in places if len(places) > 1 else ():             # what stands first may be a colour, in two short tables numbers
            change(struct.unpack_from('<I', old, place)[0] - AT, 1 if len(places) > 10 else 3)
    return bytes(new), sized


def longer_exe(disc):
    """the European program with accents in the texts of its tables, the first forty of each table longer too, and a fifth name much too long"""
    whole = bytearray(disc.read(language.EXE))
    old = bytes(whole[HEAD:HEAD + language.MOST])
    marks, ends = language.marks(old), {}
    new, sized = with_letters(old, ACCENTS)
    for mark, behind in zip(marks, marks[1:]):
        places = language.places(old, marks, mark)
        texts = [struct.unpack_from('<I', old, place)[0] - AT for place in places]
        sizes = [old.index(0, text + 1) - text for text in texts]
        for i, (place, text, size) in enumerate(zip(places, texts, sizes)):
            more = 14 if i == 4 else min(max(sizes) - size, 6)
            if len(places) > 1 and mark not in sized and i < 40 and more > 0 and size > 1:
                ends.setdefault(behind, []).append((place, new[text:text + size] + b' z\x94lf\x82 \x94\x82lf z\x94lf'[:more] + b'\0'))
    whole[HEAD:HEAD + language.MOST], extra = language.grown(new, ends)
    assert extra < 0x7000, extra
    return bytes(whole)


def made(name, how, exe):
    disc = language.europe()
    folder, maps = OUT / name, OUT / 'maps'
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run([language.built('make'), language.EUROPE, maps, '1', how], check=True, stdout=subprocess.PIPE)
    path = language.made_disc(name, exe=exe, maps=maps.read_bytes(), art=disc.read('SYS/SY0.BIN'))
    maps.unlink()
    shutil.move(path, folder / 'europe.bin')
    rows = language.table(language.check(folder / 'europe.bin'))
    assert rows['all'][:3] == [1741] * 3 and rows['all of the maps'][:3] == [8693] * 3, '%s, %s' % (rows['all'], rows['all of the maps'])
    return rows


def foreign():
    """makes both, and says what the port finds on them"""
    language.need()
    disc = language.europe()
    rows = made('foreign', 'words', longer_exe(disc))
    exe = bytearray(disc.read(language.EXE))
    exe[HEAD:HEAD + language.MOST] = with_letters(bytes(exe[HEAD:HEAD + language.MOST]), TURNED)[0]
    made('turned', 'turned', bytes(exe))
    # the American program that says the same as the second, as a mod
    ours = patches.Disc(language.OURS).read(language.EXE, HEAD, TABLES)
    font, other = 0x8001F110 - AT, None
    for at in range(0, language.MOST, 4):           # the same letters, a dot lower on that disc
        if exe[HEAD + at + 1:HEAD + at + 0x3F0:16] == ours[font:font + 0x3EF:16] and any(ours[font:font + 0x3EF]):
            other = exe[HEAD + at:HEAD + at + 96 * 16]
            break
    folder = words.fresh('ours')
    (folder / 'turned').mkdir()
    (folder / 'turned/WILDARMS.EXE.ips').write_bytes(patches.ips(sorted(changes(ours, with_letters(ours[:font], TURNED)[0]) + [(HEAD + font, bytes(other))])))
    return '%d texts of tables, %d of them longer, and %d of maps, %d of them longer' % (rows['all'][2], rows['all'][4], rows['all of the maps'][2], rows['all of the maps'][4])


def changes(old, new):
    """[(place in the file, bytes)] where a program is another one"""
    return [(HEAD + at.start(), new[at.start():at.end()]) for at in re.finditer(rb'\x01+', bytes(a != b for a, b in zip(old, new)))]


# ===== What it shows =====

FOREIGN = OUT / 'foreign'
ENGLISH = '--language=english'
WITH = {'plain': (), 'turned': ('--mods=%s' % (OUT / 'turned'), ENGLISH), 'ours': ('--mods=%s' % (OUT / 'ours'), '--mod=turned'),
        'english': ('--mods=%s' % language.EUROPE.parent, '--language=english'), 'foreign': ('--mods=%s' % FOREIGN, '--language=english')}
SEEN = 'plain', 'english', 'foreign'
SHOP_TOWN = 'include port/tests/shoppages/town.play\n'
MENU = 'wait 60\npress triangle\nuntil running & 4\nwait 40\nshot $name-0.png\n'


def menu(entry, *keys):
    """a picture of a page of the main menu, and one behind each key"""
    script = MENU + 'press down\nwait 6\n' * entry
    for k, key in enumerate(('cross', *keys)):
        script += ''.join('press %s\nwait 6\n' % one for one in key.split()) + 'wait 40\nshot $name-%d.png\n' % (k + 1)
    return script


def shop(at, *keys, talk=True):
    script = SHOP_TOWN + 'script 0x%08x\n' % at + ('mash cross 30 until screens != 0 max 900\nwait 60\nshot $name-0.png\n' if talk else 'wait 120\nshot $name-0.png\n')
    for k, key in enumerate(keys):
        script += ''.join('press %s\nwait 6\n' % one for one in key.split()) + 'wait 90\nshot $name-%d.png\n' % (k + 1)
    return script


SCENES = dict(
    items=menu(0, 'cross', 'cross', 'circle circle right cross'), skills=menu(1, 'cross', 'circle right cross', 'cross', 'circle right cross', 'cross'),
    equip=menu(2, 'cross', 'cross'), auto=menu(3, 'cross'), status=menu(4, 'cross', 'cross'), tools=menu(5, 'cross', 'cross'),
    options=menu(6, 'down', 'down', 'cross', 'down'),
    fight=words.FIGHT, use=words.USE,
    buy=shop(0x80154EA0, 'cross', 'down down cross', 'cross'), gear=shop(0x80154EAF, 'cross', 'down down cross', 'cross', talk=False),
    guild=shop(0x80154E91, 'cross', 'down cross', 'down right right'), smith=shop(0x8015700D, 'down cross', 'cross'), inn=shop(0x80154EBF, 'cross', talk=False),
)


def shown(title, scene, which, program=(PROGRAM,), *options):
    for old in OUT.glob('%s-*.png' % title):
        old.unlink()
    keeps = words.fresh(title + '-keeps') / 'settings.txt'
    return music.run('../translation/' + title, scene, '--settings=%s' % keeps, *WITH[which], *options, program=program, save=('SCEVMC0-SCUS94608', 0),
                     begin='' if scene.startswith(SHOP_TOWN) else music.BEGIN)[0]


def names():
    """lines that give the characters their turned names, for the American program: a save brings the ones that it has"""
    return words.pokes(0x80011ABC, patches.Disc(language.OURS).read(language.EXE, HEAD + 0x80011ABC - AT, 4 * 17).translate(TURNED))


TEXT = re.compile(rb'\x06([\x05\x0c\x0f\x10\r -~]{8,}?)\0')
MAP = 4 * 0x91000                                   # of shoppages/town.play, and where it stands
MAP_AT, MAP_SIZE = 0x8014F000, 0x15000


def talk(program=(PROGRAM,), count=30, more=''):
    ours, theirs = (list(TEXT.finditer(disc.read(language.MAPS, MAP, MAP_SIZE))) for disc in (patches.Disc(language.OURS), patches.Disc(OUT / 'turned/europe.bin')))
    assert len(ours) == len(theirs) > 100, '%d texts and %d' % (len(ours), len(theirs))
    led = [k for k in range(len(ours)) if ours[k].group(1) != theirs[k].group(1)]          # no script leads to the others
    longest = sorted(led, key=lambda k: -len(theirs[k].group(1)))[:count // 3]
    picked = sorted({*longest, *led[::len(led) * 3 // (2 * count)]})
    pages = {}

    def one(job):
        which, k = job
        at, text = MAP_AT + ours[k].start(), theirs[k].group(1)
        said = words.pokes(words.SCRIPT, b'\x03\0\x09' + struct.pack('<H', at & 0xFFFF)) + 'script 0x%08x\n' % words.SCRIPT if which == 'turned' else words.says(text)
        script = SHOP_TOWN + (names() if which == 'ours' else '') + said
        pages[k] = text.count(words.WAIT) + 1
        for page in range(pages[k]):
            script += 'wait 300\nshot $name-%d.png\npress cross\n' % page
        shown('talk%s-%s-%d' % (more, which, k), script, which, program)

    list(words.POOL.map(one, [(which, k) for which in ('ours', 'turned') for k in picked]))
    for k in picked:
        for page in range(pages[k]):
            words.same(OUT / ('talk%s-turned-%d-%d.png' % (more, k, page)), OUT / ('talk%s-ours-%d-%d.png' % (more, k, page)))
    compare.sheet(OUT / ('sheet-talk%s.png' % more), 6, *(OUT / ('talk%s-turned-%d-0.png' % (more, k)) for k in picked))
    longer = sum(len(theirs[k].group(1)) > len(ours[k].group(1)) for k in picked)
    return '%d texts of a map on %d pages to the dot, %d of them longer than ours: sheet-talk%s.png' % (len(picked), sum(pages.values()), longer, more)


def menus():
    scenes = 'items', 'skills', 'equip', 'status', 'auto', 'options', 'tools', 'fight', 'use'
    list(words.POOL.map(lambda job: shown('menus-%s-%s' % job, (names() if job[1] == 'ours' else '') + SCENES[job[0]], job[1]), [(name, which) for name in scenes for which in ('turned', 'ours')]))
    count = 0
    for name in scenes:
        for one in OUT.glob('menus-%s-turned-*.png' % name):
            words.same(one, OUT / one.name.replace('turned', 'ours'))
            count += 1
    return '%d pictures of the main menu and of battles to the dot' % count


def look():
    """pictures only, for eyes: every scene with the made disc, the English one and without"""
    wanted = os.environ.get('SCENES', ' '.join(SCENES)).split()
    jobs = [(name, which) for name in wanted for which in SEEN]
    list(words.POOL.map(lambda job: shown('look-%s-%s' % job, SCENES[job[0]], job[1]), jobs))
    for name in wanted:
        shots = sorted((path.name for path in OUT.glob('look-%s-plain-*.png' % name)), key=lambda one: (len(one), one))
        compare.sheet(OUT / ('sheet-look-%s.png' % name), len(shots), *(OUT / one.replace('plain', which) for which in SEEN for one in shots))
    return '%d scenes: sheet-look-NAME.png' % len(wanted)


CHECKS = foreign, talk, menus, look


def main(names):
    OUT.mkdir(parents=True, exist_ok=True)
    mods.disc = patches.Disc()
    failed = 0
    for one in CHECKS:
        if names and not any(one.__name__.startswith(name) for name in names):
            continue
        try:
            print('%-9sok: %s' % (one.__name__, one()), flush=True)
        except LookupError as why:
            print('%-9s%s' % (one.__name__, why), flush=True)
        except Exception as error:                  # noqa: BLE001
            failed += 1
            print('%-9sFAILS: %s' % (one.__name__, error or repr(error)), flush=True)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
