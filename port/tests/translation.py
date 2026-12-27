#!/usr/bin/env python3
"""translation.py -- the game with the texts of a European disc (port/sys/translation.c, port/game/words.c); some minutes with JOBS=5

    port/pk port/tests/translation.py [NAME...]          (the image wildarms-test)

NAME picks checks by the start of their names; without one, all of them. It wants the English European disc, the only one that we have:

    LANGUAGE_DISC=FILE      its .bin (default: build/language/europe.bin, if that is there). It is only read

Most is done with one made of that disc, on which every text has accents, so letters above 7F, and most are longer: it can be told from both at a glance.

    foreign     that disc: what it is made of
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
HEAD, AT, TABLES = language.HEAD, language.AT, language.TABLES


# ===== The discs =====

def foreign_exe(disc):
    """the European program with accents in the texts of its tables, the first forty of each table longer too, and a fifth name much too long"""
    whole = bytearray(disc.read(language.EXE))
    old = bytes(whole[HEAD:HEAD + language.MOST])
    american = patches.Disc(language.OURS).read(language.EXE, HEAD, TABLES)
    marks = language.marks(old)
    new, ends = bytearray(old), {}

    def accents(at, lead=1):
        stop = old.index(0, at + lead)
        new[at + lead:stop] = old[at + lead:stop].translate(ACCENTS)

    sized = []
    for one in language.SIZED:                      # these have no addresses
        at = old.index(american[one - AT:one - AT + 12])
        sized.append(max(mark for mark in marks if mark <= at))
        for text in re.finditer(rb'[ -~]+', old[at:min(mark for mark in marks if mark > at)]):
            accents(at + text.start())
    for mark, behind in zip(marks, marks[1:]):
        places = language.places(old, marks, mark)
        texts = [struct.unpack_from('<I', old, place)[0] - AT for place in places]
        sizes = [old.index(0, text + 1) - text for text in texts]
        for text in texts if len(places) > 1 else ():
            accents(text, 1 if len(places) > 10 else 3)     # what stands first may be a colour, in two short tables numbers
        for i, (place, text, size) in enumerate(zip(places, texts, sizes)):
            more = 14 if i == 4 else min(max(sizes) - size, 6)
            if len(places) > 1 and mark not in sized and i < 40 and more > 0 and size > 1:
                ends.setdefault(behind, []).append((place, bytes(new[text:text + size]) + b' z\x94lf\x82 \x94\x82lf z\x94lf'[:more] + b'\0'))
    whole[HEAD:HEAD + language.MOST], extra = language.grown(bytes(new), ends)
    assert extra < 0x8000 - 0x1000, extra
    return bytes(whole), sum(map(len, ends.values()))


def foreign():
    """makes it, and says what the port finds on it"""
    language.need()
    disc = language.europe()
    folder = OUT / 'foreign'
    folder.mkdir(parents=True, exist_ok=True)
    maps = OUT / 'maps'
    subprocess.run([language.built('make'), language.EUROPE, maps, '1', 'words'], check=True, stdout=subprocess.PIPE)
    exe, longer = foreign_exe(disc)
    made = language.made_disc('foreign', exe=exe, maps=maps.read_bytes(), art=disc.read('SYS/SY0.BIN'))
    maps.unlink()
    shutil.move(made, folder / 'europe.bin')
    rows = language.table(language.check(folder / 'europe.bin'))
    assert rows['all'][:3] == [1741] * 3 and rows['all of the maps'][:3] == [8693] * 3, '%s, %s' % (rows['all'], rows['all of the maps'])
    return '%d texts of tables, %d of them longer, and %d of maps' % (rows['all'][2], longer, rows['all of the maps'][2])


CHECKS = (foreign,)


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
