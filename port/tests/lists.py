#!/usr/bin/env python3
"""lists.py -- the lists of items, equipment, ARMs, Fast Draws and spells in another order, and what was used last; less than ten minutes with JOBS=4

    port/pk port/tests/lists.py [NAME...]

NAME picks checks by the start of their names; without one, all of them. JOBS=8 runs so many games at a time (else one).

    rows        every list in every order, in the game's own windows with the buttons and on the second screen with the buttons and with a finger: each row of it shows
                the thing that belongs there (its picture is that of the same thing in the game's order), the cursor is on that thing in the game's list, and what is chosen
                there is that thing. What belongs there is reckoned here, from the game's tables in memory. The lists of the game's memory are the same afterwards
    chosen      something is chosen in every list, in every order, by the buttons and a finger: the command, or what has become of the party, is the same
    toggle      the button and a finger go through the orders, what is marked stays marked, and the settings file has the last one
    off         without "Sort lists" the game's own windows are to the dot what they were, and square does nothing
    trade       two things change places in the game's order only, and "Arrange" gives the same from all of them
    last        "Last used": of an ARM, a Fast Draw and a spell; not what was taken back or what Auto Battle did; without bullets; with a save state
    turns       the lists of the three, one after another
    kept        "Newest" and "Last used" after a save and a new start, with the file beside the card and without it

What it writes goes to build/port/lists/ (never into git).
"""
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import lower                                        # noqa: E402
from lower import FOUR, POOL                        # noqa: E402
from resolution import read                         # noqa: E402

OUT = Path('build/port/lists')
CHOSEN = bytes((0xFF, 0xE0, 0x70))
SMALL = '--second=640x480', '--second-screen'        # quicker to look at
OWN = '--main-menu=ingame', '--battle-menus=ingame', '--sort-lists'
PLACES = {name: int(at, 16) & 0x1FFFFF for at, name in re.findall(r'^V (\w+) \w+ (\w+)$', Path('port/names.txt').read_text(), re.M)}
OPTIONS = dict(items='item', spells='spell', draws='fast-draw', arms='arm', gear='gear')
ORDERS = dict(items=['game', 'name', 'newest', 'amount', 'kind'], spells=['game', 'name', 'newest', 'cost', 'kind'], draws=['game', 'name', 'newest', 'cost'],
              arms=['game', 'name', 'bullets', 'power'], gear=['game', 'name', 'newest'])
LISTS = [('battle', 'items'), ('battle', 'arms'), ('battle', 'draws'), ('battle', 'spells'), ('menu', 'items'), ('menu', 'spells'), ('menu', 'arms'), ('menu', 'draws'), ('menu', 'gear')]
WINDOW = 44                                         # bytes of a menuWindow_t
MODE, TOP, CURSOR = 32, 34, 36

# ===== The plays =====

START = '''include port/tests/load.play
wait 40
random 3
dump $name-before.ram
wait 4
include port/tests/lists/fill.play
wait 4
let ring : %s:s2
'''


def opening(where, what, isBelow):
    """the lines that open this list, with the buttons"""
    if where == 'battle':
        text = START % 'battleMenuRing' + 'let who : battleMenuState+2:s2\nbattle kind group\nmenu\nheal lasting\nwait 8\npress cross\nuntil ring == 3 max 20\nwait 8\n'
        for who in range(dict(draws=1, spells=2).get(what, 0)):
            text += 'hold right 6\npress right+cross\nuntil who == %d max 30\nwait 8\n' % (who + 1)     # the others defend
        return text + ('hold left 6\npress left+cross\nwait 20\n' if what == 'items' else 'hold up 6\npress up+cross\nwait 20\n')
    text = START % 'mainMenuRing' + 'press triangle\nuntil ring == 1 max 60\nwait 30\n'
    if what == 'items':
        return text + 'press cross\nwait 20\n'
    if what == 'gear':
        return text + 'press down\npress down\npress cross\nwait 20\npress cross\nwait 20\npress cross\nwait 20\n'
    return text + 'press down\npress cross\nwait 20\n' + ( 'press left\n' if isBelow else 'press down\n' ) * dict(arms=0, draws=1, spells=2)[what] + 'press cross\nwait 20\n'


def window(where, what):
    return '%s+%d' % ('battleMenuWindows' if where == 'battle' else 'mainMenuWindows', WINDOW * window_number(where, what))


def window_number(where, what):
    return 1 if what == 'items' else 5 if what == 'gear' else 3


# ===== What belongs in which row =====

class Memory:
    def __init__(self, path):
        self.bytes = Path(path).read_bytes()
        self.had = None                             # the same before the lists were filled: what the port has seen first

    def byte(self, name, at=0):
        return self.bytes[PLACES[name] + at]

    def word(self, name, at=0, kind='<H'):
        return struct.unpack_from(kind, self.bytes, PLACES[name] + at)[0]

    def text(self, at):
        at &= 0x1FFFFF
        return self.bytes[at:self.bytes.index(b'\0', at)].decode('latin1').strip()

    def lists(self):
        """all the game keeps of what the party has"""
        at = PLACES['gameState'] + 0x174
        return self.bytes[at:at + 0x290]


