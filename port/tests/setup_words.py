#!/usr/bin/env python3
"""setup_words.py -- the words of Setup and of the app for Android in French, German, Italian and Spanish (port/words/setup-*.txt), against the source; a second

    python3 port/tests/setup_words.py               needs nothing but Python

Each text of the source is in each file and no other; same places, remarks, rooms and signs in the four; every text fits in its room. A room is only a help for who translates: whether
the pages of the window hold every text says "languages" of port/tests/setup.py, which goes through them in each language, and whether Java can fill them in port/tests/android_app.py.
"""
import re
import sys
from pathlib import Path

from ownwords import FILES, STRING, fits, joined, parts, read

SIGN = r'%[-,.\d]*(?:lld|[dsf%])'


def wanted():
    """every English text that asks for a translation"""
    found = set()

    def source(path):
        return re.sub(r'(?m)^\s*//.*$', '', path.read_text(encoding='utf8'))
    for path in Path('port/setup').glob('*.c'):                             # Build_Fail translates what it is given
        for one, other in re.findall(r'\b(?:Word|WORD)\( ((?:%s\s*)+)\)|\bBuild_Fail(?:Download)?\( (?:\w+->)?build, ((?:%s\s*)+)[,)]' % (STRING, STRING), source(path)):
            found.add(joined(one or other))
    for path in Path('port/android/app').glob('*.java'):
        found |= {joined(one) for one in re.findall(r'Words\.of\( ((?:%s[\s+]*)+)[,)]' % STRING, source(path))}
        found |= {joined(one) for table in re.findall(r'STAGES = \{ (.*?) \}', source(path)) for one in re.findall(STRING, table)}
    # add-to-steam.sh: its texts go over lines, in double quotes
    script = Path('port/package/add-to-steam.sh').read_text(encoding='utf8')
    for one in re.findall(r'(?m)^\s*(?:[\w|]+\)\s+|\*\)\s+)?say ("(?:[^"\\]|\\.)*")', script):
        found.add(one[1:-1].replace('\\"', '"'))
    return found - {'%s'}


def main():
    want, faults, missing = wanted(), [], 0
    shape = [(kind, text) for kind, text, _ in parts('french', 'setup-') if kind != 'fr']
    for name, short in FILES.items():
        found = read(name, 'setup-')
        have = [english for english, _, _, _ in found]
        other = [(kind, text) for kind, text, _ in parts(name, 'setup-') if kind != short]
        if other != shape:
            faults.append('setup-%s.txt has other rooms, notes or English than setup-french.txt: %s' % (name, next(pair for pair in zip(shape, other) if pair[0] != pair[1])[1][1]))
        faults += ['setup-%s.txt has it twice: "%s"' % (name, english) for english in set(have) if have.count(english) > 1]
        faults += ['setup-%s.txt lacks "%s"' % (name, english) for english in sorted(want - set(have))]
        faults += ['nothing in the source says what setup-%s.txt has: "%s"' % (name, english) for english in sorted(set(have) - want)]
        for english, text, room, number in found:
            where = 'setup-%s.txt, line %d: ' % (name, number)
            missing += not text
            if text and re.findall(SIGN, text) != re.findall(SIGN, english):
                faults.append(where + 'other signs than the English')
            if text and text.count('\n') != english.count('\n'):
                faults.append(where + 'other lines than the English')
            for one in english, text:
                if not fits(re.sub(r'%,?\.?\d*f|%,d', '608', one), room):
                    faults.append(where + 'too long for %s: "%s"' % (room, one))
            if re.search(r'  |^ | $|\.\.\.\.|\?\?', text) or text.count('«') != text.count('»') or text.count('"') % 2:
                faults.append(where + 'blanks or quotes: "%s"' % text)
            if short == 'fr' and re.search(r'[^\s][?!;:»](?:\s|$)|«\S', text):
                faults.append(where + 'a blank belongs before the sign: "%s"' % text)
    assert len(want) > 250, 'the search in the source finds only %d' % len(want)
    assert not faults, '%d faults\n    ' % len(faults) + '\n    '.join(faults)
    print('%d texts in %d languages, all in their rooms; %d missing' % (len(want), len(FILES), missing))


if __name__ == '__main__':
    sys.exit(main())
