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
    states      save states from the middle of a text and from a menu, kept and taken with the turned disc and without, in all four ways; nothing of the disc is in them
    course      a map, a conversation, the menus, a battle and a save by the same player with the English disc, the one with accents and none: party, goods and card are the same
    mod         a mod's words with the turned disc: sheet-mod.png, to look at
    gone        the disc is chosen in the menu, disappears, and is there again: sheet-gone.png
    before      BEFORE=FILE, a program from before all this: without the setting its memory, pictures and card, to the byte
    wasm        some of it with the 64-bit program for Linux; and
    windows     with the one for Windows, in the image wildarms-wine
    below       the second screen's pages with the disc with accents: sheet-below.png, to look at
    look        pictures of the scenes with each disc: sheet-look-NAME.png, to look at. SCENES="inn tools" picks some
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import traceback
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import compare                                      # noqa: E402
import lower                                        # noqa: E402
import language                                     # noqa: E402
import mods                                         # noqa: E402
import music                                        # noqa: E402
import patches                                      # noqa: E402
import settings                                     # noqa: E402
import shoppages                                    # noqa: E402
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
    equip=menu(2, 'cross', 'cross'), auto=menu(3, 'cross'), status=menu(4, 'cross', 'cross'), options=menu(7, 'down', 'down', 'cross', 'down'),
    tools='wait 60\npress start\nwait 60\nshot $name-0.png\npress down\nwait 30\nshot $name-1.png\npress right\nwait 6\npress down\nwait 30\nshot $name-2.png\n',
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


def menus(program=(PROGRAM,), more=''):
    scenes = 'items', 'skills', 'equip', 'status', 'auto', 'options', 'tools', 'fight', 'use'
    list(words.POOL.map(lambda job: shown('menus%s-%s-%s' % (more, *job), (names() if job[1] == 'ours' else '') + SCENES[job[0]], job[1], program), [(name, which) for name in scenes for which in ('turned', 'ours')]))
    count = 0
    for name in scenes:
        for one in OUT.glob('menus%s-%s-turned-*.png' % (more, name)):
            words.same(one, OUT / one.name.replace('turned', 'ours'))
            count += 1
    return '%d pictures of the main menu and of battles to the dot' % count


# ===== States, saves, and nothing of the other disc in the game's memory =====

HERS = b' wolf', b'z\x94lf'                          # what only the made discs say
FIELDS = 'field', 'talk', 'menus', 'battle', 'save'
KEPT = 0, 14, 26, 38, 50, 75, 120                   # frames after a talk has begun; 0: in the list of the items instead


def clean(name):
    memory = (OUT / (name + '.ram')).read_bytes()[:0x200000]
    assert not any(word in memory for word in HERS), name + ': a text of the other disc is in the memory'
    return memory


def a_text(which):
    """the script that says a long text of the map on several pages"""
    ours, theirs = (list(TEXT.finditer(disc.read(language.MAPS, MAP, MAP_SIZE))) for disc in (patches.Disc(language.OURS), patches.Disc(OUT / which / 'europe.bin')))
    k = max(range(len(ours)), key=lambda k: b'wolf' in theirs[k].group(1) and theirs[k].group(1).count(words.WAIT) == 2 and len(theirs[k].group(1)))
    return SHOP_TOWN + words.pokes(words.SCRIPT, b'\x03\0\x09' + struct.pack('<H', MAP_AT + ours[k].start() & 0xFFFF)) + 'script 0x%08x\n' % words.SCRIPT


