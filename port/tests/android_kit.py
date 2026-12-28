#!/usr/bin/env python3
"""android_kit.py -- the app for Android builds the game, without a device: its own Java and the very programs that are in it, arm64, run by qemu

    IMAGE=wildarms-apk ... port/tests/android_kit.py [new]        in the image wildarms-apk, after "make-setup.sh android" in wildarms-kit

A whole building, killed on its way and stopped, takes some 20 minutes that way; what it has made stays in build/port/android_kit/made-KIT, and the next runs with the same kit begin there
and take some minutes ("new": from the start again). Then: an update of the app, the way back to the older game, half a file, a game that does not run, a damaged app, no room.
port/tests/android/AppKit.java has the cases. The game that was built stays as build/port/android_kit/libgame.so, for port/tests/wasm.py. Memory and time are the device's own:
port/tests/android_build.py.
"""
import hashlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

OUT = Path('build/port/android_kit')
KIT = Path('build/port/setup/android')

made = OUT / ('made-' + hashlib.md5((KIT / 'assets/parts.txt').read_bytes()).hexdigest()[:10])
for old in OUT.glob('made-*'):
    if old != made or 'new' in sys.argv:
        shutil.rmtree(old)
OUT.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as temporary:
    folder = Path(temporary)
    subprocess.run(['javac', '-nowarn', '-d', folder / 'classes', 'port/tests/android/AppKit.java', 'port/android/app/Kit.java', 'port/android/app/Words.java'], check=True)
    done = subprocess.run(['timeout', '5400', 'java', '-cp', folder / 'classes', 'app.holmcross.AppKit', folder / 'app', (KIT / 'assets').resolve(), (KIT / 'programs').resolve(),
                           next(Path('disc').glob('*.bin')).resolve(), made.resolve()], env={'PATH': '/usr/bin:/bin', 'LANG': 'C.UTF-8'})       # no HOME, as in an app
    for library in (folder / 'app/games').glob('libgame-*.so'):
        shutil.copy(library, OUT / 'libgame.so')
    for log in (folder / 'app/games').glob('*.txt'):
        shutil.copy(log, OUT)
print('all right' if done.returncode == 0 else 'WRONG')
sys.exit(done.returncode)
