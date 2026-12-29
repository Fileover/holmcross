#!/usr/bin/env python3
"""ownwords.py -- the port's own words in French, German, Italian and Spanish (port/words/, port/sys/portwords.c); ten minutes with JOBS=8

    port/pk port/tests/ownwords.py [NAME...]          (the image wildarms-test; "files" needs nothing but Python)

NAME picks checks by the start of their names; without one, all of them. The European discs are optional: build/language/france.bin, germany.bin, italy.bin and spain.bin.
Without one its language is shown by --own-language with the American disc, whose font has no accents.

    files       each word of the source is in each file and no other; same places, rooms and signs in the four; every text fits in its room; only letters that the font has;
                sentences that are put together fit too. port/words/README.md has the same letters
    tool        port/tools/words.c stops at a wrong sign, a letter that there is not, a word twice, and counts what is missing
    letters     every letter that a language uses is in the font of each European disc that is there
    filled      what is filled in, a message in a box of the system, and which language that is in
    pages       every row of the settings in each language, in 4:3 and wide: sheet-pages-NAME.png, to look at
    choice      with two discs: the setting "Language" turns the menu that is open, at once
    before      BEFORE=FILE, a program from before all this: the same pages with the American disc, to the dot

What it writes goes to build/port/ownwords/ (never into git).
"""
import os
import re
import subprocess
import sys
import traceback
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

OUT = Path('build/port/ownwords')
WORDS = Path('port/words')
FILES = {'french': 'fr', 'german': 'de', 'italian': 'it', 'spanish': 'es'}
DISCS = {'french': 'france', 'german': 'germany', 'italian': 'italy', 'spanish': 'spain'}
TOOL = Path('build/port/tools/modtool')
SYMBOL = 5                                          # letters that a button's picture takes at most (WORDS_SYMBOL_LETTERS)
POOL = ThreadPoolExecutor(int(os.environ.get('JOBS', 4)))

# These come from the system or from the table of the languages, not from a line that the marks are around
UNMARKED = ['English', 'No such file or directory', 'Permission denied', 'No space left on device', 'Read-only file system', 'Input/output error', 'Is a directory']


# ===== The words of the source =====

STRING = r'"(?:[^"\\\n]|\\.)*"'


def joined(source):
    """the text of C's strings, one behind the other"""
    text = ''.join(one[1:-1] for one in re.findall(STRING, source))
    text = re.sub(r'\\([0-7]{1,3})', lambda m: chr(int(m[1], 8)), text)
    return re.sub(r'\\(.)', lambda m: {'n': '\n'}.get(m[1], m[1]), text)


def wanted():
    """every English text that asks for a translation"""
    found = set(UNMARKED)
    for path in [path for folder in ('sys', 'game', 'wasm') for path in Path('port', folder).rglob('*.c')]:
        source = re.sub(r'(?m)^\s*//.*$', '', path.read_text())
        found |= {joined(one) for one in re.findall(r'\b(?:PortWord|PORT_WORD|PortWords_Of)\( ((?:%s\s*)+)\)' % STRING, source)}
    source = Path('port/sys/settings.c').read_text()                        # its tables have no marks
    found |= {joined(one) for one in re.findall(r'\{ %s, (%s), "--' % (STRING, STRING), source)}
    found |= {joined(one) for one in re.findall(r'\.(?:label|heading) = (%s)' % STRING, source)}
    pairs = re.findall(r'\.(?:help|only) = \{ ((?:%s\s*)+), ((?:%s\s*)*)' % (STRING, STRING), source)
    for name in 'setmenu', 'achievemenu':                                   # and what they say for a page, in two lines
        pairs += re.findall(r'(?:\{| =) ?\{? ?(%s), (%s) \}' % (STRING, STRING), Path('port/sys/%s.c' % name).read_text())
    return found | {' '.join(part for part in map(joined, pair) if part) for pair in pairs}


# ===== The files =====