def states(program=(PROGRAM,), more=''):
    frames = KEPT if not more else KEPT[::3]
    kept, text = {}, a_text('turned')
    rest = ''.join('wait 300\nshot $name-%d.png\npress cross\n' % page for page in range(3))
    page = menu(0).replace('shot $name-1.png\n', '')

    def keep(job):
        which, frame = job
        title = 'keep%s-%s-%d' % (more, which, frame)
        kept[job] = words.fresh(title)
        shown(title, (text + 'wait %d\n' % frame if frame else page) + mods.STATES + 'press cross\nwait 4\n', which, program, '--states=%s' % kept[job])

    def take(job):
        which, frame, now = job
        title = 'take%s-%s-%d-%s' % (more, which, frame, now)
        shown(title, SHOP_TOWN + mods.TAKE + 'dump $name.ram\n' + (rest if frame else 'wait 60\nshot $name-1.png\n'), now, program, '--states=%s' % shutil.copytree(kept[which, frame], words.fresh(title), dirs_exist_ok=True))

    ways = 'turned', 'plain'
    list(words.POOL.map(lambda which: shown('straight%s-%s' % (more, which), text + rest, which, program), ways))
    list(words.POOL.map(lambda which: shown('straight%s-list-%s' % (more, which), page + 'wait 60\nshot $name-1.png\n', which, program), ways))
    list(words.POOL.map(keep, [(which, frame) for which in ways for frame in frames]))
    takes = [(which, frame, now) for which in ways for frame in frames for now in ways]
    list(words.POOL.map(take, takes))
    for which, frame, now in takes:
        name = 'take%s-%s-%d-%s' % (more, which, frame, now)
        for page in (1,) if not frame else (0, 1, 2) if which == now else (1, 2):       # the page that was half there has some of both
            one, other = box_of('%s-%s' % (name, page)), box_of('straight%s-%s%s-%s' % (more, '' if frame else 'list-', now, page))
            assert sum(map(sum, one)) > 200 and one == other, '%s-%s.png is not as without a state' % (name, page)
        if now == 'plain':
            clean(name)
    compare.sheet(OUT / ('sheet-states%s.png' % more), 4, *(OUT / ('take%s-%s-%d-%s-%d.png' % (more, *job, page)) for job in takes if job[0] != job[2] and job[1] for page in (0, 1)))
    return '%d states taken up, with the language and without: the same pages and menus, and none of its texts in one' % len(takes)


def box_of(name):
    """the letters in the upper box, or in a list"""
    return [[min(dot) > 144 for dot in row[30:290]] for row in compare.read_png(OUT / (name + '.png'))[30:90]]