def things(memory, what):
    """the list as the game has it: slot, number, how many or what it costs; without the empty places"""
    count = 256 if what == 'items' else memory.word('menuListLen') if what == 'gear' else 64
    found = []
    for slot in range(count):
        number, much = memory.byte('menuListIds', slot), memory.byte('menuListCounts', slot)
        if much if what in ('items', 'gear') else number != 0xFF:
            found.append((slot, number, much))
    return found


def name_of(memory, what, number):
    if what in ('items', 'gear'):
        item = number if what == 'items' else memory.byte('gameState', 0x174 + number)
        return memory.text(memory.word('itemNames', item * 4, '<I') + 1)
    table = memory.word('skillNameTables', dict(arms=0, draws=1, spells=2)[what] * 4, '<I') & 0x1FFFFF
    return memory.text(struct.unpack_from('<I', memory.bytes, table + number * 4)[0] + 1)


def key_of(memory, what, order, thing):
    slot, number, much = thing
    if order == 'name':
        return name_of(memory, what, number).lower()
    if order in ('amount', 'bullets'):
        return -(memory.word('gameState', 0x378 + slot * 6) if what == 'arms' else much)
    if order == 'cost':
        return much
    if order == 'power':
        return -(memory.word('armDefs', number * 12 + 2) + memory.word('armAttackUps', (number * 8 + memory.byte('gameState', 0x375 + slot * 6)) * 2))
    if order == 'kind':
        return memory.byte('itemDefs', number * 0x24 + 0x1F) if what == 'items' else number >> 4 & 1
    if order == 'newest':                           # all of the new ones came in one frame, and that goes through their numbers
        at = number
        if what == 'gear':
            at = memory.byte('gameState', 0x174 + number)
        elif what == 'draws':
            at = number & 15
        return 0 if at in memory.had[what] else -at - 1
    return 0


def had(memory):
    state = memory.bytes[PLACES['gameState']:][:0x410]
    items = {state[0x174 + i] for i in range(256) if state[0x274 + i]}
    items |= {number for who in range(3) for number in struct.unpack_from('<5h', state, WORN + who * CHAR) if number >= 0}
    return dict(items=items, gear=items, spells=set(state[0x3c4:0x404]) - {0xFF}, draws={state[0x3a4 + i * 2] & 15 for i in range(16) if state[0x3a4 + i * 2] != 0xFF})


def expected(memory, what, order):
    if order == 'game':                             # with its empty places
        there = {thing[0]: thing for thing in things(memory, what)}
        return [there.get(slot, (slot, None, 0)) for slot in range(memory.word('menuListLen') if what == 'gear' else max(there) + 1)]
    found = sorted(things(memory, what), key=lambda thing: (key_of(memory, what, order, thing), thing[0]))
    return found + [(slot, None, 0) for slot in range(len(found), memory.word('menuListLen'))] if what == 'gear' else found    # the line that takes off what is worn


def has_target(memory, where, what, number):
    if what == 'items':
        return number not in ASKS_ELSE and memory.word('itemDefs', number * 0x24 + 2) >> 3 & 31
    if what == 'gear' or where == 'menu' and (what != 'spells' or number in AT_ONCE):
        return 0
    table, size, at = dict(arms=('armDefs', 12, 4), draws=('fastDrawDefs', 12, 4), spells=('spellDefs', 14, 6))[what]
    return memory.word(table, (number & 15 if what == 'draws' else number) * size + at) >> 2 & 31


WORN, CHAR = 0x14 + 0x24, 0x34                       # gameChar_t.equip in gameState.chars, and from one to the next
ASKS_ELSE = 0x19, 0x1A, 0x1B                        # items: "Bullet Clip", "Secret Sign" and "Crest Graph" ask for something else
AT_ONCE = 0x20, 0x21, 0x22, 0x23, 0x24              # spells that are cast at once on a map

# ===== The rows =====


def columns(what):
    return 1 if what in ('arms', 'gear') else 2


def step(what, row):
    """from the row before to this one"""
    if columns(what) == 1:
        return 'press down\n'
    return 'press right\n' if row % 2 else 'press left\npress down\n'


def base(where, what, hand):
    """the memory with this list open, and its names"""
    title = 'open-%s-%s-%s' % (where, what, hand)
    play = OUT / (title + '.play')
    play.write_text(opening(where, what, hand != 'own') + 'dump $name.ram\nwait 4\nstop\n')
    lower.run(title, play, *(OWN if hand == 'own' else SMALL), **FOUR)
    memory = Memory(OUT / (title + '.ram'))
    memory.had = had(Memory(OUT / (title + '-before.ram')))
    return memory


