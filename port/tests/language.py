#!/usr/bin/env python3
"""language.py -- the texts of a European disc beside the American ones (port/sys/language.c) and --check-language; three minutes

    port/pk port/tests/language.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. It wants the English European disc, the only one that we have:

    LANGUAGE_DISC=FILE      its .bin (default: build/language/europe.bin, if that is there). It is only read

    english     every text of every table and map has its partner, by the order, and the counts are those that were counted by other means
    silent      the report has no text of either disc in it, and no path
    ask         a text is found by its table and number, by its address, and by its map and place
    made        maps made of that disc's (language_make.c) with every text another and longer, and texts and commands more and gone: the counts are those
                of what was done, and the right texts are pairs
    longer      a program whose tables lie elsewhere, as longer texts would push them
    letters     a letter that the texts have and the font only as a box is made from others, on a made disc and on the Spanish one (SPANISH_DISC=FILE)
    search      without FILE the disc is found by what it says itself, beside the American one and in the folder of the mods
    wrong       what is no European disc of the game, packed, cut off or damaged: said in words, and nothing else happens
    hostile     two thousand pairs of discs with damaged programs, maps and sizes, under the compiler's guards
    wasm        (image wildarms-wasm) the 64-bit program prints the same
    windows     (image wildarms-wine) so does the one for Windows

It prints counts only. What it makes has bytes of the game: it goes to build/port/language/ (never into git).
"""
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import music                                        # noqa: E402
import othermusic                                   # noqa: E402
import patches                                      # noqa: E402
from deck import PROGRAM                            # noqa: E402

OUT = Path('build/port/language')
OURS = Path('disc/Wild Arms (USA).bin')
EUROPE = Path(os.environ.get('LANGUAGE_DISC', 'build/language/europe.bin'))
SPAIN = Path(os.environ.get('SPANISH_DISC', 'build/language/spain.bin'))
BOOT, EXE, OVERLAY, MAPS = 'EXE\\SCES_003.21', 'EXE/WILDARMS.EXE', 'SYS/UT0.OVR', 'BIN/CDSTG.BIN'
ART = 'SYS/SY0.BIN'
MAP, MAP_DATA = 0x91000, 0x15000
HEAD, AT, TABLES = 0x800, 0x80011420, 0x10000       # of WILDARMS.EXE: before its first part, where that stands, and as far as it has texts
MOST = 0x18000                                      # that the port reads of the other disc's
SIZED = 0x80011ABC, 0x80011B00, 0x80011B4C, 0x80019A98, 0x80019AF2      # the tables without addresses
READERS = ['port/sys/accents.c', 'port/sys/lineup.c', 'port/sys/otherimage.c', 'port/sys/modfiles.c', 'port/sys/zipfile.c', 'port/sys/inflate.c']


def need():
    if not EUROPE.exists():
        raise LookupError('left out: no European disc (LANGUAGE_DISC)')