def parts(name, whose=''):
    """a file's lines: (kind, text) each, with the number of the line; the head is left out. whose: "setup-" for those of Setup (setup_words.py)"""
    lines = (WORDS / (whose + name + '.txt')).read_text(encoding='utf8').split('\n')
    first = next(i for i, line in enumerate(lines) if line.startswith('== '))
    for number, line in enumerate(lines[first:], first + 1):
        kind = re.match(r'== |# |room |en: |%s:' % FILES[name], line)
        assert kind or not line, '%s%s.txt, line %d: what is that?' % (whose, name, number)
        if line:
            yield kind[0].strip(' :'), line[len(kind[0]):].strip(), number


def plain(text):
    return re.sub(r'\{(\d)\}', '\x11\\1', text.replace('\\n', '\n'))


def read(name, whose=''):
    """[(English, translation, room, number of the line)]"""
    found, room, english = [], '-', None
    for kind, text, number in parts(name, whose):
        if kind == 'room':
            room = text
        elif kind == 'en':
            english = plain(text)
        elif kind == FILES[name]:
            found.append((english, plain(text), room, number))
            room = '-'
    return found


def signs(text):
    return re.findall(r'%[^dsuxXc%]*[dsuxXc%]|#|\x11.', text)


def filled(text):
    """as long as it may be when it is filled in"""
    text = re.sub(r'%\.(\d+)s', lambda m: 'x' * min(int(m[1]), 12), text)
    for sign, by in ('%02d', '00'), ('%2d', '50'), ('%d', '12'), ('%u', '12'), ('%lld', '637163856'), ('%s', 'x' * 12), ('%%', '%'):
        text = text.replace(sign, by)
    return re.sub('\x11.', '', text)


def line_of(text, letters):
    """PortWords_LineOf"""
    if len(text) <= letters:
        return len(text)
    for length in range(letters, 0, -1):
        if text[length] == ' ' and text[length + 1:length + 2] not in ('?', '!', ':', ';', '»') and text[length - 1] != '«':
            return length
    return letters


def lines(text, letters):
    count = 0
    for paragraph in text.split('\n'):
        while True:
            length = line_of(paragraph, letters)
            if '#' in paragraph[:length]:
                length = line_of(paragraph, letters - SYMBOL + 1)
            count += 1
            paragraph = paragraph[length:].removeprefix(' ')
            if not paragraph:
                break
    return count


def fits(text, room):
    if room == '-':
        return True
    letters, _, most = room.partition(' x ')
    if not most:
        return max(map(len, filled(text).split('\n'))) <= int(letters)
    return lines(filled(text), int(letters)) <= int(most)


def font():
    """letter -> its code in the font, as port/tools/words.c has them"""
    return {letter: int(code, 16) for letter, code in re.findall(r'\{ "(.)", 0x(..) \}', Path('port/tools/words.c').read_text(encoding='utf8'))}


# The page of the save states puts two sentences together, in 18 letters by 4
PAGE = '18 x 4'
FILE_REASONS = ['It is from a newer port than this.', 'It is from an older port than this can read.', 'This file is damaged.', 'This state is damaged.', 'This file is not a save state.',
                'It belongs to the American disc.', 'It belongs to another disc.', 'It belongs to the %s disc %s.', 'Its mods had the files elsewhere.',
                'An older or newer port had the files elsewhere.']
NOW_REASONS = ['no game has begun', 'a memory card is in use', 'a memory card is being written', 'the game is in the middle of something', 'There is no folder for them.']
TOGETHER = [([None], FILE_REASONS, 'You can delete it.'), (['It cannot be loaded:'], FILE_REASONS + UNMARKED[1:], None), (['There can be no state now:'], NOW_REASONS, None),
            (['It cannot be saved:'], NOW_REASONS + UNMARKED[1:], None), (['It cannot be deleted:'], UNMARKED[1:], None)]
BAR = ['Speed (bar)', 'Encounters', 'States', 'Quick save', 'Quick load']


