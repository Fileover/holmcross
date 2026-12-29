#!/usr/bin/env python3
"""lowerport.py -- the port's own pages on the second screen (port/sys/lowerport.c); some minutes with JOBS=4

    port/pk port/tests/lowerport.py [NAME...]

NAME picks checks by the start of their names; without one, all of them.

    pages       every page as pictures, at five sizes: look at them. Above, the picture of the game stands still meanwhile, the same dot for dot

    values      each value of each setting is chosen by a finger, and the file of the settings has it; and each setting is changed by the controller
    states      "Save", "Load", "Overwrite" and "Delete": two taps where something is lost, one does nothing. The page never writes the quick save, and the quick save
                never one of the player's own
    account     logging in with the drawn keyboard above, for who has no other
    desk        on a desktop (the image wildarms-test): name and password with a real keyboard, and the page below shows stars
    buttons     "Controller Config.": a place by a finger and a button by the controller, "Cancel", "Clear", "Reset"
    mods        a value from a long list, the switch, the order: mods.txt has them
    places      opened from the title, a map, the main menu and a battle, and back to where it was
    leaving     the second screen changes, goes and comes back with a page open, and "Main menu" is changed on the page itself

What it writes goes to build/port/lowerport/ (never into git).
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.path[:0] = ['port/tests', 'port/tools']
import achieve                                      # noqa: E402
import deck                                         # noqa: E402
import lower                                        # noqa: E402
from achieve_server import NAME, TOKEN, Server      # noqa: E402
from deck import PROGRAM                            # noqa: E402
from lower import POOL, THOR                        # noqa: E402
from owncard import own_card                        # noqa: E402

OUT = Path('build/port/lowerport')
lower.OUT = OUT
PLAYS = 'port/tests/lowerport/%s.play'
os.environ['PATH'] = achieve.STAND_IN + ':' + os.environ['PATH']        # its "curl"
os.environ['CURL_NOTES'] = str((OUT / 'curl').resolve())


def mods(folder):
    folder.mkdir(parents=True)
    text = 'name Everything there is to choose\nauthor A maker with a name\nversion 3\nabout %s\n' % ('What this is about, at some length. ' * 7)
    for k in range(9):
        text += 'heading Part %d\n' % (k // 6 + 1) if k % 6 == 0 else ''
        text += 'option Choice number %d\nhelp Help of number %d.%s\n' % (k + 1, k + 1, ' It goes on into a second line of help.' if k % 2 else '')
        text += ''.join('value %s\n' % word for word in (['None', 'The other one'] if k != 3 else ['Tune %d' % n for n in range(1, 25)]))
    for name, what in ('large', text), ('small', 'name Small\nswitch The only one\n'), ('wrong', 'name Wrong\nnonsense\n'):
        (folder / name).mkdir()
        (folder / name / 'mod.txt').write_text(what)
    shutil.copytree('port/mods/wild-arms-2-music', folder / 'wa2')
    return folder


def run(title, play, *options, size=None, server=None, **names):
    """a play with the second screen on, and a folder of its own for everything; its pictures stay there"""
    for old in OUT.glob(title + '-*.png'):
        old.unlink()
    home = OUT / (title + '.folder')
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    if server:
        (home / 'achievements.txt').write_text('name %s\nkey %s\n' % (NAME, TOKEN))
        options = ('--achievements', '--achievements-server=' + server.url, *options)
    return lower.run(title, play if '/' in str(play) else PLAYS % play, size or THOR, '--second-screen', '--settings=%s' % (home / 'settings.txt'), '--states=%s' % (home / 'states'), *options,
                     keep=True, **names)


SIZES = {'thor': '1240x1080', 'small': '640x480', 'large': '2160x1920', 'upright': '480x854', 'wide': '1920x1080'}


def pages():
    def one(size):
        title = 'pages-' + size
        server = Server()
        server.unlocked = {104: 1600000000, 102: 1700000000}
        shutil.rmtree(OUT / (title + '.mods'), ignore_errors=True)
        found = run(title, 'pages', '--mods=%s' % mods(OUT / (title + '.mods')), size='--second=' + SIZES[size], server=server)
        above = {name for name in found if name.startswith('above')}
        assert len(above) > 2, 'no pictures from above'
        differ = [name for name in above if found[name] != found['above']]
        assert not differ, '%s: above is something else at %s' % (size, differ)
        return len(found) - len(above)
    return '%s pages at %d sizes; look at build/port/lowerport/pages-*-lower.png' % (max(POOL.map(one, SIZES)), len(SIZES))


GROUPS = {'SCREEN': 3, 'FILTERS': 3, 'SECOND': 4, 'SOUND': 5, 'CONTROLLER': 6, 'MAP': 7, 'SETTINGS': 8}
NUMBERS = 'volume', 'brightness', 'contrast', 'saturation', 'gamma', 'temperature'
AWAY = 'secondscreen', 'mainmenu', 'language'       # with the first two the page itself goes; see "leaving". A language is there only with its disc: translation.py


def table():
    """group -> [(name, label, the texts of its values)], from the port's own table"""
    text = Path('port/sys/settings.c').read_text()
    found, texts = {}, {}
    for name, body in re.findall(r'^static const choice_t (\w+)\[\] = \{\n(.*?)^\};', text, re.M | re.S):
        texts[name] = re.findall(r'\{ "[^"]*", "([^"]*)"', body)
    for name, group, label, choices in re.findall(r'\.name = "(\w+)", \.page = PAGE_(\w+),.*?\.label = "([^"]+)".*?(?:\.choices = (\w+)|\.most|COLOUR_ROW)', text):
        found.setdefault(group, []).append((name, label, texts.get(choices, ['-', '+'])))
    return {group: found[group] for group in GROUPS}