def check(disc, *options, program=(PROGRAM,), code=0):
    """the report on a disc, and whether it ended as it should"""
    done = subprocess.run(['timeout', '100', *program, '--check-language' + ('=%s' % disc if disc else ''), *options], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    text = done.stdout.decode('latin1').replace('\r', '')
    assert done.returncode == code, 'exit %d: %s' % (done.returncode, (text + done.stderr.decode('latin1'))[-600:])
    assert text.startswith('This report has only counts'), text[:300]
    return text


def built(name, *options):
    OUT.mkdir(parents=True, exist_ok=True)
    source = ['port/tests/language_%s.c' % name] + (['port/sys/language.c', 'port/sys/anydisc.c'] if name == 'test' else [])
    to = OUT / (name + ('-guarded' if options else ''))
    subprocess.run(['gcc', '-m32', '-std=gnu11', '-D_FILE_OFFSET_BITS=64', '-O2', '-Wall', '-fwrapv', '-ffunction-sections', '-Wl,--gc-sections', *options, '-o', to,
                    *source, *READERS], check=True)
    return to


def table(text):
    """{name: numbers} of the lines of the report that have a row of numbers"""
    rows = {}
    for line in text.splitlines():
        found = re.match(r'  (\S.*?) {2,}(\d+(?: +\d+){5,})(?:  |$)', line)
        if found:
            name = found[1] if found[1] not in rows else found[1] + ' of the maps'
            rows[name] = [int(n) for n in found[2].split()]
    return rows


def europe():
    return patches.Disc(EUROPE)


def raw_file(disc, name, data):
    """a file of a disc as raw sectors, those that are to be others with the right sums"""
    sector, size = disc.files[name]
    assert len(data) == size
    out = []
    for i in range((size + 2047) // 2048):
        at = (sector + i) * patches.RAW
        raw, new = disc.raw[at:at + patches.RAW], data[i * 2048:(i + 1) * 2048].ljust(2048, b'\0')
        if raw[24:24 + 2048] != new:
            raw = raw[:24] + new
            raw += patches.check_sum(raw[16:]) + bytes(patches.RAW - len(raw) - 4)
        out.append(raw)
    return out


def made_disc(name, boot=BOOT, **files):
    """a small disc with the three files that have texts; files: other bytes for some, and art for the one with the letters"""
    disc = europe()
    what = {EXE: files.get('exe'), OVERLAY: files.get('overlay'), MAPS: files.get('maps')}
    if files.get('art'):
        what[ART] = files['art']                    # the picture of the menus' letters: only who plays with the disc wants it
    path = OUT / (name + '.bin')
    othermusic.image(path, {one: raw_file(disc, one, data or disc.read(one)) for one, data in what.items()}, boot)
    # the lengths in the directory are those of whole sectors: right for all of them but the overlay, whose last one is filled with zeros
    return path


# ===== The real one =====

def english():
    need()
    text = check(EUROPE)
    rows = table(text)
    program, maps = rows['all'], rows['all of the maps']
    assert program[:3] == [1741] * 3, 'tables: %s' % program
    assert sum(rows[name][2] for name in rows if name in POINTERS) == 1650, 'the 32 tables of addresses have %d' % sum(rows[name][2] for name in rows if name in POINTERS)
    assert maps[:6] == [8693, 8693, 8693, 0, 0, 0], 'maps: %s' % maps
    assert 'NOT FOUND' not in text and 'no command\n' not in text and 'too different' not in text, 'something was not found'
    assert 'the English release, SCES-00321' in text and 'Nobody has had' not in text
    took = re.findall(r'took ([\d.]+) ms', text)
    return '%d texts of tables and %d of maps, all with a partner; %d and %d are the same; tables %s ms, maps %s ms' % (program[2], maps[2], program[3], maps[6], *took[:2])


# those of the program with an address for every text, for which reports/eu-port.md has a count of its own
POINTERS = {
    'menuCaptions', 'itemNames', 'itemHelp', 'armNames', 'armHelp', 'fastDrawNames', 'help of Fast Draws', 'spellNames from 64', 'spellHelp', 'autoBattleNames',
    'autoBattleHelp', 'skillNames', 'optionEntries', 'optionHelp', 'itemMenuEntries', 'labels of options', 'itemMenuHelp', 'equipTexts', 'noneTexts', 'toolNames', 'toolHelp',
    'placeNames', 'cardMessages', 'iconEditorTexts', 'windowEditorTexts', 'cardTexts', 'controllerTexts', 'btlMessages', 'monsterNames', 'btlCmdCaptions', 'enemySkillNames',
    'forceNames', 'forceHelp', 'guardianNames' }


def silent():
    need()
    text = check(EUROPE)
    source = ''.join(Path(name).read_text() for name in ('port/sys/languagecheck.c', 'port/sys/language.c'))       # "Battle" is in a name of ours
    words = set()
    for disc in patches.Disc(OURS), europe():
        data = disc.read(EXE, HEAD, TABLES) + disc.read(OVERLAY)
        for i in range(disc.files[MAPS][1] // MAP):
            data += disc.read(MAPS, i * MAP, MAP_DATA)
        words |= {word.decode('latin1').strip() for word in re.findall(rb'[ -~\xa0-\xff]{5,}', data) if re.search(rb'[A-Za-z]{3}', word)}
    found = [word for word in words if word in text and word not in source]
    assert not found, '%d texts of the discs are in it' % len(found)
    assert str(EUROPE) not in text and EUROPE.name not in text and OURS.name not in text and '/work' not in text, 'a path is in it'
    return 'none of %d texts of both discs is in its %d lines' % (len(words), text.count('\n'))


def ask():
    need()
    done = subprocess.run([built('test'), OURS, EUROPE, 'ask'], stdout=subprocess.PIPE)
    assert done.returncode == 0 and done.stdout.startswith(b'10434 '), done.stdout.decode()
    return done.stdout.decode().strip()


# ===== Made ones =====

def made():
    need()
    make, test, said, before = built('make'), built('test'), [], table(check(EUROPE))
    for seed in 1, 2, 3:
        maps = OUT / 'maps'
        lines = subprocess.run([make, EUROPE, maps, str(seed)], check=True, stdout=subprocess.PIPE).stdout.decode().splitlines()
        above, halves = map(int, re.fullmatch(r'above (\d+) halves (\d+)', lines.pop()).groups())
        done = {int(line.split()[0]): [int(n) for n in line.split()[1:]] for line in lines}
        assert len(done) > 80, 'only %d maps' % len(done)
        disc = made_disc('made', maps=maps.read_bytes())
        text = check(disc)
        rows = table(text)
        bad = []
        for number, (texts, others, paired, by_order, added, removed) in done.items():
            row = rows['%03d' % number]
            want = [texts, others, paired if by_order else 0, 0 if by_order else paired, texts - paired, others - paired]
            if row[:6] != want or is_other(before['%03d' % number], row, added, removed):
                bad.append('map %d: %s and %s, wanted %s and %s' % (number, row[:6], row[11:13], want, [added, removed]))
        assert not bad, '%d of %d maps: %s' % (len(bad), len(done), '; '.join(bad[:6]))
        found = subprocess.run([test, OURS, disc, 'made'], check=True, stdout=subprocess.PIPE).stdout.decode().splitlines()
        wrong = {int(line.split()[0]): int(line.split()[-1]) for line in found}
        wrong = {number: count for number, count in wrong.items() if number in done and count}
        letters = sum(int(n) for n in re.findall(r' [89A-F][0-9A-F]:(\d+)', text.partition('above 7F')[2].partition('Codes')[0]))
        half = int(re.search(r'(\d+) texts of the other disc end with a letter', text)[1])
        # A text that is gone beside one that is new, or beside others like it: there the wrong one may be taken. Then a few letters are others too.
        some = sum(wrong.values())
        assert some <= 10, '%d wrong pairs in maps %s' % (some, sorted(wrong))
        assert abs(letters - above) <= 40 * some and abs(half - halves) <= some, '%d letters above 7F, wanted %d; %d halves, wanted %d' % (letters, above, half, halves)
        said.append('%d maps: %d pairs, %d of them wrong' % (len(done), sum(one[2] for one in done.values()), some))
        maps.unlink()
        disc.unlink()
    return '; '.join(said)


def is_other(before, row, added, removed):
    """whether other commands are more and gone than those of what was done, and those that this disc has or lacks itself (in 11 maps)"""
    return not (0 <= row[11] - added <= before[11] and 0 <= row[12] - removed <= before[12])


def marks(data):
    return [at for at in range(0, len(data) - 3, 4) if struct.unpack_from('<I', data, at)[0] == AT + at]


def grown(old, ends):
    """the first part of the program with more in it: ends[mark] = [(place, text)...] puts the texts before that mark and their addresses at the places;
    everything behind moves. The same length as before, and how many bytes went in"""
    new, moved, changed = bytearray(), [], []
    for at in range(0, len(old), 4):
        for place, text in ends.get(at, ()):
            changed.append((place, len(new)))
            new += text + bytes(-len(text) % 4)
        moved.append(len(new))
        new += old[at:at + 4]
    for at in range(0, len(old), 4):
        word = struct.unpack_from('<I', old, at)[0]
        if AT <= word < AT + len(old) and moved[at // 4] + 4 <= len(old):
            struct.pack_into('<I', new, moved[at // 4], AT + moved[(word - AT) // 4] + word % 4)
    for place, to in changed:
        struct.pack_into('<I', new, moved[place // 4], AT + to)
    return bytes(new[:len(old)]), len(new) - len(old)


def places(old, all_marks, mark):
    """where the addresses behind a mark are"""
    ats = []
    while AT <= struct.unpack_from('<I', old, mark + 4 + len(ats) * 4)[0] < AT + TABLES and mark + 4 + len(ats) * 4 not in all_marks:
        ats.append(mark + 4 + len(ats) * 4)
    return ats


def longer():
    """behind tables of addresses comes room, with a longer text for one place of each; everything behind moves"""
    need()
    disc, american = europe(), patches.Disc(OURS).read(EXE, HEAD, TABLES)
    whole = bytearray(disc.read(EXE))
    old = bytes(whole[HEAD:HEAD + MOST])
    all_marks, dice = marks(old), random.Random(5)
    # the tables without addresses are found only while their neighbours before them are as they were
    sized = {max(at for at in all_marks if at <= old.index(american[one - AT:one - AT + 12])) for one in SIZED}
    ends = {}
    for i, at in enumerate(all_marks[:-1]):
        ats = places(old, all_marks, at)
        if len(ats) > 1 and at not in sized:
            place = dice.choice(ats)
            text = struct.unpack_from('<I', old, place)[0] - AT
            text = old[text:old.index(0, text + 4)]
            ends[all_marks[i + 1]] = [(place, text + b'x' * dice.randrange(5, 30) + b'\0')]
    more = max(ends)                                                # and much more, as if the whole were a fifth longer
    ends[more] = [(ends[more][0][0], bytes(0x3000))] + ends[more]
    whole[HEAD:HEAD + MOST], extra = grown(old, ends)
    path = made_disc('longer', exe=bytes(whole))
    text = check(path)
    path.unlink()
    row = table(text)['all']
    assert row[:3] == [1741] * 3 and 'NOT FOUND on the other disc' not in text.partition('Texts in the scripts')[0], str(row)
    assert 10 < row[4] <= len(ends) and 5 <= row[5] < 30, str(row)
    assert row[3] >= 1736 - row[4], 'others are no longer the same: %s' % row
    assert 'It has every letter' in text, 'the font was not found'
    return '%d bytes more in %d places: every table is found, %d texts are longer, by up to %d' % (extra, len(ends), row[4], row[5])


def letters():
    """names of the English disc with capitals that its font has only a box for"""
    need()
    whole = bytearray(europe().read(EXE))
    whole[HEAD:HEAD + 0xDC00], count = re.subn(rb'A(?=[a-z]{3})', b'\xB5', bytes(whole[HEAD:HEAD + 0xDC00]))
    path = made_disc('letters', exe=bytes(whole))
    said = re.search(r'which the port makes from others: B5:(\d+)\nIt has every other letter', check(path))
    assert said and int(said[1]) > 20 and count > 20, '%s of %d' % (said and said[1], count)
    ways = [(path, '%s used' % said[1])]
    if SPAIN.exists():
        text = check(SPAIN)
        found = re.search(r'which the port makes from others:((?: [0-9A-F]{2}:\d+)+)\nIt has every other letter', text)
        assert found and ' B5:76' in found[1], text.partition('The font')[2][:400]
        ways.append((SPAIN, 'the Spanish disc:%s' % found[1]))
    for disc, _ in ways:
        done = subprocess.run([built('test'), OURS, disc, 'letters'], stdout=subprocess.PIPE)
        assert done.returncode == 0 and done.stdout == b'21 letters made\n', done.stdout.decode()
    path.unlink()
    return '; '.join(what for _, what in ways) + ('' if SPAIN.exists() else '; no Spanish disc here')


# ===== Which disc =====

def search():
    need()
    folder = OUT / 'found'
    shutil.rmtree(folder, ignore_errors=True)
    for name, disc in (('both/one.bin', OURS), ('both/two.bin', EUROPE), ('mods/other.bin', EUROPE)):
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).symlink_to(disc.resolve())
    for options in ['--disc=%s' % (folder / 'both/one.bin')], ['--disc=%s' % OURS, '--mods=%s' % (folder / 'mods')]:
        assert 'the English release' in check(None, *options), options
    text = check(None, '--disc=%s' % OURS, code=1)
    assert 'No European disc of Wild Arms was found' in text, text
    return 'beside the American one, among the mods, and none'


def wrong():
    folder = OUT / 'wrong'
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    said = []

    def refused(disc, words):
        text = check(disc, code=1)
        assert 'This disc cannot be used for its language: ' in text and re.search(words, text), '%s, wanted: %s; %s' % (disc, words, text.partition('\n\n')[2])
        said.append(words)

    refused(OURS, 'it is the American disc')
    refused(folder / 'none.bin', '')
    refused(folder, '')
    for name, data in ('empty', b''), ('text', b'no disc\n' * 1000), ('zeros', bytes(2352 * 400)), ('noise', random.Random(1).randbytes(2352 * 400)):
        (folder / name).write_bytes(data)
        refused(folder / name, '')
    refused(othermusic.image(folder / 'other.bin', {}, 'SLUS_123.45'), r'it starts SLUS_123\.45, and that is none')
    small = othermusic.image(folder / 'small.bin', {}, BOOT)
    refused(small, 'EXE/WILDARMS.EXE is not on it')
    with zipfile.ZipFile(folder / 'packed.zip', 'w') as to:
        to.write(small, 'small.bin')
    refused(folder / 'packed.zip', 'unpack it first')
    if not EUROPE.exists():
        return '%d refused; the others left out: no European disc' % len(said)
    with open(EUROPE, 'rb') as file:
        (folder / 'cut.bin').write_bytes(file.read(150 << 20))
    refused(folder / 'cut.bin', 'not complete: 157 of 637')
    disc = made_disc('wrong/whole')
    data = bytearray(disc.read_bytes())
    for name, words in (EXE, 'WILDARMS.EXE is damaged: 1 of'), (MAPS, 'CDSTG.BIN is damaged: 1 of'), (OVERLAY, 'UT0.OVR is damaged: 1 of'):
        at = patches.Disc(disc).files[name][0] * patches.RAW + patches.RAW * 2 + 500
        data[at] ^= 1
        disc.write_bytes(data)
        data[at] ^= 1
        refused(disc, words)
    disc.write_bytes(data[:len(data) - (4 << 20)])              # its directory says more than there is
    refused(disc, 'damaged|cannot be read')
    disc.unlink()
    nothing = made_disc('wrong/nothing', exe=bytes(patches.Disc(EUROPE).files[EXE][1]))
    refused(nothing, "none of the game's tables of texts")
    shutil.rmtree(folder)
    return '%d discs refused' % len(said)


def hostile():
    need()
    test = built('test', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-g')

    def run(seed):
        done = subprocess.run([test, OURS, EUROPE, 'hostile', str(seed), '500'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        assert done.returncode == 0, 'seed %d: %s' % (seed, done.stdout.decode('latin1')[-1500:])
        return [float(n) for n in re.findall(r'[\d.]+', done.stdout.decode())]
    lines = list(music.POOL.map(run, range(1, 5)))
    assert max(line[4] for line in lines) < 20, 'one took %.1f s' % max(line[4] for line in lines)
    return '%d damaged pairs, %d of them opened, %d texts, %d with a partner; at most %.1f s each' % (*(sum(line[k] for line in lines) for k in range(4)),
                                                                                                          max(line[4] for line in lines))


# ===== The other programs =====

def the_same(*program):
    need()
    ours, theirs = (re.sub(r'took .*ms', '', check(EUROPE, program=one)) for one in ((PROGRAM,), program))
    assert ours == theirs, [pair for pair in zip(ours.splitlines(), theirs.splitlines()) if pair[0] != pair[1]][:3]
    return 'the same %d lines; maps %s ms' % (ours.count('\n'), re.search(r'maps took ([\d.]+)', check(EUROPE, program=program))[1])


def wasm():
    if not Path(music.WASM).exists():
        raise LookupError('left out: no %s' % music.WASM)
    return the_same(music.WASM)


def windows():
    if not shutil.which('wine') or not Path(music.WINDOWS).exists():
        raise LookupError('left out: it needs the image wildarms-wine and the program for Windows')
    os.environ.update(WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=', WINEPREFIX='/tmp/wine')
    subprocess.run(['wineboot', '-i'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return the_same('wine', music.WINDOWS)


CHECKS = (english, silent, ask, made, longer, letters, search, wrong, hostile, wasm, windows)


def main(names):
    OUT.mkdir(parents=True, exist_ok=True)
    failed = done = left = 0
    for one in CHECKS:
        name = one.__name__.rstrip('_')
        if names and not any(name.startswith(start) for start in names):
            continue
        done += 1
        try:
            print('%-9sok: %s' % (name, one()), flush=True)
        except LookupError as why:
            left += 1
            print('%-9s%s' % (name, why), flush=True)
        except AssertionError as error:
            failed += 1
            print('%-9sFAILS: %s' % (name, error), flush=True)
    print('\n%d of %d ok%s' % (done - failed - left, done, ', %d left out' % left if left else ''))
    return failed != 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
