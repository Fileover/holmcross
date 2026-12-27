#!/usr/bin/env python3
"""watch.py -- the black box (port/sys/watch.c, port/game/watch.c): what the log says when the game cannot go on; four minutes with JOBS=6

    port/pk port/tests/watch.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=6 runs so many games at a time (else four). For the 64-bit program:
the image wildarms-test64 and PROGRAM=build/port/wasm/x86-64/wildarms.

    boxes       at the man who reloads ARMs: the list of boxes cut short, a wrong box in it, the step that opens or closes a box dead, a text box without a
                line. Each is in the log once, with the variables, and the question looks the same afterwards, to the dot, and can be answered. Damaged
                over and over it does not fill the log. Undamaged: not a word
    hangs       the game's thread works for nothing, sleeps, or waits for another one, for seven seconds, twice: each time once in the log, with the function it is in and
                the main variables, and that it goes on, and when. Three seconds are no alarm
    ends        the log is whole in its file when the program is killed right after the alarm, and still there as log-previous.txt after the next start, and as
                log-standstill.txt after more of them; a program that
                is told to end while the game hangs ends at once
    silent      by the real clock in a window, not one alarm: a save loaded and a walk, the start with its films, the settings menu left open, states and a quick save, a save
                on the card, a battle, both at 4 x, nobody looks (as on a phone), the whole program held as when the machine sleeps
    desk        another window has the keyboard (needs the image of port/docker/Dockerfile.test or .test64)
    same        BEFORE=FILE, a program without all this: a long run ends with the same memory in both

What it writes goes to build/port/watch/ (never into git).
"""
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ['port/tests']
import deck                                         # noqa: E402
from deck import CARD, PROGRAM, Game, saving        # noqa: E402
from forward import UNSET                            # noqa: E402
from owncard import own_card                        # noqa: E402
from resolution import read                         # noqa: E402
from wasm import is_jump                            # noqa: E402   a function of the disc: its number is another in every 64-bit program

OUT = Path('build/port/watch')
PLAYS = 'port/tests/watch/'
POOL = ThreadPoolExecutor(int(os.environ.get('JOBS', 4)))
CURSOR = range(24, 80), range(96, 128)              # x and y of the hand at Yes, which moves with the time
RUDY = 6                                            # the save before the castle, Rudy alone
BLOCK = [r'map \d+, runFlags [0-9A-F]{8}, screen \d+ at depth \d+, shopMode \d+, shopChoice \d+, startState \d+, mapChange -?\d+',
         r'text box: open \d, state \d, lines -?\d+, last line \d+, panel \d/\d+; battleScript \d+, script [0-9A-F]{8}, resumeOp -?\d+',
         r'frameStep \d+, vsyncs \d+, frameVsyncs \d+, drawn \d, vsyncMode \d, lzStreaming \d+; address 4: 275A0C80; speed \d+ x, fast forward o\w+, mods off',
         r'boxes: \d+ in the list, \d+ at first; not closed:']
VARIABLES = r'\n'.join(r'\[ *\d+\] port   ' + line + '.*' for line in BLOCK)


def alarms(log):
    return re.findall(r'watch: .*', log)


def card_for(title):
    card = OUT / (title + '.mcd')
    own_card(CARD, card)
    return card