def visit(where, what, order, hand, memory):
    """a play that goes to every row, and tries to choose what is there; what it says is looked at below"""
    title = '%s-%s-%s-%s' % (where, what, order, hand)
    rows, win = expected(memory, what, order), window(where, what)
    second = where == 'battle' and what != 'items'   # there the window has its other cursor in use
    idle = 100 if what == 'items' else 201 if second else 200
    cursor = CURSOR + 2 * second
    fingers = hand == 'finger'
    text = opening(where, what, hand != 'own') + 'let at : %s+%d:s2\nlet mode : %s+%d:s2\nlet top : %s+%d:s2\n' % (win, cursor, win, MODE, win, TOP)
    text += 'poke %s+%d:2 = %d\nwait 6\n' % (win, cursor, rows[0][0])
    for row, (slot, number, _) in enumerate(rows):
        if row and not fingers:
            text += step(what, row)
        elif row:
            # by the buttons until it can be seen, and there is another one between; then the finger
            text += 'press down\n' * (2 if columns(what) == 1 else 1) + 'wait 10\nfinger-lower line %d 40\n' % row
        elif fingers:
            text += 'press down\nfinger-lower line 0 40\n'
        text += 'wait 6\nsay row %d\nshow at top mode\n' % row
        if hand != 'own':
            text += 'shot-lower $name.%d.png\nwait 2\n' % row
        elif row % (4 if columns(what) == 2 else 2) == 0 or row >= len(rows) - 2:
            text += 'shot $name.%d.png\nwait 2\n' % row
        if number is not None and has_target(memory, where, what, number):
            text += 'finger-lower line %d\nwait 16\n' % row if fingers else 'press cross\nwait 4\n' + ('' if second else 'if mode == %d\npress cross\nend\n' % (idle + 1)) + 'wait 16\n'
            state = 'battleMenuState' if where == 'battle' else 'mainMenuState'
            text += 'show windowStackDepth:s2 %s:s2\nif windowStackDepth:s2 > %d\npress circle\nwait 16\nend\n' % (
                '%s+%d' % (state, 8 if what == 'items' else 14 + 2 * dict(arms=0, draws=1, spells=2)[what]), DEPTH[where, what])
            text += '' if second else 'if mode == %d\npress circle\nwait 8\nend\n' % (idle + 1)
            text += 'if mode != %d\nfail row %d: not back in the list\nend\n' % (idle, row)
    play = OUT / (title + '.play')
    play.write_text(text + 'dump $name.ram\nwait 4\nstop\n')
    return title, play, rows


DEPTH = {}


def lines(memory, where, what, rows, top, count, at):
    """of a picture of the game's own window: for each row of the list that can be seen, but not the one with the cursor, which dots are of its letters or its icon"""
    window = PLACES['battleMenuWindows' if where == 'battle' else 'mainMenuWindows'] + WINDOW * window_number(where, what)
    x, y = struct.unpack_from('<2h', memory.bytes, window + 8)
    cols, wide = columns(what), 128 if what == 'items' else 112
    x, y = (145, 23) if what == 'gear' else (x + memory.word('gameSettings', 4), y + memory.word('gameSettings', 6))      # that list is on the right half
    for row in range(top, min(top + memory.word('menuListShown'), count)):
        left, line = (x + 10 + row % cols * wide) * 3, y + 14 + (row - top) // cols * 12
        if row != at:
            yield row, tuple(min(rows[line + j][left + i:left + i + 3]) > 84 for j in range(11) for i in range(0, 108 * 3, 3))


def inside(rows):
    """what is within the broad edge of the chosen line, as it is on the second screen"""
    lines = [y for y, row in enumerate(rows) if CHOSEN * 60 in bytes(row)]
    assert lines, 'no line has the cursor'
    row = bytes(rows[lines[0]])
    x0, x1 = row.index(CHOSEN * 60) // 3, row.rindex(CHOSEN) // 3
    return b''.join(bytes(rows[y][(x0 + 8) * 3:(x1 - 8) * 3]) for y in range(lines[0] + 8, lines[-1] - 8))


