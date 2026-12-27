#!/usr/bin/env python3
"""android_build.py -- the app builds the game on a real device: does it, in what time, and with how much memory and disk; two minutes on the AYN Thor, more on slower ones

    IMAGE=wildarms-apk ... port/tests/android_build.py [plain] [keep]       after "make-apk.sh kittest", with adb connected (port/android/thor.sh)
    MINE=1 ... port/tests/android_build.py                                  although somebody seems to be using the device (thor.sh busy)

The app that it installs is one beside the player's own, by another name ("Holmcross Test", app.holmcross.kittest), with a folder, saves and settings of its own. Of the player's app only
the disc image is read, when there is one, for a copy; without it the one in disc/ is sent. At the end the test app is taken away with all that is in it; "keep" leaves it there.

What it does: starts the app, which begins to build by itself. On the way the building is killed, as Android does it for want of memory (it has to go on by itself, with half as much at
a time); the app is ended whole (the next start has to go on where it was); and it is left for the start screen for a minute (it has to go on meanwhile). "plain" does none of these: for
the time that a player waits. Then the game has to come by itself. At last it takes the game for one of an older version: the page has to offer that and the new building, and play it.

It says "PASS" or "FAIL" at the end, and what it has measured; all of it, with pictures and the log of the building, is in build/android/device/build/.
"""
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, 'port/tests')
import android_device as device                     # noqa: E402
from android_device import adb, key, on_page, ours, shell, texts, wait       # noqa: E402

PLAYERS = 'app.holmcross'
APP = device.APP = 'app.holmcross.kittest'
THERE = device.THERE = '/sdcard/Android/data/%s/files' % APP
APK = 'build/android/kittest.apk'
OUT = device.OUT = Path('build/android/device/build')
BYTES = 637163856
bad = 0
measured = []


def say(good, text):
    global bad
    bad += not good
    print('%-5s %s' % ('ok' if good else 'WRONG', text), flush=True)
    return good


def note(text):
    measured.append(text)
    print('      ' + text, flush=True)


def launch():
    shell('am start -W -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n %s/app.holmcross.Holmcross' % APP)
    time.sleep(1)
    ours()


def inside(line):
    """in the app's inner folder, as the app itself"""
    return shell("run-as %s sh -c '%s'" % (APP, line))


# ===== What is measured while it builds =====

