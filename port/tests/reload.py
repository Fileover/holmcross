#!/usr/bin/env python3
"""reload.py -- the man who reloads ARMs asks his question, whatever stands at the console's address 4; ten seconds

    port/pk port/tests/reload.py

The shops open their text box without a place for it, and the game then reads the box's height through NULL, from a word of the BIOS. When something
has written there, the box had no line on the console: no text, no Yes and No, and the game waited for ever (Menu_OpenTextBox, src/main/menu_text.c).
A player's game stopped at this question, here and on an emulator. What writes to that address was not found, so it is not certain that this was it.

For the BIOS's word and three others (a height for no line, and for less than none): the question comes and looks the same to the dot, Yes fills the ARM
and takes the money, No and too little money change nothing, and he lets the player go. BEFORE=FILE, a program without the repair, has to fail.

What it writes goes to build/port/reload/ (never into git).
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ['port/tests']
from deck import CARD, PROGRAM                      # noqa: E402
from owncard import own_card                        # noqa: E402

OUT = Path('build/port/reload')
RUDY = 6                                            # the save before the castle, Rudy alone
BIOS = 0x275A0C80
WORDS = BIOS, 0, 0x00140000, 0xFFF00000


def visit(word, money=500, answer=1, program=PROGRAM):
    """(the bullets and the money afterwards, the picture of the question), or None when the question never came"""
    name = OUT / ('%08x-%d-%d%s' % (word, money, answer, '' if program == PROGRAM else '-before'))
    card = name.with_suffix('.mcd')
    own_card(CARD, card)
    done = subprocess.run(['timeout', '50', program, '--headless', '--fast', '--skip-intro', '--settings=none', '--card2=none', '--card1=%s' % card,
                           '--play=port/tests/reload/visit.play,slot=%d,word=%d,money=%d,answer=%d,name=%s' % (RUDY, word - (word >> 31 << 32), money, answer, name)],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    card.unlink()
    log = done.stdout.decode('latin1')
    name.with_suffix('.log').write_text(log)
    if 'until mode == 1 max 200: not after' in log:
        return None
    assert done.returncode == 0, '%s: %s' % (name, log[-400:])
    assert re.search(r'bios *= %d ' % BIOS, log), 'another word than the BIOS has at address 4'
    after = re.search(r'bullets *= (\d+) .*?gella *= (\d+) ', log)
    return (int(after[1]), int(after[2])), name.with_suffix('.png').read_bytes()


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    jobs = [(word, 500, 1) for word in WORDS] + [(0, 500, 0), (0, 5, 1)]
    before = os.environ.get('BEFORE')
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 4))) as pool:
        found = list(pool.map(lambda job: visit(*job), jobs))
        old = list(pool.map(lambda word: visit(word, program=before), WORDS)) if before else None
    assert all(found), 'no question at %s' % ['%08X' % job[0] for job, one in zip(jobs, found) if not one]
    for (word, money, answer), (after, picture) in zip(jobs, found):
        print('%08X  %3d Gella, %-3s: %2d bullets, %3d Gella' % (word, money, 'yes' if answer else 'no', *after))
    assert len({one[0] for one in found[:4]}) == 1 and found[0][0][0] > 1 and found[0][0][1] == 500 - 10 * (found[0][0][0] - 1)
    assert found[4][0] == (1, 500) and found[5][0] == (1, 5)
    assert len({one[1] for one in found[:4]}) == 1, 'the question looks different'
    if before:
        assert old[0] == found[0] and old[1:] in ([None] * 3, found[1:4]), 'the older program: %s' % [one and one[0] for one in old]
        print('the older program: %s' % ('the same' if old[1] else 'the question only with the BIOS\'s word'))
    print('reload: all is well')


if __name__ == '__main__':
    main()