def course():
    """monkeys on a map, talks, menus, a battle and a save, with the English disc, the made one and without"""
    def one(job):
        scene, which = job
        slot = 1 if scene == 'save' else 12
        title = 'course-%s-%s' % job
        play = 'let scene = %d\nlet seed = 1\nlet every = 0\nlet slot = %d\ninclude port/tests/settings/same.play\n' % (settings.SCENES.index(scene), slot)
        copy = OUT / (title + '-card.mcd')
        music.own_card(settings.CARD, copy)
        done = subprocess.run(['timeout', '100', PROGRAM, '--headless', '--fast', '--skip-intro', '--card1=%s' % copy, '--card2=none', '--log=sys', *WITH[which],
                               '--settings=%s' % (words.fresh(title + '-keeps') / 'settings.txt'), '--play=%s,name=%s' % (written(title, play), OUT / title)],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        assert done.returncode == 0, '%s: exit %d, %s' % (title, done.returncode, done.stdout.decode('latin1')[-300:])
        return (OUT / (title + '.ram')).read_bytes()[:0x200000], copy.read_bytes(), (OUT / (title + '.png')).read_bytes()

    jobs = [(scene, which) for scene in FIELDS for which in ('plain', 'english', 'turned')]
    found = dict(zip(jobs, words.POOL.map(one, jobs)))
    said = []
    for scene in FIELDS:
        plain = found[scene, 'plain']
        for which in 'english', 'turned':
            clean('course-%s-%s' % (scene, which))
            differ = sum(a != b for a, b in zip(plain[0], found[scene, which][0]))
            said.append('%s %s %d' % (scene, which, differ))
            other = {k // 4 for k, (a, b) in enumerate(zip(plain[1], found[scene, which][1])) if a != b}
            assert len(other) <= (which == 'turned'), '%s, %s: another memory card, at %s' % (scene, which, other)      # the time that was played, after a longer text
            assert goods(plain[0]) == goods(found[scene, which][0]), '%s, %s: the party has other things' % (scene, which)
    return 'the same party, goods and memory card at the end; bytes of the memory that are others: ' + ', '.join(said)


def goods(memory):
    at = 0x133DD8
    return memory[at + 8:at + 0x420], memory[0x11ABC:0x11B00]


def written(title, play):
    path = OUT / (title + '.play')
    path.write_text(play)
    return path


# ===== With other things, and without =====

def mod():
    """a mod's words go into the other disc's texts; and where they are not in there, the American text is shown with them"""
    folder = words.mod('hers', ('Hiel', 'Rapid'), ('Jeck', 'Bob'))
    ours = words.mod('mine', ('Heal', 'Rapid'))
    more = {'hers': '--mods=%s' % folder, 'mine': '--mods=%s' % ours}
    both = OUT / 'both-mods'
    shutil.rmtree(both, ignore_errors=True)
    for name in more:
        shutil.copytree(OUT / (name + '-mods/words'), both / name)
    (both / 'europe.bin').symlink_to((OUT / 'turned/europe.bin').resolve())
    for name in more:
        for scene in 'items', 'buy':
            title = 'mod-%s-%s' % (name, scene)
            keeps = words.fresh(title + '-keeps') / 'settings.txt'
            music.run('../translation/' + title, SCENES[scene], '--settings=%s' % keeps, '--mods=%s' % both, '--mod=' + name, ENGLISH, save=('SCEVMC0-SCUS94608', 0),
                      begin='' if SCENES[scene].startswith(SHOP_TOWN) else music.BEGIN)
    compare.sheet(OUT / 'sheet-mod.png', 4, *(OUT / ('mod-%s-%s-%d.png' % (name, scene, k)) for name in more for scene in ('items', 'buy') for k in (0, 1)))
    return 'look at sheet-mod.png: Rapid Birry, and Rapid Berry between the turned names'


def gone():
    """the disc is there, is chosen in the menu, disappears, and is there again; the line in the settings file stays"""
    folder = words.fresh('gone')
    file, disc = folder / 'settings.txt', folder / 'europe.bin'
    disc.symlink_to((OUT / 'turned/europe.bin').resolve())

    def one(title, script):
        return music.run('../translation/' + title, script, '--settings=%s' % file, '--mods=%s' % folder)[0]

    row = settings.line_of('language')
    log = one('gone-chosen', 'wait 30\npress l3+r3\nwait 8\n' + 'press down\n' * row + 'press right\nwait 4\nshot $name-0.png\npress circle\nwait 8\npress circle\nwait 20\n' + menu(0).replace(
        '$name-', '$name-m'))
    assert re.search(r'^language = english ', file.read_text(), re.M) and 'the texts are those of the English release' in log, file.read_text()
    now = file.read_text()
    disc.unlink()
    log = one('gone-gone', 'wait 30\npress l3+r3\nwait 8\n' + 'press down\n' * row + 'shot $name-0.png\npress circle\nwait 8\npress circle\nwait 20\n' + menu(0).replace('$name-', '$name-m'))
    assert 'is not there any more' in log and file.read_text() == now, log[-500:]
    disc.symlink_to((OUT / 'turned/europe.bin').resolve())
    one('gone-back', 'wait 30\n' + 'wait 8\nwait 20\n' + menu(0).replace('$name-', '$name-m'))
    disc.unlink()
    shown('gone-plain', menu(0), 'plain')
    pictures = {name: box_of('gone-%s-m1' % name) for name in ('chosen', 'gone', 'back')}
    assert pictures['chosen'] == pictures['back'] != pictures['gone'], 'the list of items is not in the language that there is'
    compare.sheet(OUT / 'sheet-gone.png', 3, *(OUT / ('gone-%s.png' % one) for one in ('chosen-0', 'gone-0', 'gone-m1', 'chosen-m1', 'back-m1')))
    return 'chosen in the menu it shows at once and is kept; without the disc the texts are American and the line stays; sheet-gone.png'


def apart(a, b):
    """places of two memories that differ, but for the addresses of the program's own functions, which are elsewhere in each program (32 bits only)"""
    def isOwn(at):
        return all(0x400000 <= struct.unpack_from('<I', one, at)[0] < 0x800000 for one in (a, b))

    return [hex(k) for k in range(len(a)) if a[k] != b[k] and not any(isOwn(k - n) for n in range(3) if k >= n)]


def before():
    """BEFORE=PROGRAM, one from before the port had languages: without the setting the whole memory, the pictures and the card are the same, with a second disc and without"""
    old = os.environ.get('BEFORE', 'build/before/wildarms')
    if not Path(old).exists():
        return 'left out: no BEFORE'
    count = 0
    for scene in FIELDS:
        def one(job):
            name, program, options = job
            title = 'before-%s-%s' % (scene, name)
            copy = OUT / (title + '-card.mcd')
            music.own_card(settings.CARD, copy)
            play = 'let scene = %d\nlet seed = 2\nlet every = 0\nlet slot = %d\ninclude port/tests/settings/same.play\n' % (settings.SCENES.index(scene), 1 if scene == 'save' else 12)
            subprocess.run(['timeout', '100', program, '--headless', '--fast', '--skip-intro', '--card1=%s' % copy, '--card2=none', *options,
                            '--settings=%s' % (words.fresh(title + '-keeps') / 'settings.txt'), '--play=%s,name=%s' % (written(title, play), OUT / title)],
                           check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            memory = (OUT / (title + '.ram')).read_bytes()
            return [memory, *((OUT / (title + end)).read_bytes() for end in ('.png', '-card.mcd'))]

        first, *others = words.POOL.map(one, (('old', old, ()), ('new', PROGRAM, ()), ('disc', PROGRAM, WITH['english'][:1])))
        for other in others:
            assert first[1:] == other[1:] and len(first[0]) == len(other[0]), 'another picture or card: ' + scene
            assert not apart(first[0], other[0]), '%s: %s' % (scene, apart(first[0], other[0])[:9])
            count += 1
    return '%d runs: memory, picture and card to the byte as with the program from before' % count


def windows():
    if not shutil.which('wine') or not Path(words.WINDOWS).exists():
        return 'left out: it needs the image wildarms-wine and the program for Windows'
    os.environ.update(WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=', WINEPREFIX='/tmp/wine')
    subprocess.run(['wineboot', '-i'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return '; '.join((talk(('wine', words.WINDOWS), 6, '-windows'), states(('wine', words.WINDOWS), '-windows')))


def wasm():
    if not Path(words.WASM).exists():
        return 'left out: no %s' % words.WASM
    return '; '.join((talk((words.WASM,), 12, '-wasm'), menus((words.WASM,), '-wasm'), states((words.WASM,), '-wasm')))


def below():
    """pictures only: the pages of the second screen with the made disc"""
    lower.OUT = OUT
    jobs = [('below-' + play, 'port/tests/shoppages/%s.play' % play) for play in ('buy', 'inn', 'smith', 'guild')] + [('below-lists', 'port/tests/lower/lists.play'), ('below-battle', 'port/tests/lower/battle.play')]
    more = dict(fingers=0, analyzed=1, **shoppages.SCRIPTS, **lower.FOUR)
    list(words.POOL.map(lambda job: lower.run(*job, '--second=640x480', '--second-screen', *WITH['foreign'], keep=True, **more), jobs))
    shots = sorted(OUT.glob('below-*-lower.png'))
    compare.sheet(OUT / 'sheet-below.png', 5, *shots[::len(shots) // 30 + 1])
    return '%d pictures: sheet-below.png' % len(shots)


def look():
    """pictures only, for eyes: every scene with the made disc, the English one and without"""
    wanted = os.environ.get('SCENES', ' '.join(SCENES)).split()
    jobs = [(name, which) for name in wanted for which in SEEN]
    list(words.POOL.map(lambda job: shown('look-%s-%s' % job, SCENES[job[0]], job[1]), jobs))
    for name in wanted:
        shots = sorted((path.name for path in OUT.glob('look-%s-plain-*.png' % name)), key=lambda one: (len(one), one))
        compare.sheet(OUT / ('sheet-look-%s.png' % name), len(shots), *(OUT / one.replace('plain', which) for which in SEEN for one in shots))
    return '%d scenes: sheet-look-NAME.png' % len(wanted)


CHECKS = foreign, talk, menus, states, course, mod, gone, before, wasm, windows, below, look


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
            print('%-9sFAILS: %s' % (one.__name__, str(error) or repr(error)), flush=True)
            if os.environ.get('DEBUG'):
                traceback.print_exc()
    return failed != 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