def files():
    want, all_letters, faults, missing = wanted(), font(), [], []
    shape = [(kind, text) for kind, text, _ in parts('french') if kind != 'fr']
    for name, short in FILES.items():
        found = read(name)
        other = [(kind, text) for kind, text, _ in parts(name) if kind != short]
        if other != shape:
            faults.append('%s.txt has other rooms, notes or English than french.txt: %s' % (name, next(pair for pair in zip(shape, other) if pair[0] != pair[1])[1][1]))
        have = [english for english, _, _, _ in found]
        faults += ['%s.txt has it twice: "%s"' % (name, english) for english in set(have) if have.count(english) > 1]
        faults += ['%s.txt lacks "%s"' % (name, english) for english in sorted(want - set(have))]
        faults += ['nothing in the port says what %s.txt has: "%s"' % (name, english) for english in sorted(set(have) - want)]
        missing += [english for english, text, _, _ in found if not text]
        for english, text, room, number in found:
            where = '%s.txt, line %d: ' % (name, number)
            if text and signs(text) != signs(english):
                faults.append(where + 'other signs than the English')
            if not fits(text, room):
                faults.append(where + '%d letters, too long for %s: "%s"' % (len(filled(text)), room, text))
            faults += [where + 'the font has no "%s"' % letter for letter in text if ord(letter) > 0x7E and letter not in all_letters]
            if re.search(r'  |^ | $', text) or text.count('«') != text.count('»') or re.search(r'\.\.\.\.|\?\?', text):
                faults.append(where + 'blanks or quotes: "%s"' % text)
        by = {english: text for english, text, _, _ in found}
        for firsts, reasons, last in TOGETHER:
            for reason in reasons:
                text = ' '.join(by[part] for part in (*firsts, reason, last) if part)
                text = text.replace('%s disc %s', 'x').replace('%s', 'xxxxxxxxxx', 1).replace('%s', 'SCES-01173')
                if not fits(text, PAGE):
                    faults.append('%s: together too long for %s: "%s"' % (name, PAGE, text))
    readme = (WORDS / 'README.md').read_text(encoding='utf8')
    listed = set(''.join(re.findall(r'`([^`]*ü[^`]*)`', readme)[-1:]).split())
    if listed != set(all_letters):
        faults.append('README.md and words.c have other letters: %s' % ' '.join(sorted(listed ^ set(all_letters))))
    assert not faults, '%d faults\n                ' % len(faults) + '\n                '.join(faults)
    return '%d texts in %d languages, all in their rooms; %d missing' % (len(want), len(FILES), len(missing))


# ===== The tool =====