class Look:
    """the device now: one question for all of it, for each takes a while over Wi-Fi"""
    def __init__(self):
        text = shell("run-as %s sh -c 'wc -l < files/building/done.txt; echo =/=; pidof libsetup.so; echo =/=; cat /proc/[0-9]*/smaps_rollup; echo =/=; ls files/games; echo =/=; du -sm files; echo =/=' 2>/dev/null; "
                     " grep MemAvailable /proc/meminfo; df -k /data | tail -1; dumpsys battery | grep temperature; dumpsys thermalservice | grep -m1 'Thermal Status'" % APP)
        done, pid, memory, games, disk, rest = (text.split('=/=') + [''] * 6)[:6] if text.count('=/=') > 4 else [''] * 5 + [text]
        number = re.search(r'\d+', done)
        self.at = time.monotonic()
        self.done = int(number[0]) if number else 0
        self.pid = pid.strip()
        sizes = [int(n) // 1024 for n in re.findall(r'^Pss:\s+(\d+)', memory, re.M)]
        self.used, self.largest, self.programs = sum(sizes), max(sizes, default=0), len(sizes)
        self.library = (re.findall(r'libgame-\w+\.so', games) or [''])[0]
        self.disk = int((re.findall(r'^(\d+)', disk.strip()) or [0])[0])
        self.free = int((re.findall(r'MemAvailable:\s+(\d+)', rest) or [0])[0]) // 1024
        self.room = int((re.findall(r'(\d+)\s+\d+%', rest) or [0])[0]) // 1024
        self.warmth = int((re.findall(r'temperature: (\d+)', rest) or [0])[0]) / 10
        self.hot = (re.findall(r'Thermal Status: (\d)', rest) or ['?'])[0]


looks = []


def look():
    now = Look()
    looks.append(now)
    if len(looks) % 10 == 1:
        print('      %4d files, %4d MB used by %2d programs, %5d MB of memory free, battery %.1f degrees' % (now.done, now.used, now.programs, now.free, now.warmth), flush=True)
    return now


def until(what, test, limit):
    """looks on until it is so"""
    end = time.monotonic() + limit
    while True:
        now = look()
        if test(now):
            return now
        if time.monotonic() > end:
            say(False, 'not within %d s: %s' % (limit, what))
            raise SystemExit
        if not now.pid and any('has not been built' in t for t in texts()):
            say(False, 'the building has failed: ' + ' | '.join(texts()))
            raise SystemExit
        time.sleep(2)


# ===== The steps =====

def prepare():
    say('Success' in adb('install', '-r', APK, limit=600), 'the app is installed; it lies beside the player\'s own')
    began = time.monotonic()
    launch()
    on_page('Choose the disc image')
    device.picture('1-start')
    say(True, 'its first page asks for the disc image')
    shell('am force-stop ' + APP)
    found = shell('ls /sdcard/Android/data/%s/files/disc/*.bin 2>/dev/null' % PLAYERS).splitlines()
    if found and shell("stat -c %%s '%s'" % found[0]) == str(BYTES):
        shell("cp '%s' %s/disc/disc.bin" % (found[0], THERE), limit=600)
    else:
        adb('push', str(next(Path('disc').glob('*.bin'))), THERE + '/disc/disc.bin', limit=3600)
    shell('chmod 644 %s/disc/disc.bin' % THERE)
    say(shell('stat -c %%s %s/disc/disc.bin' % THERE) == str(BYTES), 'the disc image is there (%d s)' % (time.monotonic() - began))


def building():
    """its page is in front: Android cannot be asked for the words on it, for they never stand still"""
    wait('the building and its page', lambda: Look().pid and '.Holmcross' in device.front(), 40)


def disturb():
    now = until('60 files', lambda n: n.done >= 60, 1200)
    for signal in (9, 11):                          # the second for a device that does not allow the first
        inside('kill -%d %s' % (signal, now.pid))
        time.sleep(1)
        if Look().pid != now.pid:
            break
    after = until('another one after the first was killed', lambda n: n.pid and n.pid != now.pid and n.done > now.done, 300)
    say(True, 'killed at %d files: it goes on by itself (now %d)' % (now.done, after.done))
    now = until('200 files', lambda n: n.done >= 200, 1800)
    shell('am force-stop ' + APP)
    time.sleep(3)
    say(not Look().pid, 'the app is ended whole at %d files, and nothing of it goes on' % now.done)
    launch()
    after = until('it goes on after a new start', lambda n: n.pid and n.done > now.done, 300)
    say(after.done >= now.done, 'started again, it goes on where it was (now %d)' % after.done)
    now = until('300 files', lambda n: n.done >= 300 or n.library, 1800)
    key('KEYCODE_HOME')
    time.sleep(60)
    after = look()                                  # a fast device is through with it by then
    say(after.library or after.pid == now.pid and after.done > now.done, 'a minute behind the start screen: %d files before, %s after' % (now.done, 'all' if after.library else after.done))
    launch()


def build(isPlain):
    before = Look()
    note('before: %d MB of memory free, %d MB of the disk, battery %.1f degrees' % (before.free, before.room, before.warmth))
    began = time.monotonic()
    launch()
    building()
    say(True, 'with the disc image there it begins to build by itself')
    until('the first file', lambda n: n.done >= 5, 600)
    device.picture('2-building')
    if not isPlain:
        disturb()
    now = until('the game', lambda n: n.library, 5400)
    seconds = time.monotonic() - began
    say(True, 'the game is built, tried out and there: ' + now.library)
    note('it took %d:%02d%s' % (seconds // 60, seconds % 60, '' if isPlain else ', with the disturbances (without: "plain")'))
    note('memory: at most %d MB used by at most %d programs of ours, at most %d MB by one; at the least %d MB free' %
         (max(n.used for n in looks), max(n.programs for n in looks), max(n.largest for n in looks), min(n.free for n in looks)))
    note('disk: at most %d MB in the app\'s inner folder, %d MB now; the app itself: %s' %
         (max(n.disk for n in looks), Look().disk, shell('du -sm $(dirname $(pm path %s | sed s/package://)) 2>/dev/null' % APP).split('\t')[0] + ' MB'))
    note('battery at most %.1f degrees; Android\'s own word for the warmth at most %s (0: none, 3: severe)' % (max(n.warmth for n in looks), max(n.hot for n in looks)))
    log = inside('cat files/games/setup-log.txt')
    (OUT / 'setup-log.txt').write_text(log)
    for line in re.findall(r'^(?:== .* s\)|\d+ processors.*|at the least .*|DONE .*|\d+ pictures are.*)$', log, re.M):
        note(line)


def played():
    """the game's own word that it runs"""
    log = shell('cat %s/wildarms/log.txt 2>/dev/null' % THERE)
    return device.game() and '.Game' in device.front() and log


def play():
    wait('the game by itself', played, 60)
    time.sleep(25)
    say(bool(played()), 'the game has come by itself, and runs after 25 s')
    device.picture('3-game')
    (OUT / 'log.txt').write_text(played() or '')
    here = Path('build/port/android_kit/libgame.so')
    name = inside('ls files/games').split('libgame-')[1].split('.so')[0]
    if here.exists():
        there = inside('md5sum files/games/libgame-%s.so' % name).split()[0]
        same = subprocess.run(['md5sum', here], stdout=subprocess.PIPE, text=True).stdout.split()[0] == there
        note('the game is %s the one that android_kit.py has built on a computer' % ('byte for byte' if same else 'another than'))
    return name


def older(name):
    shell('am force-stop ' + APP)
    inside('mv files/games/libgame-%s.so files/games/libgame-0123456789.so' % name)
    launch()
    on_page('There is a newer version')
    device.picture('4-update')
    say(not Look().pid, 'with an older game there it asks before it builds')
    device.choose('Play the older version')
    wait('the older game', played, 60)
    time.sleep(10)
    say(bool(played()), 'and plays the older one')


def main():
    words = sys.argv[1:]
    assert not set(words) - {'plain', 'keep'}, 'plain, keep'
    if not device.os.environ.get('MINE'):
        busy = subprocess.run([device.THOR, 'busy'], stdout=subprocess.PIPE)
        if busy.returncode == 0:
            sys.exit('left alone: ' + busy.stdout.decode().strip())
    OUT.mkdir(parents=True, exist_ok=True)
    for _ in range(6):
        adb('connect', device.DEVICE)
        if adb('get-state') == 'device':
            break
        time.sleep(3)
    else:
        sys.exit('the device does not answer: thor.sh connect')
    if shell('pidof %s:game' % PLAYERS):
        sys.exit('left alone: the player\'s own game is open')
    room = Look().room
    if room < 3000:
        sys.exit('only %d MB are free on the device; 3000 are wanted' % room)
    device.awake.set()
    device.threading.Thread(target=device.keep_awake, daemon=True).start()
    time.sleep(2)
    try:
        prepare()
        build('plain' in words)
        older(play())
    except (AssertionError, subprocess.SubprocessError) as wrong:
        say(False, str(wrong).replace(device.DEVICE, 'DEVICE'))
    except SystemExit:
        pass
    finally:
        if bad:
            device.picture('wrong')
            (OUT / 'wrong-page.txt').write_text('\n'.join(texts()))
            (OUT / 'wrong-building.txt').write_text(inside('tail -c 60000 files/building/log.txt'))
            (OUT / 'wrong-logcat.txt').write_text(shell('logcat -d -v time | grep -i "holmcross\\|avc: *denied\\|lowmemorykiller\\|phantom" | tail -400'))
            (OUT / 'wrong-ends.txt').write_text(shell('dumpsys activity exit-info ' + APP))
        device.awake.clear()
        key('KEYCODE_HOME')
        shell('am force-stop ' + APP)
        if 'keep' not in words:
            adb('uninstall', APP)
        ours()
    print('\nmeasured:\n  ' + '\n  '.join(measured))
    (OUT / 'measured.txt').write_text('\n'.join(measured) + '\n')
    print('FAIL: %d wrong' % bad if bad else 'PASS')
    sys.exit(bad != 0)


if __name__ == '__main__':
    main()