def written(title):
    """name -> (value, all of its values) in the file of the settings"""
    text = (OUT / (title + '.folder') / 'settings.txt').read_text()
    return {name: (value, [word.strip() for word in words.split(',')]) for name, value, words in re.findall(r'^(\w+) = (\S+) *# (.*)$', text, re.M)}


def values():
    groups = table()

    def one(k):
        script = 'include port/tests/load.play\nwait 60\npress l3+r3\nwait 20\n'
        for group, options in groups.items():
            script += 'finger-lower row %d\nwait 8\n' % GROUPS[group]
            if group == 'FILTERS':                          # a page within that of the screen
                script += 'row Filters\nwait 6\nfinger-lower row 255\nwait 8\n'
            for name, label, texts in options:
                if name not in AWAY and not name.startswith('touch'):
                    script += 'row %s\nwait 6\n' % label
                    if k == 'controller':
                        script += 'press left\n' if name in ('volume', 'fieldzoom', 'worldzoom') else 'press right\n'
                    elif sorted(texts) == ['Off', 'On']:
                        script += 'finger-lower row 255\n' if k == 1 else ''          # a switch is the whole row
                    elif k < len(texts):
                        script += 'finger-lower value %d\n' % (0xFF00 + k)
                    script += 'wait 6\n'
            script += 'finger-lower leave\nwait 8\n' * (2 if group == 'FILTERS' else 1)
        path = OUT / ('values-%s.play' % k)
        path.write_text(script + 'finger-lower leave\nwait 30\nstop\n')
        run('values-%s' % k, path)
        return written('values-%s' % k)

    runs = dict(zip([0, 1, 2, 3, 4, 5, 6, 'controller'], POOL.map(one, [0, 1, 2, 3, 4, 5, 6, 'controller'])))
    count = 0
    for options in groups.values():
        for name, _, texts in options:
            if name in AWAY or name.startswith('touch') or name in NUMBERS:
                continue
            words = next((of[name][1] for of in runs.values() if name in of), None)
            assert words, name + ': nothing changes it'
            assert name in runs['controller'], name + ': the controller does not change it'
            got = [runs[k].get(name, ('its default',))[0] for k in range(min(len(words), 7))]
            if sorted(texts) == ['Off', 'On']:
                assert got[0] == 'its default' and got[1] in words, '%s: %s' % (name, got)
                count += 2
                continue
            wrong = [(want, have) for want, have in zip(words, got) if have not in (want, 'its default')]
            assert not wrong and got.count('its default') < 2, '%s: %s and not %s' % (name, got, words)
            count += len(words)
    assert runs[0]['volume'][0] != runs['controller'].get('volume', '10')[0] or runs[0]['volume'][0] == '9', runs[0]['volume']
    for name in NUMBERS[1:]:
        got = [runs[k].get(name, ('its default',))[0] for k in (0, 1, 'controller', 2)]
        assert got == ['-1', '+1', '+1', 'its default'], '%s: %s' % (name, got)
        count += 2
    return '%d values of %d settings' % (count, sum(map(len, groups.values())))


def states():
    def files(title):
        return {path.name: path.read_bytes() for path in sorted((OUT / (title + '.folder') / 'states').glob('*.wastate'))}
    run('states-kept', 'states', slot=0, deletes=0)
    kept = files('states-kept')
    assert len(kept) == 2 and 'quick.wastate' in kept, sorted(kept)
    run('states-gone', 'states', slot=0, deletes=1)
    assert not files('states-gone'), sorted(files('states-gone'))
    log = (OUT / 'states-kept.log').read_text()
    assert len(re.findall(r'quick: Quick saved', log)) == 1, 'the quick save was written from the page'
    assert len(re.findall(r'quick: Quick loaded', log)) == 0, log
    return 'one kept beside the quick save; all deleted'