def tool():
    def words(text):
        path = OUT / 'one.txt'
        path.write_text(text, encoding='utf8')
        done = subprocess.run([TOOL, 'words', OUT / 'one.c', path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return done.returncode, done.stdout.decode()

    good = 'room 9\nen: %d of %s\nde: %d von %s\n'
    assert words(good) == (0, ''), 'a good one'
    for wrong, said in (good.replace('%d von', 'von'), 'filled in with'), (good.replace('%d von %s', '%s von %d'), 'filled in with'), (good.replace('von', 'vœn'), 'no letter for'), \
                       (good.replace('von', 'v\\on'), 'neither'), (good + good, 'a second time'), ('de: von\n', 'has to stand before'), ('en: of\n' + good, 'no translation'), \
                       (good.replace('de', 'xde'), 'a line begins with'):
        code, text = words(wrong)
        assert code and said in text and 'line ' in text, '"%s": %d %s' % (wrong, code, text)
    code, text = words(good + 'en: more\nde:\n')
    assert not code and '1 of 2 words are missing and stay English' in text, text
    code, text = words('\ufeff' + good.replace('\n', '\r\n'))
    assert not code and not text, 'a file from Windows: ' + text
    return 'stops at 8 mistakes, and says the line; a missing word is counted'


# ===== The letters of the discs =====

def discs():
    return {name: path for name in ('europe', *DISCS.values()) for path in [Path('build/language/%s.bin' % name)] if path.exists()}


def letters():
    import language
    codes, used = font(), {}
    for name in FILES:
        used[name] = {letter for _, text, _, _ in read(name) for letter in text if ord(letter) > 0x7E}
    everything = ''.join('%02X' % codes[letter] for letter in sorted(set.union(*used.values())))
    assert discs(), 'no European disc here'
    language.OUT = OUT
    test = language.built('test')
    for name, path in discs().items():
        done = subprocess.run([test, language.OURS, path, 'has', everything], stdout=subprocess.PIPE)
        assert done.returncode == 0 and done.stdout == b'end\n', '%s lacks %s' % (name, done.stdout.decode())
    return '%s; all in the fonts of %s' % (', '.join('%s %d' % (name, len(some)) for name, some in used.items()), ', '.join(discs()))


# ===== What is filled in, and the boxes =====

def filled_in():
    test = OUT / 'test'
    subprocess.run(['gcc', '-m32', '-std=gnu11', '-D_FILE_OFFSET_BITS=64', '-O2', '-Wall', '-o', test, 'port/tests/ownwords_test.c', 'port/sys/portwords.c', 'build/port/portwords.c'],
                   check=True)

    def ask(way, texts, lang='', code='latin1'):
        done = subprocess.run([test, way], input=''.join(text.replace('\n', '\\n') + '\n' for text in texts).encode(code), stdout=subprocess.PIPE, env=dict(os.environ, LANG=lang))
        assert done.returncode == 0, way
        return [line.replace('\\n', '\n') for line in done.stdout.decode(code).split('\n')[:-1]]

    codes, count = font(), 0
    for name, short in FILES.items():
        table = [(english, text) for english, text, _, _ in read(name) if text]
        for (english, text), is_ in zip(table, ask(name, [english for english, _ in table])):
            want = ''.join(chr(codes.get(letter, ord(letter))) for letter in text)
            assert is_ == want, '%s: "%s" is "%s"' % (name, english, is_)
        for (english, text), is_ in zip(table, ask('box', [english for english, _ in table], short + '_XX.UTF-8', 'utf8')):
            assert is_ == text, '%s, in a box: "%s" is "%s"' % (name, english, is_)
        filled_ones = [(english, text) for english, text in table if '%d' in english and not re.search(r'%[^d]', english)]
        for (english, text), is_ in zip(filled_ones, ask('box', [english.replace('%d', '7') for english, _ in filled_ones], short, 'utf8')):
            assert is_ == text.replace('%d', '7'), '%s: "%s" is "%s"' % (name, english, is_)
        count += 2 * len(table) + len(filled_ones)
        by = dict(table)
        first, second = 'The disc image is not where it was when the game was set up:\n%s', 'The log: %s'
        text = (first + '\n\n' + second) % ('/a folder/of mine.bin', '/a log.txt')
        assert ask('box', [text], short, 'utf8') == [(by[first] + '\n\n' + by[second]) % ('/a folder/of mine.bin', '/a log.txt')], '%s: a box of two paragraphs' % name
        assert ask('box', ['Nobody has said this before.'], short) == ['Nobody has said this before.']
    for lang in '', 'C', 'C.UTF-8', 'en_GB.UTF-8', 'nl_NL.UTF-8', 'dev', 'POSIX':
        assert ask('box', ['Settings'], lang) == ['Settings'], 'LANG=%s is not English' % lang
    assert ask('box', ['Settings'], 'de') == ask('box', ['Settings'], 'de_AT@euro') == ['Einstellungen']
    return '%d texts as they are in the files, in the letters of the font and in UTF-8; other languages have English' % count


# ===== In the game =====

def run(title, play, *options, program=None, **names):
    import deck
    from resolution import own_card
    card = OUT / (title + '.mcd')
    own_card(deck.CARD, card)
    for old in OUT.glob(title + '-*.png'):
        old.unlink()
    text = ''.join(',%s=%s' % pair for pair in names.items())
    done = subprocess.run(['timeout', '300', program or deck.PROGRAM, '--headless', '--fast', '--skip-intro', '--log=sys', '--card1=%s' % card, '--card2=none',
                           '--play=%s,slot=12,name=%s%s' % (play, OUT / title, text), *options], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    card.unlink()
    log = done.stdout.decode('latin1')
    (OUT / (title + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d %s' % (title, done.returncode, re.findall(r'STOP.*|play: .*', log)[-1:])
    return sorted(OUT.glob(title + '-*.png'))


def spoken(name):
    """the options for a language: its own disc, or else the American one without accents"""
    disc = Path('build/language/%s.bin' % DISCS[name])
    return ['--disc=%s' % disc] if disc.exists() else ['--own-language=' + name]


def rows():
    import settings
    return settings.line_of('language') + 6 + len(settings.FILTERS) + 1     # with the first one, and RetroAchievements, Mods, "All to default", "Quit game", "Back"; "Back" there


def shown(title, *options, **more):
    """a picture of each"""
    import settings
    own = len(settings.FILTERS) + 1
    return run(title, 'port/tests/ownwords/rows.play', '--settings=none', *options, count=rows() - own, filters=own, row=settings.line_of('filters'), **more)


def pages():
    import compare

    def one(name, shape):
        title = 'pages-%s-%s' % (name, shape.replace(':', 'x'))
        found = shown(title, '--aspect=' + shape, *spoken(name))
        assert len({path.read_bytes() for path in found}) == len(found) == rows(), '%s: %d different pictures' % (title, len({path.read_bytes() for path in found}))
        return found

    asked = {(name, shape): POOL.submit(one, name, shape) for name in FILES for shape in ('4:3', '16:9')}
    for (name, shape), found in asked.items():
        found = found.result()
        if shape == '4:3':
            compare.sheet(str(OUT / ('sheet-pages-%s.png' % name)), 6, *map(str, found[::2]))
    return '%d rows in %d languages; look at build/port/ownwords/sheet-pages-*.png' % (rows(), len(FILES))


def choice():
    there = [name for name in FILES if Path('build/language/%s.bin' % DISCS[name]).exists()]
    if not there:
        return 'left out: no European disc'
    import settings
    for name in there:
        folder = OUT / ('disc-' + name)                 # with that one disc: the next choice after the American one is its language
        folder.mkdir(exist_ok=True)
        disc = folder / 'disc.bin'
        disc.unlink(missing_ok=True)
        disc.symlink_to(Path('build/language/%s.bin' % DISCS[name]).resolve())
        both = run('choice-' + name, 'port/tests/ownwords/choice.play', '--settings=none', '--mods=%s' % folder, down=settings.line_of('language'))
        assert len(both) == 4, both
        before, turned, back, again = (path.read_bytes() for path in both)
        assert before == back and turned == again and before != turned, '%s: the menu does not turn at once' % name
    return 'there and back, with the discs of ' + ', '.join(there)


def before():
    program = os.environ.get('BEFORE')
    if not program:
        return 'left out: no BEFORE=FILE'
    count = 0
    for shape in '4:3', '16:9':
        ways = [shown('before-%s-%s' % (which, shape.replace(':', 'x')), '--aspect=' + shape, program=one)
                for which, one in (('new', None), ('old', program))]
        differ = [new.name for new, old in zip(*ways) if new.read_bytes() != old.read_bytes()]
        assert not differ and len(ways[0]) == len(ways[1]), 'other pictures: %s' % differ[:8]
        count += len(ways[0])
    return '%d pictures are the same' % count


CHECKS = {'files': files, 'tool': tool, 'letters': letters, 'filled': filled_in, 'pages': pages, 'choice': choice, 'before': before}


def main(names):
    OUT.mkdir(parents=True, exist_ok=True)
    sys.path[:0] = ['port/tests', 'port/tools']
    picked = [name for name in CHECKS if not names or name.startswith(tuple(names))]
    good = 0
    for name in picked:
        try:
            print('%-11s ok: %s' % (name, CHECKS[name]()), flush=True)
            good += 1
        except Exception as fault:
            print('%-11s FAILS: %s' % (name, fault if isinstance(fault, AssertionError) else traceback.format_exc()), flush=True)
    print('%d of %d ok' % (good, len(picked)))
    return good < len(picked)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