def one_list(job):
    where, what, hand = job
    memory = base(where, what, hand)
    DEPTH[where, what] = memory.word('windowStackDepth')
    pictures, said = {}, []
    for order in ORDERS[what]:
        title, play, rows = visit(where, what, order, hand, memory)
        lower.run(title, play, *(OWN if hand == 'own' else SMALL), '--%s-order=%s' % (OPTIONS[what], order), limit=500, **FOUR)
        log = (OUT / (title + '.log')).read_text()
        parts = re.split(r'play: row \d+\n', log)[1:]
        assert len(parts) == len(rows), '%s: %d rows of %d' % (title, len(parts), len(rows))
        taken, shown = 0, set()
        for row, (part, (slot, number, _)) in enumerate(zip(parts, rows)):
            at, top, mode = map(int, re.search(r'at *= (-?\d+).*?top *= (-?\d+).*?mode *= (-?\d+)', part).groups())
            assert at == slot, '%s: the cursor is on place %d in row %d, where %s from place %d belongs' % (title, at, row, number is not None and name_of(memory, what, number), slot)
            picked = re.search(r'windowStackDepth:s2 *= (\d+).*?:s2 *= (-?\d+)', part)
            if picked and int(picked[1]) > DEPTH[where, what]:
                assert int(picked[2]) == number, '%s: row %d gives %d and not %s' % (title, row, int(picked[2]), name_of(memory, what, number))
                taken += 1
            if hand != 'own' and number is not None:
                seen = inside(read(OUT / ('%s.%d.png' % (title, row))))
                assert pictures.setdefault(slot, seen) == seen, '%s: row %d does not show %s' % (title, row, name_of(memory, what, number))
            elif hand == 'own' and (OUT / ('%s.%d.png' % (title, row))).exists():
                for other, seen in lines(memory, where, what, read(OUT / ('%s.%d.png' % (title, row))), top, len(rows), row):
                    slot = rows[other][0]
                    apart = sum(a != b for a, b in zip(pictures.setdefault(slot, seen), seen))
                    assert apart < 12, '%s: row %d of the picture at row %d is not place %d: %d dots' % (title, other, row, slot, apart)
                    shown.add(other)
        assert hand != 'own' or len(shown) >= len(rows) - (columns(what) == 1), '%s: %d of %d rows seen' % (title, len(shown), len(rows))
        for path in OUT.glob(title + '.*.png'):
            path.unlink()
        after = Memory(OUT / (title + '.ram'))
        assert after.lists() == memory.lists(), title + ': the lists of the game are others now'
        said.append('%s %d/%d' % (order, taken, len(rows)))
    return '%s, %s, %s: %s' % (where, what, hand, ', '.join(said))


def rows():
    wanted = [word for word in sys.argv[1:] if '-' in word]        # battle-arms-own: only that one
    jobs = [(where, what, hand) for where, what in LISTS for hand in ('own', 'buttons', 'finger') if not wanted or '%s-%s-%s' % (where, what, hand) in wanted]

    def one(job):
        try:
            return 1, one_list(job)
        except AssertionError as error:
            return 0, 'FAILS ' + str(error)

    told = list(POOL.map(one, jobs))
    print('\n'.join(text for _, text in told))
    assert all(good for good, _ in told), 'see above'
    return '%d lists, each row of each order' % len(jobs)


# ===== What is done with it =====


def shown_lines(title, start=''):
    return re.findall(r'play: (%s.*)' % start, (OUT / (title + '.log')).read_text())