def account():
    script = OUT / 'account-typing.play'
    script.write_text(achieve.typing(NAME) + achieve.typing(achieve.PASSWORD) + 'wait 20\n')
    server = Server()
    found = run('account', 'account', '--achievements', '--achievements-server=' + server.url)
    assert [fields.get('p') for fields in server.of('login2')] == [achieve.PASSWORD], 'the password did not arrive'
    assert achieve.PASSWORD not in (OUT / 'account.log').read_text(), 'the password is in the log'
    assert found['keys'] != found['above'], 'no keyboard above'
    return 'logged in'


def desk():
    if not shutil.which('xdotool'):
        return 'left out: this image has no desktop'
    screen, server = deck.Desktop(38), Server()
    home, copy = OUT / 'desk.folder', OUT / 'desk.mcd'
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    own_card(lower.BEST, copy)
    play = OUT / 'desk.play'
    play.write_text('include port/tests/load.play\nwait 60\npress l3+r3\nwait 20\nfinger-lower row 9\nwait 20\nfinger-lower row 1\nwait 60\nsay ready\n'
                    'wait 240\nshot-lower $name-name-lower.png\nshot $name-name.png\nfinger-lower deed 1\nwait 60\nsay ready\nwait 240\n'
                    'shot-lower $name-word-lower.png\nfinger-lower deed 1\nwait 200\nshot-lower $name-in-lower.png\nstop\n')
    game = subprocess.Popen(['timeout', '60', PROGRAM, '--skip-intro', '--log=sys,pad', '--card1=%s' % copy, '--card2=none', '--second=1240x1080', '--second-screen',
                             '--settings=%s' % (home / 'settings.txt'), '--achievements', '--achievements-server=' + server.url, '--play=%s,slot=0,name=%s' % (play, OUT / 'desk')],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=dict(os.environ, **screen.env, SDL_VIDEODRIVER='x11', SDL_AUDIODRIVER='dummy'))
    log, texts = '', [NAME, achieve.PASSWORD]
    try:
        for line in game.stdout:
            log += line.decode('latin1')
            if 'ready' in line.decode('latin1') and texts:
                screen.do('xdotool', 'type', '--delay', '40', texts.pop(0))
    finally:
        game.kill()
        screen.close()
        copy.unlink()
    (OUT / 'desk.log').write_text(log)
    got = [(fields.get('u'), fields.get('p')) for fields in server.of('login2')]
    assert got == [(NAME, achieve.PASSWORD)], 'what arrived: %s' % got
    assert achieve.PASSWORD not in log and NAME + '\n' not in log, 'the log has what was typed'
    return 'look at desk-*-lower.png'


def buttons():
    found = run('buttons', 'buttons', '--log=all')
    same = lambda a, b: found[a + '-lower'] == found[b + '-lower']      # noqa: E731
    assert not same('first', 'waits') and not same('waits', 'set') and not same('set', 'cancelled'), 'nothing is to be seen'
    assert same('cancelled', 'same'), 'after "Cancel" a button got the place'
    assert not same('cleared', 'again') and found['above'] == found['above2'], 'above'
    return 'look at buttons-*-lower.png'


def mod_file(title):
    return (OUT / (title + '.folder') / 'mods.txt').read_text()


def mods_():
    shutil.rmtree(OUT / 'mods.mods', ignore_errors=True)
    run('mods', 'mods', '--mods=%s' % mods(OUT / 'mods.mods'))
    text = mod_file('mods')
    order = re.findall(r'^(on|off|wrong) (\S+)', text, re.M)
    assert order == [('off', 'small'), ('on', 'large'), ('on', 'wa2'), ('wrong', 'wrong')], order
    chosen = sorted(re.findall(r'choice (.*?) = (.*)', text))
    assert chosen == [('Choice number 1', 'The other one'), ('Choice number 4', 'Tune 13')], chosen
    return ', '.join('%s: %s' % one for one in chosen)


def places():
    found = run('places', 'places', **lower.ONE)
    assert found['battleback-lower'] == found['battleend-lower'], 'the battle is not as before'
    return 'look at places-*.png'


def leaving():
    found = run('leaving', 'leaving')
    for name in 'back', 'second', 'on':
        assert found[name] == found['above'], '%s: there is a page above' % name
    for name in 'gone', 'ingame', 'off':
        assert found[name] != found['above'], '%s: there is no page above' % name
    return 'look at leaving-*.png'


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    checks = {name.rstrip('_'): value for name, value in list(globals().items()) if callable(value) and name != 'mods' and name.rstrip('_') in re.findall(r'^    (\w+)   +\S', __doc__, re.M)}
    wanted = sys.argv[1:]
    failed = 0
    for name, check in checks.items():
        if not wanted or any(name.startswith(want) for want in wanted):
            try:
                print('%-12s ok      %s' % (name, check() or ''), flush=True)
            except AssertionError as error:
                failed = 1
                print('%-12s WRONG   %s' % (name, error), flush=True)
    sys.exit(failed)