def question(path):
    """the picture without the hand"""
    rows = read(path)
    return [bytes(row[at] for at in range(len(row)) if at // 3 not in CURSOR[0] or y not in CURSOR[1]) for y, row in enumerate(rows)]


def headless(title, play, program=PROGRAM, limit=100):
    card = card_for(title)
    done = subprocess.run(['timeout', str(limit), program, '--headless', '--fast', '--skip-intro', '--settings=none', '--card2=none', '--card1=%s' % card,
                           '--play=%s%s' % (PLAYS, play)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    card.unlink()
    log = done.stdout.decode('latin1')
    (OUT / (title + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d: %s' % (title, done.returncode, log[-400:])
    return log


# ===== Boxes =====

def boxes():
    def one(what):
        name = OUT / ('box-%d' % what)
        log = headless(name.name, 'box.play,slot=%d,what=%d,name=%s' % (RUDY, what, name))
        after = re.search(r'bullets *= (\d+) .*?gella *= (\d+) ', log)
        frame = {word: int(at) for at, word in re.findall(r'\[ *(\d+)\] port play: (asked|open|answered)', log)}
        return log, (int(after[1]), int(after[2])), question(name.with_suffix('.png')), frame

    want = [None, 'the list of the boxes is damaged: 10 in it instead of 75, and 0 others', 'the list of the boxes is damaged: 75 in it instead of 75, and 1 others',
            r'box 58 \(800DD50C\) has been opening for 60 frames: state 2, .* now it is open', r'box 58 \(800DD50C\) has been closing for 60 frames: state 5, .* now it is closed',
            'the text box has 0 lines, so its text can never come; now it has 5']
    found = list(POOL.map(one, range(7)))
    assert not alarms(found[0][0]), 'undamaged: %s' % alarms(found[0][0])
    for what, (log, after, picture, frame) in enumerate(found):
        assert after == found[0][1], '%d: bullets and money %s' % (what, after)
        assert picture == found[0][2], '%d: the question looks different' % what
        if 0 < what < 6:
            assert len(alarms(log)) == 1 and re.search(want[what], alarms(log)[0]), '%d: %s' % (what, alarms(log))
            assert len(re.findall(VARIABLES, log)) == 1, '%d: the variables' % what
    assert len(alarms(found[6][0])) == 11 and 'and so on' in alarms(found[6][0])[-1], 'over and over: %d' % len(alarms(found[6][0]))
    waits = [frame['open'] - frame['asked'] for _, _, _, frame in found]
    assert waits[1] < waits[0] + 3 and waits[3] < 65, 'frames until it is open: %s' % waits
    return 'open after %d frames as ever, %d with the list cut short, %d with a dead step; answered each time' % (waits[0], waits[1], waits[3])


# ===== The game's thread =====

def hang(title, how, seconds, **more):
    return Game(title, play=PLAYS + 'hang.play,slot=2,seconds=%d,how=%s' % (seconds, how), card=card_for(title), hz=60, **more)


def hangs():
    def one(how, seconds):
        game = hang('hang-%s-%d' % (how, seconds), how, seconds)
        try:
            game.program.wait(60)
            time.sleep(0.2)
            log = game.save()
        finally:
            game.stop()
        said = re.sub(r'(?m)^\d+\.\d+ ', '', log)
        if seconds < 5:
            assert len(alarms(said)) == 2 and all('no new frame for %d.' % seconds in line for line in alarms(said)), alarms(said)
            return ''
        assert [bool(re.search(want, line)) for want, line in zip(('stood still for 5 seconds, at frame', 'goes on, after 7') * 2, alarms(said))] == [True] * 4 \
            and len(alarms(said)) == 4, '%s: %s' % (how, alarms(said))
        calls = re.findall(r'it is in\n((?: {4}.*\n)+)', said)
        assert len(calls) == 2 and all(re.search(r'\bHang \+', text) and 'RunProgram +' in text and 'main_main +' in text for text in calls), '%s: %s' % (how, calls)
        assert len(re.findall(VARIABLES, said)) == 2, how + ': the variables'
        return '%s: %d calls' % (how, calls[0].count('\n'))

    return ', '.join(filter(None, POOL.map(lambda job: one(*job), (('loop', 7), ('sleep', 7), ('wait', 7), ('sleep', 3)))))


def ends():
    sdl = re.search(r'PACKAGE_SDL\s+"(.*)"', Path('port/sys/places.h').read_text())[1]
    place, home = Path('/tmp/watch/package'), Path('/tmp/watch/home')
    shutil.rmtree('/tmp/watch', ignore_errors=True)
    (place / sdl).parent.mkdir(parents=True)
    shutil.copy(PROGRAM, place / 'wildarms')
    libraries = '/usr/lib/i386-linux-gnu' if deck.bits() == 32 else '/usr/lib/x86_64-linux-gnu'
    shutil.copy(next(Path(libraries).glob('libSDL2-2.0.so.0')).resolve(), place / sdl)
    data = home / 'wildarms'
    env = dict(os.environ, DISPLAY=':9', XDG_DATA_HOME=str(home), WILDARMS_DISC=str(Path('disc/Wild Arms (USA).bin').resolve()), SDL_VIDEODRIVER='dummy',
               SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy')

    def start(play):
        return subprocess.Popen([place / 'wildarms', '--window', '--skip-intro', '--card2=none', '--card1=%s' % card_for('ends'), *play], env=env, stdin=subprocess.DEVNULL,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    game = start(['--play=%shang.play,slot=2,seconds=30,how=loop' % PLAYS])
    end = time.monotonic() + 40
    while 'not closed:' not in (log := (data / 'log.txt').read_text() if (data / 'log.txt').exists() else ''):
        assert time.monotonic() < end and game.poll() is None, 'no alarm in the log: %s' % log[-600:]
        time.sleep(0.01)
    game.kill()
    game.wait()
    log = (data / 'log.txt').read_text()
    assert len(alarms(log)) == 1 and re.search(VARIABLES + r'\n$', log) and 'Hang +' in log, 'killed: %s' % log[-600:]
    game = start([])
    time.sleep(3)
    game.terminate()
    game.wait(5)
    assert (data / 'log-previous.txt').read_text() == log, 'the log of the time before'
    assert not alarms((data / 'log.txt').read_text()), 'the next one'
    for _ in range(2):
        game = start([])
        time.sleep(3)
        game.terminate()
        game.wait(5)
        assert (data / 'log-standstill.txt').read_text() == log and not alarms((data / 'log-previous.txt').read_text()), 'kept after more starts'

    game = hang('ends-told', 'loop', 30)
    game.wait('not closed:', limit=40)
    took, _ = game.end()
    return 'whole when killed, and kept at the next start; told to end while it hangs: %.1f s' % took


# ===== No alarm =====

def silent():
    fast = ['--fast-forward=4', '--press=100:tab*2']

    def quiet(title, seconds, play=None, *options, do=None, **more):
        game = Game('silent-' + title, *options, play=play, card=card_for('silent-' + title), hz=60, draw='none', **more)
        time.sleep(seconds)
        if do:
            do(game)
        frames = re.findall(r'\[ *(\d+)\]', game.end()[1])[-1]
        log = '\n'.join(line for _, line in game.lines)
        assert not alarms(log), '%s: %s' % (title, alarms(log))
        return '%s %s' % (title, frames)

    def settings(game):
        game.tell('plug')
        time.sleep(1)
        for value in 1, 0:                          # both sticks pressed
            game.tell('button 7 %d' % value)
            game.tell('button 8 %d' % value)
            time.sleep(0.3)
        game.wait('settings: the menu opens')
        time.sleep(12)

    def unseen(lost):
        def do(game):
            game.wait('is seen again', game.tell('away 12 %d' % lost))
            time.sleep(3)
        return do

    def held(game):
        game.program.send_signal(signal.SIGSTOP)
        time.sleep(9)
        game.program.send_signal(signal.SIGCONT)
        time.sleep(4)

    def states(game):
        log = game.save()
        assert 'quick: kept' in log and 'uick loaded' in log, 'no quick save'

    walk, folder = 'port/tests/deck/field.play,slot=2', OUT / 'states'
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    jobs = [('films', 110), ('walk', 25, walk), ('walk-4x', 25, walk, *fast), ('battle', 45, PLAYS + 'battle.play,slot=9'),
            ('battle-4x', 45, PLAYS + 'battle.play,slot=9', '--battle-speed=4'), ('card', 25, saving()[7:])]
    doing = [(('settings', 8, walk), settings), (('unseen', 8, walk), unseen(0)), (('unseen-lost', 8, walk), unseen(1)), (('held', 8, walk), held),
             (('states', 25, PLAYS + 'states.play,slot=2', '--states=%s' % folder), states)]
    waiting = [POOL.submit(quiet, *job) for job in jobs] + [POOL.submit(quiet, *job, do=do) for job, do in doing]
    return 'frames: ' + ', '.join(one.result() for one in waiting)


def desk():
    if not all(map(shutil.which, ('Xvfb', 'openbox', 'xev'))):
        return 'NOT TRIED: needs the image of port/docker/Dockerfile.test'
    screen = deck.Desktop(33)
    game = Game('watch-desk', play='port/tests/deck/field.play,slot=2', card=card_for('desk'), hz=60, env=dict(screen.env, SDL_VIDEODRIVER='x11'))
    try:
        game.wait('window:')
        time.sleep(8)
        other = subprocess.Popen(['xev', '-event', 'keyboard'], env=dict(os.environ, **screen.env), stdout=subprocess.DEVNULL)
        time.sleep(10)
        other.terminate()
        time.sleep(1)
        _, log = game.end()
        assert not alarms(log), alarms(log)
    finally:
        game.stop()
        screen.close()
    return 'ten seconds behind another window'


# what differs with every program: attackFrames (the address of a variable on the game's stack), main's jmp_buf, and the entries of the effects that the
# game leaves as they were (forward.py), which hold what was on the stack: two runs of one program differ there too
MAY_DIFFER = {*range(0x800D2AA4, 0x800D2AA8), *range(0x8012CBE8, 0x8012CC18), *UNSET}


def same():
    before = os.environ.get('BEFORE')
    if not before:
        return 'NOT TRIED: needs BEFORE=FILE'

    def one(job):
        title, program, slot = job
        name = OUT / ('same-%s-%d' % (title, slot))
        log = headless(name.name, 'same.play,slot=%d,name=%s' % (slot, name), program=program, limit=200)
        assert not alarms(log), alarms(log)
        memory = [Path('%s-%d.ram' % (name, number)) for number in (1, 2)]
        found = [path.read_bytes() for path in memory]
        for path in memory:
            path.unlink()
        lines = [line for line in log.splitlines() if 'drawing: ' not in line]
        return found, [re.sub(r'same-\w+-|^ +0x\w+', '', line) for line in lines], float(re.search(r'drawing: .* ([\d.]+) ms a frame in all', log)[1])

    slots = (2, 5, 9)
    old, new = (list(POOL.map(one, [(title, program, slot) for slot in slots])) for title, program in (('before', before), ('after', PROGRAM)))
    for slot, a, b in zip(slots, old, new):
        assert a[1] == b[1], 'save %d: the log' % slot
        for x, y in zip(a[0], b[0]):
            assert len(x) == len(y)
            other = [at for at in range(0, len(x), 4) if x[at:at + 4] != y[at:at + 4] and 0x80000000 + at not in MAY_DIFFER
                     and not any(is_jump(x, start) and is_jump(y, start) for start in (at, at - 4) if 0 <= start < len(x) - 7)]
            assert not other, 'save %d: %d words of the memory: %s' % (slot, len(other), ' '.join('%08X' % (0x80000000 + at) for at in other[:8]))
    return 'three runs, the last frame %s; ms a frame before %s, after %s' % (', '.join(re.search(r'\d+', b[1][-1])[0] for b in new),
                                                                          ', '.join('%.2f' % a[2] for a in old), ', '.join('%.2f' % b[2] for b in new))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    deck.OUT.mkdir(parents=True, exist_ok=True)
    deck.build_shim()
    names, failed = sys.argv[1:], 0
    for check in boxes, hangs, ends, silent, desk, same:
        if not names or any(check.__name__.startswith(name) for name in names):
            try:
                print('%-8s ok: %s' % (check.__name__, check()), flush=True)
            except AssertionError as error:
                failed += 1
                print('%-8s FAILS: %s' % (check.__name__, error), flush=True)
    print('watch: %s' % ('all is well' if not failed else '%d failed' % failed))
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