def go(rows, slot, what):
    """by the buttons from the first row to that thing"""
    at = [row[0] for row in rows].index(slot)
    return 'press down\n' * (at // columns(what)) + ('press right\n' if at % columns(what) else '')


def to_first(rows, where, what):
    second = where == 'battle' and what != 'items'
    return 'poke %s+%d:2 = %d\nwait 6\n' % (window(where, what), CURSOR + 2 * second, rows[0][0])


# what is chosen: the list, the place in the game's list, and the buttons and the finger for whom
CHOICES = [('battle', 'items', 15), ('battle', 'arms', 5), ('battle', 'draws', 9), ('battle', 'spells', 40), ('menu', 'items', 0), ('menu', 'spells', 58), ('menu', 'gear', 5)]


def chosen():
    """something is chosen in every list, in the game's order and in every other one: the command, or what has become of the party, is the same"""
    def one(job):
        where, what, slot, hand, order = job
        memory = bases[where, what, 'own' if hand == 'own' else 'buttons']
        title = 'chosen-%s-%s-%s-%s' % (where, what, hand, order)
        rows = expected(memory, what, order)
        text = opening(where, what, hand != 'own').replace('press triangle', 'poke gameState+0x18:2 = 50\npoke gameState+0x4c:2 = 60\npress triangle')
        text += to_first(rows, where, what) + go(rows, slot, what)
        at = [row[0] for row in rows].index(slot)
        text += 'finger-lower line %d\nwait 16\n' % at if hand == 'finger' else 'press cross\nwait 4\n' + ('press cross\nwait 4\n' if what == 'items' or (where, what) == ('menu', 'spells') else '') + 'wait 12\n'
        if where == 'battle':
            who = dict(draws=1, spells=2).get(what, 0)
            cmd = 7808 + 272 + 472 * who
            text += 'press cross\nwait 6\nshow btlCtx@+%d:4 btlCtx@+%d:4\n' % (cmd, cmd + 4)
        else:
            text += ('' if what == 'gear' else 'press cross\n') + 'wait 40\nshow gameState+0x18:2 gameState+0x4c:2 gameState+0x38:2 gameState+0x88:2 gameState+%d:1\ndump $name.ram\nwait 4\n' % (0x274 + slot)
        play = OUT / (title + '.play')
        play.write_text(text + 'stop\n')
        lower.run(title, play, *(OWN if hand == 'own' else SMALL), '--%s-order=%s' % (OPTIONS[what], order), **FOUR)
        after = Memory(OUT / (title + '.ram')).lists() if where == 'menu' else b''
        return shown_lines(title, 'btlCtx' if where == 'battle' else 'gameState')[-1], after

    wheres = [(where, what, hand) for where, what, _ in CHOICES for hand in ('own', 'buttons')]
    bases = dict(zip(wheres, POOL.map(lambda job: base(*job), wheres)))
    jobs = [(where, what, slot, hand, order) for where, what, slot in CHOICES for hand in ('own', 'buttons', 'finger') for order in ORDERS[what]]
    found = dict(zip(jobs, POOL.map(one, jobs)))
    said = []
    for where, what, slot in CHOICES:
        some = {job: result for job, result in found.items() if job[:3] == (where, what, slot)}
        first = some[where, what, slot, 'own', 'game']
        for job, result in some.items():
            assert result == first, '%s: %s, and in the game\'s order %s' % ('-'.join(map(str, job)), result[0], first[0])
        if where == 'battle':
            number = {thing[0]: thing[1] for thing in things(bases[where, what, 'own'], what)}[slot]
            word = int(re.search(r'0x(\w+)', first[0])[1], 16)
            assert (word >> 8 & 0xFF, word >> 16 & 0xFF) == (number, slot), '%s: the command %08X is not number %d from place %d' % (what, word, number, slot)
        else:
            assert what == 'gear' or 'gameState+0x18:2 = 50 ' not in first[0], what + ': nobody has got better'
        said.append('%s %s' % (what, first[0]))
    return '%d ways\n    %s' % (len(jobs), '\n    '.join(said))


def write(title, text, *options, limit=200, **names):
    play = OUT / (title + '.play')
    play.write_text(text + 'stop\n')
    lower.run(title, play, *options, limit=limit, **dict(FOUR, **names))
    return shown_lines(title)


def numbers(line):
    return [int(number) for number in re.findall(r'= *(-?\d+) \(', line)]


def toggle():
    """the button and a finger go through the orders, what is marked stays marked, and the choice is there again after the program has ended"""
    def one(job):
        where, what, hand = job
        title = 'toggle-%s-%s-%s' % (where, what, hand)
        path = OUT / (title + '.ini')
        path.unlink(missing_ok=True)
        second, win = where == 'battle' and what != 'items', window(where, what)
        place = dict(items=15, arms=3, draws=9, spells=40, gear=6)[what]
        press = dict(own='press square', square='press square', triangle='press triangle', finger='finger-lower order')[hand]
        text = opening(where, what, hand != 'own') + 'poke %s+%d:2 = %d\nwait 8\n' % (win, CURSOR + 2 * second, place)
        look = 'show %s+%d:s2 %s+%d:s2 windowStackDepth:s2 %s\n' % (win, CURSOR + 2 * second, win, MODE, ' '.join('gameState+%d:4' % (0x174 + i * 4) for i in range(4)))
        for _ in range(len(ORDERS[what]) + 1):
            text += look + press + '\nwait 8\n'
        options = OWN if hand == 'own' else SMALL
        seen = write(title, text + look, *options, '--settings=%s' % path)
        lines_ = [numbers(line) for line in seen if line.startswith(win.split('+')[0])]
        assert len(lines_) == len(ORDERS[what]) + 2 and all(line == lines_[0] for line in lines_), '%s: %s' % (title, lines_)
        kept = re.search(r'^%sorder *= *(\w+)' % dict(spells='spell', items='item', draws='fastdraw', arms='arm', gear='gear')[what], path.read_text(), re.M)
        assert kept and kept[1] == ORDERS[what][1], '%s: the file has %s' % (title, kept and kept[0])       # once around, and one more
        return 1

    jobs = [(where, what, hand) for where, what in LISTS for hand in ('own', 'square', 'triangle', 'finger')]
    list(POOL.map(one, jobs))
    return '%d lists, with square, triangle and a finger; the settings file has the last one' % len(jobs)


def off():
    """without the setting the game's own windows are what they were to the dot, whatever has been chosen below, and square does nothing"""
    def one(options):
        title = 'off%d' % len(options)
        found = {}
        for where, what in LISTS:
            name = '%s-%s-%s' % (title, where, what)
            text = opening(where, what, False)
            for number, press in enumerate(('wait 8', 'press square\nwait 8', 'press down\nwait 8', 'press r2\nwait 8', 'hold triangle 8')):
                text += press + '\nshot $name.%d.png\nwait 1\n' % number
            write(name, text, '--main-menu=ingame', '--battle-menus=ingame', *options)
            for number in range(5):
                path = OUT / ('%s.%d.png' % (name, number))
                found[where, what, number] = path.read_bytes()
                path.unlink()
        return found

    plain, chosen_ = POOL.map(one, [(), ['--%s-order=name' % word for word in OPTIONS.values()]])
    for key in plain:
        assert plain[key] == chosen_[key], '%s, %s, picture %d is another one' % key
    return '%d pictures' % len(plain)


def trade():
    """two things change places in the game's order only; "Arrange" works in every one"""
    def one(job):
        hand, order = job
        title = 'trade-%s-%s' % job
        below, memory = hand != 'own', bases[hand != 'own']
        rows, win = expected(memory, 'items', order), window('menu', 'items')
        first, other = [row[0] for row in rows].index(0), [row[0] for row in rows].index(0) + 4
        look = 'show %s+%d:s2 gameState+0x174:1 gameState+0x274:1 gameState+%d:1 gameState+%d:1\n' % (win, MODE, 0x174 + rows[other][0], 0x274 + rows[other][0])
        text = opening('menu', 'items', below) + to_first(rows, 'menu', 'items') + go(rows, 0, 'items') + look
        if hand == 'finger':
            text += 'finger-lower trade\nwait 4\nshot-lower $name.png\nfinger-lower line %d 40\n' % first
            text += 'wait 8\n' if order != 'game' else 'finger-lower line %d\nwait 8\nfinger-lower line %d\nwait 8\n' % (first, other)
        else:
            text += 'press cross\nwait 4\n' + look + 'press down\npress down\nwait 4\n' + look + ('press cross\nwait 8\n' if order == 'game' else '')
        text += look + 'if %s+%d:2 == 101\npress circle\nwait 8\nend\npress circle\nwait 16\npress down\npress cross\nwait 20\ndump $name.ram\nwait 4\n' % (win, MODE)
        seen = [numbers(line) for line in write(title, text, *(OWN if hand == 'own' else SMALL), '--item-order=' + order) if line.startswith('mainMenu')]
        before, after = seen[0], seen[-1]
        if order == 'game':
            assert after == [100, before[3], before[4], before[1], before[2]], '%s: they have not changed places: %s' % (title, seen)
        else:
            assert after == before, '%s: they have changed places, or one is held: %s' % (title, seen)
            assert hand == 'finger' or seen[1][0] == 101 and seen[2][0] == 100, '%s: %s' % (title, seen)
        return Memory(OUT / (title + '.ram')).lists()

    bases = {below: base('menu', 'items', 'buttons' if below else 'own') for below in (False, True)}
    jobs = [(hand, order) for hand in ('own', 'buttons', 'finger') for order in ('game', 'name', 'amount')]
    arranged = dict(zip(jobs, POOL.map(one, jobs)))
    for job, lists in arranged.items():
        assert lists == arranged['own', 'game'], '%s, %s: "Arrange" gives something else' % job
    return 'in the order of the game; in another one whoever moves lets go; "Arrange" is the same from all of them'


CARD = Path('build/port/cards/wild-arms.14496.mcd')  # its second save stands before a seal
WHO_HAS = dict(arms=0, draws=1, spells=2)


def on_last(what):
    """for a list that has just opened: where the cursor is with a finger on "Last used", down from there, up again, up once more, and down"""
    win = window('battle', what)
    look = 'show %s+%d:s2\n' % (win, CURSOR + 2)
    return 'finger-lower last 0 40\nwait 6\n' + look + 'press down\nwait 6\n' + look + 'press up\nwait 6\n' + look + 'press up\nwait 6\n' + look + 'press down\nwait 6\n' + look


LEAVE = 'press circle\nwait 16\n'
SKILLS = 'hold up 6\npress up+cross\nwait 20\n'
DEFEND = 'hold right 6\npress right+cross\nwait 12\n'
FIGHT = 'menu\nwait 8\npress cross\nuntil ring == 3 max 20\nwait 8\n'


def last():
    """what each has used last: by a finger and by the buttons, in two orders; not what was taken back, nor what Auto Battle did; a save state has its own"""
    slots = dict(arms=3, draws=9, spells=58)

    def one(order):
        title = 'last-' + order
        memories = {what: bases[what] for what in slots}
        where = {what: [row[0] for row in expected(memories[what], what, order)] for what in slots}
        text = opening('battle', 'arms', True) + to_first(expected(memories['arms'], 'arms', order), 'battle', 'arms') + 'shot-lower $name-none.png\nshow battleMenuWindows+%d:s2\npress up\nwait 6\nshow battleMenuWindows+%d:s2\n' % ((WINDOW * 3 + 38,) * 2)
        for what, slot in slots.items():            # one each
            if what != 'arms':
                text += SKILLS
            text += to_first(expected(memories[what], what, order), 'battle', what) + go(expected(memories[what], what, order), slot, what)
            text += 'press cross\nwait 16\npress cross\nwait 12\n'
        text += FIGHT + 'state keep 0\nwait 8\n'
        for what in slots:                          # and what they have used
            text += SKILLS + 'say see %s\n' % what + on_last(what) + 'shot-lower $name-%s.png\n' % what + LEAVE + DEFEND
        text += FIGHT + SKILLS                      # Rudy takes one and backs out of it; then Auto Battle has one
        text += go([(slot,) for slot in where['arms']], 5, 'arms') + 'press cross\nwait 16\n' + LEAVE * 2 + DEFEND * 3
        text += 'poke gameState+0x42:1 = 1\n' + 'menu\nwait 8\npress cross\nwait 20\n'
        text += DEFEND * 2 + 'menu\npoke gameState+0x42:1 = 0\nwait 8\npress cross\nuntil ring == 3 max 30\nwait 8\n'
        text += SKILLS + 'say see arms\n' + on_last('arms')
        text += 'finger-lower last\nwait 16\nfinger-lower card 0\nwait 12\nshow btlCtx@+8080:4\n'         # a tap on it, and on whom
        text += SKILLS + 'finger-lower line 0\nwait 16\nfinger-lower back\nwait 16\nfinger-lower last\nwait 16\nfinger-lower card 0\nwait 12\nshow btlCtx@+8552:4\n' + DEFEND
        text += FIGHT + SKILLS + to_first(expected(memories['arms'], 'arms', order), 'battle', 'arms') + go([(slot,) for slot in where['arms']], 4, 'arms') + 'press cross\nwait 16\npress cross\nwait 12\n' + DEFEND * 2
        text += FIGHT + SKILLS + 'finger-lower last 0 40\nwait 6\nshow battleMenuWindows+%d:s2\n' % (WINDOW * 3 + 38)
        text += 'poke gameState+0x390:2 = 0\nwait 6\nshot-lower $name-dark.png\nshow windowStackDepth:s2\nfinger-lower last\nwait 16\nshow windowStackDepth:s2\n'     # it has no bullets now
        text += 'state take 0\nwait 20\n' + SKILLS + 'finger-lower last 0 40\nwait 6\nshow battleMenuWindows+%d:s2\n' % (WINDOW * 3 + 38)
        seen = write(title, text, *SMALL, *['--%s-order=%s' % (OPTIONS[what], order) for what in slots], limit=400)
        found = [numbers(line)[0] for line in seen if '= ' in line and not line.startswith('row')]
        assert found[0] == found[1], '%s: the button for up does something, and there is nothing yet: %s' % (title, found)
        want, at = [], 2
        for what in 'arms', 'draws', 'spells', 'arms':
            first = where[what][0]
            want.append([slots[what], first, slots[what], slots[what], first])
            assert found[at:at + 5] == want[-1], '%s, %s: the cursor is on %s, not on %s' % (title, what, found[at:at + 5], want[-1])
            at += 5
        cmds = [(cmd & 0xF, cmd >> 16 & 0xFF) for cmd in found[at:at + 2]]
        assert cmds == [(3, slots['arms']), (3, slots['draws'])], '%s: the commands %s' % (title, cmds)
        assert found[at + 2] == 4 and found[-1] == slots['arms'], '%s: after another one and a save state: %s' % (title, found[at + 2:])
        assert len(found) == at + 6 and found[at + 3] == found[at + 4], '%s: one without bullets was taken: %s' % (title, found[at + 2:])

    bases = dict(zip(slots, POOL.map(lambda what: base('battle', what, 'buttons'), slots)))
    list(POOL.map(one, ('game', 'name')))
    return 'an ARM, a Fast Draw and a spell'


def turns():
    """the lists of the three one after another, round and round: when one opens, the game still has the one before in memory"""
    def one(job):
        hand, order = job
        text = opening('menu', 'arms', hand != 'own').rsplit('press cross', 1)[0]
        text += ('press cross\nwait 20\npress circle\nwait 16\n' + ('press left\n' if hand != 'own' else 'press down\n')) * 7 + 'press circle\nwait 20\n' * 3
        text += 'let bring : battleMenuRing:s2\nbattle kind group\nmenu\nheal lasting\n' + (FIGHT.replace('ring', 'bring') + (SKILLS + LEAVE + DEFEND) * 3) * 2
        write('turns-%s-%s' % job, text, *(OWN if hand == 'own' else SMALL), *['--%s-order=%s' % (OPTIONS[what], order if order in ORDERS[what] else 'name') for what in OPTIONS])

    jobs = [(hand, order) for hand in ('own', 'buttons') for order in ('name', 'newest', 'cost', 'kind', 'power')]
    list(POOL.map(one, jobs))
    return '%d ways' % len(jobs)


def with_card(title, text, card, *options, **names):
    play = OUT / (title + '.play')
    play.write_text(text + 'stop\n')
    done = subprocess.run(['timeout', '300', lower.PROGRAM, '--headless', '--fast', '--skip-intro', '--log=sys', '--card1=%s' % card, '--card2=none',
                           '--play=%s,name=%s%s' % (play, OUT / title, ''.join(',%s=%s' % pair for pair in names.items())), *options], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = done.stdout.decode('latin1')
    (OUT / (title + '.log')).write_text(log)
    assert done.returncode == 0, '%s: exit %d, %s' % (title, done.returncode, re.findall(r'STOP.*|play: .*', log)[-1:])
    return shown_lines(title)


def kept():
    """things that came one after the other, and what was used, are there again after a save and a new start; without the file beside the card it begins with nothing"""
    card = OUT / 'kept.mcd'
    beside = Path(str(card) + '.maps')
    beside.unlink(missing_ok=True)
    shutil.copy(CARD, card)
    load = 'include port/tests/load.play\nwait 60\nlet ring : %s:s2\n'
    with_card('kept-before', load % 'mainMenuRing' + 'dump $name.ram\nwait 4\n', card, *SMALL, slot=1)
    memory = Memory(OUT / 'kept-before.ram')
    own = had(memory)['items']
    fresh = [number for number in range(1, 100) if number not in own and name_of(memory, 'items', number)][:3]
    assert len(fresh) == 3, 'this save has nearly everything'
    came = [fresh[1], fresh[2], fresh[0]]
    free = [slot for slot in range(256) if not memory.byte('gameState', 0x274 + slot)][-3:]
    text = load % 'battleMenuRing'
    for slot, item in zip(free, came):
        text += 'poke gameState+%d:1 = %d\npoke gameState+%d:1 = 1\nwait 8\n' % (0x174 + slot, item, 0x274 + slot)
    arms = [slot for slot in range(8) if memory.byte('gameState', 0x374 + slot * 6) != 0xFF]
    text += 'poke gameState+%d:2 = 5\n' % (0x378 + arms[-1] * 6)
    text += 'battle 1 1\nmenu\nheal lasting\n' + FIGHT + SKILLS + 'press down\n' * arms[-1] + 'press cross\nwait 16\npress cross\nwait 12\nlet i = 3\nloop 6\n    try health i 1\n    let i = i + 1\nend\nfight max 9000\nwait 60\ninclude port/tests/seal.play\n'
    with_card('kept-save', text, card, *SMALL, slot=1, to=3)
    assert beside.exists(), 'there is no file beside the card'

    def again(job):
        name, there, options = job
        copy = OUT / ('kept-%s.mcd' % name)
        shutil.copy(card, copy)
        if there:
            shutil.copy(beside, str(copy) + '.maps')
        else:
            Path(str(copy) + '.maps').unlink(missing_ok=True)
        win = window('menu', 'items')
        look = 'show %s+%d:s2\n' % (win, CURSOR)
        text = load % 'mainMenuRing' + 'press triangle\nuntil ring == 1 max 60\nwait 30\npress cross\nwait 20\n' + 'press l2\n' * 14 + 'press up\npress left\nwait 4\n' + look
        text += 'press right\n' + look + 'press left\npress down\n' + look + 'shot-lower $name-items.png\n' + 'press circle\nwait 20\n' * 3
        text += 'let bring : battleMenuRing:s2\nbattle 1 1\nmenu\nwait 8\npress cross\nuntil bring == 3 max 20\nwait 8\n' + SKILLS
        text += 'poke battleMenuWindows+%d:2 = 0\nwait 6\npress up\nwait 6\nshow battleMenuWindows+%d:s2\nshot-lower $name-last.png\n' % ((WINDOW * 3 + 38,) * 2)
        return [numbers(line)[0] for line in with_card('kept-' + name, text, copy, *SMALL, '--item-order=newest', *options, slot=3) if '= ' in line]

    with_file, without = POOL.map(again, (('with', True, ()), ('without', False, ())))
    assert with_file == free[::-1] + [arms[-1]], 'with the file: %s, and not %s' % (with_file, free[::-1] + [arms[-1]])
    assert without[3] == 0 and without[:3] != with_file[:3], 'without the file: %s' % without
    return 'three items, and an ARM; %d bytes beside the card' % beside.stat().st_size


CHECKS = [rows, chosen, toggle, off, trade, last, turns, kept]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    lower.OUT = OUT
    failed = 0
    for check in CHECKS:
        if sys.argv[1:] and not any(check.__name__.startswith(wanted) for wanted in sys.argv[1:]):
            continue
        try:
            print('%-14s ok    %s' % (check.__name__, check()), flush=True)
        except (AssertionError, KeyError) as error:
            failed += 1
            print('%-14s FAILS %s' % (check.__name__, error), flush=True)
    sys.exit(failed > 0)


if __name__ == '__main__':
    main()
