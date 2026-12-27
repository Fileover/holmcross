#!/usr/bin/env python3
"""rates.py -- the options "Encounter rate", "Exp" and "Gella": how many battles come on a way, and what one gives; two minutes with JOBS=4

    port/pk port/tests/rates.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=6 runs so many games at a time (else four).

    way         the same way on the world map and in a cave at each rate: so many times the battles, and none when it is off; none of them
                before the way that the game asks for
    spells      the same under Curse and with Invisible: they count as ever
    again       off for a long way, then put on again in the settings menu: the next battle is a whole way off
    button      the button that switches the battles off and on: back to the rate that was there, also after another start and after the menu has
                put it to "Off"; nothing on a page, in "Controller Config." and on the title; not in a save state; and the way without a battle
    exp         what the message says, what each of the party gets and so many times the usual are the same, for one who has fallen, with the
                Lucky Card, and for 1 Exp among three; the battle itself comes with the rate off
    gella       the same of the money; what "Gella Eater!" took comes back as it was, and the purse has its limit
    usual       the options at the original's are the game without them; with BEFORE=FILE, the program as it was before them: the same battles
                at the same places, the same messages, the same memory

What it writes goes to build/port/rates/ (never into git): again.png has the page, NAME-exp.png and NAME-gella.png the messages.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import quickbattle                                  # noqa: E402
from deck import CARD, PROGRAM                      # noqa: E402
from owncard import own_card                        # noqa: E402

OUT = Path('build/port/rates')
POOL = ThreadPoolExecutor(int(os.environ.get('JOBS', 4)))
ENCOUNTERS = 'off', '1/4', '1/2', 'original', '3/2', '2'
REWARDS = 'off', '1/2', 'original', '3/2', '2', '3'
WORLD = dict(toMap=0, toX=2800, toZ=1500)
CAVE = dict(toMap=37, toX=2424, toZ=1320)
ROUNDS = 150


def times(word):
    return Fraction({'off': '0', 'original': '1'}.get(word, word))


def run(title, play, *options, program=PROGRAM, **names):
    """without a window, from the save of a young party; gives the log"""
    card = OUT / (title + '.mcd')
    own_card(CARD, card)
    names = dict(slot=12, **names)
    done = subprocess.run(['timeout', '110', program, '--headless', '--fast', '--skip-intro', '--log=sys', '--card2=none', '--card1=%s' % card,
                           '--play=port/tests/rates/%s.play,%s' % (play, ','.join('%s=%s' % pair for pair in names.items())), *options],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    card.unlink()
    log = done.stdout.decode('latin1')
    (OUT / (title + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d %s' % (title, done.returncode, ''.join(re.findall(r'STOP.*|play: \w+\.play:\d+: .*', log)[-1:]))
    return log


# ===== The way =====

def walk(title, rate, place, *options, program=PROGRAM, **names):
    """(the battles as (round, dots before it), the place's own rate, the dots since the last one, where the leader is at the end, the log)"""
    names = dict(dict(toDir=0, rounds=ROUNDS, curse=0, invisible=0, change=-1, press=-1, up=0, picture=OUT / title), **place, **names)
    log = run(title, 'walk', *(['--encounters=' + rate] if rate else []), *options, program=program, **names)
    battles = [(int(a), int(b)) for a, b in re.findall(r'round = (\d+) .*?dots *= (\d+)', log)]
    end = re.search(r'fights = (\d+) .*?dots *= (\d+) .*?rate *= (\d+) .*?leaderX *= (\d+) .*?leaderZ *= (\d+) .*?running *= 0 ', log[log.rindex('fights'):])
    assert end and int(end[1]) == len(battles), title + ': another number of battles'
    return battles, int(end[3]), int(end[2]), (end[4], end[5]), log


def is_near(count, wanted):
    return abs(count - wanted) <= max(3, wanted / 4)


def compare_ways(title, rates, place, faster=Fraction(1), **names):
    """faster: how much sooner a battle may come than usual"""
    found = dict(zip(rates, POOL.map(lambda rate: walk('%s-%s' % (title, rate.replace('/', '_')), rate, place, **names), rates)))
    usual = len(found['original'][0])
    assert usual > 5, title + ': too few battles to tell'
    for rate, (battles, own, left, at, _) in found.items():
        assert at == found['original'][3], '%s: another way at %s' % (title, rate)
        assert is_near(len(battles), usual * times(rate)), '%s: %d battles at %s, usually %d' % (title, len(battles), rate, usual)
        assert rate != 'off' or not battles and left == 0, '%s: %d battles, %d dots' % (title, len(battles), left)
        early = [dots for _, dots in battles if dots // 16 * own * faster < 1000]
        assert not early, '%s: battles at %s after %s dots' % (title, rate, early)
    return ', '.join('%s: %d' % (rate, len(one[0])) for rate, one in found.items())


def way():
    return 'world map %s; cave %s' % (compare_ways('world', ENCOUNTERS, WORLD), compare_ways('cave', ('off', 'original', '2'), CAVE))


def spells():
    rates = 'off', 'original', '2'
    return 'Curse %s; Invisible %s' % (compare_ways('curse', rates, WORLD, Fraction(8), curse=2, rounds=60),
                                       compare_ways('invisible', rates[1:], WORLD, Fraction(1, 4), invisible=2, rounds=300))


def again():
    change = 60
    battles, own, _, _, log = walk('again', 'off', WORLD, change=change, rounds=2 * change, up=ENCOUNTERS.index('original'))
    assert 'settings: encounters is 3 now' in log, 'not changed in the menu'
    assert re.search(r'fights = 0 .*?dots *= 0 ', log[:log.index('changed')]), 'battles, or a way, while it was off'
    first, dots = battles[0]
    assert dots // 16 * own >= 1000 and first >= change + 5, 'the first battle in round %d after %d dots' % (first, dots)
    return 'none in %d rounds, then the first one after %d more, %d in all' % (change, first - change, len(battles))


# ===== The button =====

KEY = '--encounters-button=back1'


def kept(file):
    return {name: word for name, word in re.findall(r'^(encounters\w*) = (\S+)', file.read_text(), re.M)} if file.exists() else {}


def stages(log):
    """what each part of the play has made of the setting, and what the screen has said"""
    found = {}
    for said in re.findall(r'play: ([a-zC].*)|(settings: encounters is \d|quick: Encounters \w+)', log):
        if said[0]:
            now = found.setdefault(said[0], [])
        elif found:
            now.append(said[1].split()[-1])
    return found


def button():
    def one(title, text, *options, play='button', **names):
        file = OUT / ('button-%s.txt' % title)
        if text is not None:
            file.write_text(text)
        return run('button-' + title, play, KEY, '--settings=%s' % file, *options, **names), kept(file)

    log, now = one('fast', 'encounters = 2\n', down=5, name=OUT / 'button-fast')
    wanted = {'field': ['0', 'off', '5', 'on'], 'the menu': ['4', '3', '2', '1', '0'], 'back from it': ['5', 'on'], 'Controller Config.': [],
              'a state': ['0', 'off'], 'after it': ['5', 'on'], 'a battle': ['0', 'off']}
    assert stages(log) == wanted, stages(log)
    assert now == dict(encounters='off', encountersbefore='2'), 'the file: %s' % now
    log, now = one('fast', None, play='press')                     # another start of the program
    assert 'encounters is 5 now' in log and now == dict(encounters='2', encountersbefore='2'), 'after another start: %s' % now
    log, now = one('none', 'encounters = off\n', play='press')
    assert 'encounters is 3 now' in log and now['encounters'] == 'original', 'with none before: %s' % now
    log, now = one('usual', '', play='press')
    assert 'encounters is 0 now' in log and now == dict(encounters='off'), 'from the usual rate: %s' % now
    done = subprocess.run(['timeout', '110', PROGRAM, '--headless', '--fast', '--intro', '--log=sys', '--card1=none', '--card2=none', KEY,
                           '--play=port/tests/rates/title.play'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout.decode('latin1')
    assert 'on the title' in done and 'encounters' not in done and 'Encounters' not in done, 'on the title: ' + done[-300:]
    battles, _, dots, _, log = walk('button-way', 'original', WORLD, KEY, press=20, rounds=60)
    assert 'quick: Encounters off' in log and all(number < 20 for number, _ in battles) and dots == 0, 'battles although they are off: %s' % battles
    return 'there and back, after another start, after the menu; not on a page, the title or in a state'


# ===== What a battle gives =====

def half_up(amount, rate):
    return int(amount * times(rate) + Fraction(1, 2))


def win(title, *options, program=PROGRAM, **names):
    """(what the monsters brought: Exp, Gella, stolen; the two numbers of the messages; what each of the party got; the purse), the log"""
    names = dict(dict(encounter=1, backdrop=1, exp=-1, gella=0, stolen=0, lucky=0, fallen=0, purse=100, name=OUT / title), **names)
    log = run(title, 'reward', *options, program=program, **names)
    found = re.search(r'brought (\d+) (\d+) (\d+) told (\d+) (\d+) given (\d+) (\d+) (\d+) purse (\d+)', log)
    numbers = [int(number) for number in found.groups()]
    return numbers[:3], numbers[3:5], numbers[5:8], numbers[8], log


def exp():
    cases = [(title, rate, names) for rate in REWARDS for title, names in (('some', dict(exp=1000)), ('lucky', dict(exp=301, lucky=1, fallen=1)))]
    cases += [('one', '1/2', dict(exp=1)), ('one', '3', dict(exp=1)), ('own', '2', {})]
    # with the rate off the battle of a script (and of the scripted player) comes all the same
    found = POOL.map(lambda case: win('%s-%s' % (case[0], case[1].replace('/', '_')), '--exp=' + case[1], '--encounters=off', **case[2]), cases)
    said = []
    for (title, rate, names), (brought, told, given, _, _) in zip(cases, found):
        standing = 3 - names.get('fallen', 0)
        want = half_up(max(brought[0] // standing, 1), rate) * (1 + names.get('lucky', 0))
        assert brought[0] > 0 and told[0] == want, '%s at %s: %d told, not %d' % (title, rate, told[0], want)
        assert given == [want, 0 if standing == 2 else want, want], '%s at %s: %s given, %d told' % (title, rate, given, want)
        said.append('%s %d' % (rate, want))
    return ', '.join(said[:2 * len(REWARDS):2]) + ' of 1000 among three; Lucky Card, one fallen, 1 Exp too'


def gella():
    cases = [(title, rate, names) for rate in REWARDS for title, names in (('money', dict(exp=30, gella=333)), ('stolen', dict(exp=30, gella=3, stolen=50, lucky=1)))]
    cases += [('coin', '1/2', dict(exp=30, gella=1)), ('back', '3', dict(exp=30, stolen=50)), ('full', '3', dict(exp=30, gella=500, purse=9999000)),
              ('nothing', '3', dict(exp=30)), ('thief', 'off', dict(exp=30, stolen=50))]
    found = POOL.map(lambda case: win('%s-%s' % (case[0], case[1].replace('/', '_')), '--gella=' + case[1], **case[2]), cases)
    said = []
    for (title, rate, names), (brought, told, given, purse, _) in zip(cases, found):
        want = half_up(names.get('gella', 0), rate) * (1 + names.get('lucky', 0)) + names.get('stolen', 0)
        before = names.get('purse', 100)
        assert told[1] == want, '%s at %s: %d told, not %d' % (title, rate, told[1], want)
        assert purse == min(before + want, 9999999), '%s at %s: the purse has %d, had %d, %d told' % (title, rate, purse, before, want)
        assert set(given) == {10 * names.get('lucky', 0) + 10}, '%s at %s: the Exp has changed: %s' % (title, rate, given)
        said.append('%s %d' % (rate, want))
    return ', '.join(said[:2 * len(REWARDS):2]) + ' of 333; stolen money, Lucky Card, 1 Gella, none and a full purse too'


# ===== The original's =====

def usual():
    def lines(log):
        return re.findall(r'play: (.*)', log)

    given = '--encounters=original', '--exp=original', '--gella=original'
    old = os.environ.get('BEFORE')
    kinds = [('none', PROGRAM, ()), ('given', PROGRAM, given)] + [('before', old, ())] * bool(old)
    said, places = [], quickbattle.symbols()
    for scene, play, moment in ('walk', lambda *a, **b: walk(a[0], '', WORLD, *a[1:], rounds=60, **b)[-1], 5000), ('win', lambda *a, **b: win(*a, **b)[-1], 850):
        def one(job):
            (kind, program, options), number = job
            # as long a name for each: it may be left on the stack
            title = 'usual-%s-%d%d' % (scene, [one[0] for one in kinds].index(kind), number)
            dump = OUT / (title + '.dump')
            log = play(title, '--dump=%d:%s' % (moment, dump), *options, program=program)
            data = dump.read_bytes()
            dump.unlink()
            return [line.replace(title, '') for line in lines(log)], memoryview(data).cast('I')

        jobs = [(kind, number) for number in range(3) for kind in kinds]
        found = dict(zip(((kind[0], number) for kind, number in jobs), POOL.map(one, jobs)))
        first = found['none', 0][0]
        assert all(one[0] == first for one in found.values()), scene + ': not the same course'
        for kind in [one[0] for one in kinds[1:]]:
            _, steady = quickbattle.others([found[which, number][1] for which in ('none', kind) for number in range(3)], 3, places)
            assert not steady, '%s, %s: %d words differ: %s' % (scene, kind, len(steady), [quickbattle.owner(places, at * 4) for at in steady[:4]])
        said.append('%s: %d lines' % (scene, len(first)))
    return ', '.join(said) + ' and the memory alike' + ('' if old else '; the program before left out: no BEFORE=FILE')


CHECKS = [('way', way), ('spells', spells), ('again', again), ('button', button), ('exp', exp), ('gella', gella), ('usual', usual)]


def main():
    wanted = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    failed = 0
    for name, check in CHECKS:
        if wanted and not any(name.startswith(one) for one in wanted):
            continue
        try:
            print('%-8s ok: %s' % (name, check()), flush=True)
        except AssertionError as error:
            failed += 1
            print('%-8s FAILED: %s' % (name, error), flush=True)
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
