"""trailer.py -- puts the trailer together: "make.py trailer", see there; what is in it says trailer_script.py

A shot is made of films of the game (RUNS), each played once and kept without a loss in build/port/media/trailer/, and of a layer over them with all that is
written. The layer is drawn here, picture by picture, with the letters and the window of the game, which are read from the player's own disc as the program does
(port/sys/setmenu.c). ffmpeg lays both on each other in one pass and makes of it a piece of the film at 3840 x 2160 and one of half that; the pieces are then only
put behind each other. So after a change of a line only its shot is made again.

Everything is laid out in dots of 1920 x 1080, twice as large in the larger film: a dot of the console's is 9 of the larger film's where a picture is as wide as the
film, 6 in a frame and 4 beside another one.

The sound is the music, from one bar to another, and below it the sounds of the game: the films are played with a mod that is silence for every tune (SILENT).
"""
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import wave
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw

import make
import scenes
import trailer_script as script

WORK = Path('build/port/media/trailer')
OUT = make.OUT / 'trailer'
W, H = 1920, 1080
STEP, LETTER_H = 7, 12                              # of the game's letters, in its dots
SMALL = 5                                           # how large the lines below a heading are, which itself is 9
WHITE, YELLOW = 1, 4
FADE = 10                                           # pictures in which a window comes or goes
SECOND = 60000 / 1001


# ===== The game's letters and window =====

@lru_cache(None)
def art():
    """the letters, the window's sheet and their colours, out of SY0.BIN"""
    file = next(Path('extracted').rglob('SY0.BIN')).read_bytes()
    places = [struct.unpack_from('<I', file, 4 * i)[0] - 0x80164000 for i in range(3)]

    def unpack(at, size):                           # flag bytes, each bit for a byte as it is or for a repetition of what went before
        ring, to, done, flags = bytearray(4096), 0xFEE, bytearray(), 0
        at += 4
        while len(done) < size:
            flags >>= 1
            if not flags & 0x100:
                flags = file[at] | 0xFF00
                at += 1
            if flags & 1:
                some, at = [file[at]], at + 1
                for b in some:
                    done.append(b)
                    ring[to % 4096] = b
                    to += 1
            else:
                place, length = file[at] | (file[at + 1] & 0xF0) << 4, (file[at + 1] & 15) + 3
                at += 2
                for i in range(length):
                    b = ring[(place + i) % 4096]
                    done.append(b)
                    ring[to % 4096] = b
                    to += 1
        return [n for b in done[:size] for n in (b & 15, b >> 4)]

    def colours(at):
        found = struct.unpack_from('<16H', file, places[0] + at)
        wide = [[(c >> s & 31) << 3 | (c >> s & 31) >> 2 for s in (0, 5, 10)] for c in found]
        return [(*rgb, 255 if c else 0) for c, rgb in zip(found, wide)]

    return unpack(places[1], 128 * 256), unpack(places[2], 128 * 256), colours


@lru_cache(None)
def letters(text, colour, by):
    """a line of the game's letters, a dot of them as by x by"""
    sheet, _, colours = art()
    row = colours((15 - colour) * 32)
    im = Image.new('RGBA', (len(text) * STEP + 1, LETTER_H))
    for n, letter in enumerate(text):
        c = ord(letter)
        for y in range(LETTER_H):
            for x in range(8):
                dot = row[sheet[(c // 32 * 16 + y) * 256 + c % 32 * 8 + x]]
                if dot[3]:
                    im.putpixel((n * STEP + x, y), dot)
    return im.resize((im.width * by, im.height * by), Image.NEAREST)


@lru_cache(None)
def frame(wide, high, by=6):
    """the game's window, so many of its dots wide and high: 32 x 32 dots, 8 of them border on each side, the middle again and again"""
    _, sheet, colours = art()
    row = colours(0x200)
    place = lambda at, size: at if at < 8 else at - size + 32 if at >= size - 8 else 8 + (at - 8) % 16        # noqa: E731
    im = Image.new('RGBA', (wide, high))
    im.putdata([row[sheet[(8 + place(y, high)) * 256 + 8 + place(x, wide)]] for y in range(high) for x in range(wide)])
    return im.resize((wide * by, high * by), Image.NEAREST)


def shaded(im, by=6, deep=5):
    """with the shadow that the game's windows have to the right and below"""
    to = Image.new('RGBA', (im.width + deep * by, im.height + deep * by))
    for i in range(deep):
        ImageDraw.Draw(to).rectangle((deep * by, deep * by, im.width + (deep - i) * by - 1, im.height + (deep - i) * by - 1), fill=(0, 0, 0, 45 * (i + 1)))
    to.paste(im, (0, 0), im)
    return to


@lru_cache(None)
def window(text):
    """a heading, and what stands below it on lines of its own, smaller"""
    heading, *lines = text.split('\n')
    wide, high = size_of(text)
    im = frame(wide // 6, high // 6).copy()
    im.alpha_composite(letters(heading, YELLOW, 9), (60, 40))
    for i, line in enumerate(lines):
        im.alpha_composite(letters(line, WHITE, SMALL), (60, 160 + 66 * i))
    return shaded(im)


def size_of(text):
    heading, *lines = text.split('\n')
    wide = STEP * max(9 * len(heading), *(SMALL * len(line) for line in lines), 0) + 120
    return -(-wide // 6) * 6, 180 + 66 * len(lines)


@lru_cache(None)
def label(text, boxed):
    words = letters(text, WHITE, 6)
    if not boxed:
        return words
    im = frame(len(text) * STEP + 21, 22).copy()
    im.alpha_composite(words, (66, 33))
    return shaded(im)


@lru_cache(None)
def logo(wide):
    """the port's name in stone, as on its icon"""
    maker, file = Path('port/tools/makeicon.py'), WORK / ('logo-%d.png' % wide)
    if not file.exists() or file.stat().st_mtime < maker.stat().st_mtime:
        subprocess.run([sys.executable, maker, '--line', str(wide), file], check=True)
    return Image.open(file).convert('RGBA')


# ===== Where the pictures are =====

# x, y, w, h of each picture of a shot, in 1920 x 1080
PLACES = {
    'full': [(0, 0, W, H)],
    'sweep': [(0, 0, W, H), (0, 0, W, H)],
    'framed': [(318, 34, 1284, 720)],
    'shapes': [(0, 34, W, 720)],                    # one after the other, each as wide as it is, in a frame that follows
    'pair': [(64, 190, 856, 480), (1000, 190, 856, 480)],
    'screens': [(1012, 24, 856, 480), (1130, 520, 620, 540)],
}
TEXT_Y = 834


@lru_cache(None)
def ground(layout, wide=0):
    """what is around the pictures: the inside of the game's window, dark, and the border of one around each picture; wide: of the one that "shapes" shows"""
    if layout in ('full', 'sweep'):
        return Image.new('RGBA', (W, H))
    _, sheet, colours = art()
    row = colours(0x200)
    tile = Image.new('RGBA', (16, 16))
    tile.putdata([tuple(c * 45 // 100 for c in row[sheet[(16 + y) * 256 + 16 + x]][:3]) + (255,) for y in range(16) for x in range(16)])
    tile = tile.resize((96, 96), Image.NEAREST)
    im = Image.new('RGBA', (W, H))
    for x in range(0, W, 96):
        for y in range(0, H, 96):
            im.paste(tile, (x, y))
    for x, y, w, h in [((W - wide) // 2, 34, wide, 720)] if wide else PLACES[layout]:
        rim = 24 if layout != 'screens' else 6
        if layout == 'screens':
            ImageDraw.Draw(im).rectangle((x - 12, y - 12, x + w + 11, y + h + 11), fill=(10, 10, 12, 255), outline=(70, 72, 80, 255), width=3)
        else:
            im.alpha_composite(shaded(frame(-(-(w + 2 * rim) // 6), (h + 2 * rim) // 6)), (x - rim, y - rim))
        im.paste((0, 0, 0, 0), (x, y, x + w, y + h))
    return im


# ===== The layer =====

def steps(n, start, end, slow=1):
    """how much of a window is there, 0 to FADE; slow: it takes so many times as long to come"""
    return max(0, min(FADE, (n - start) // slow, end - n))


class Layer:
    """what is written over a shot; picture(n) gives it as bytes, RGBA"""

    def __init__(self, shot):
        self.shot, self.made = shot, {}

    def state(self, n):
        """what picture n looks like, in a few numbers; equal ones have the same picture"""
        s = self.shot
        parts = []
        for t in s.texts:
            parts.append(steps(n, t.start, t.end))
        for t in s.labels:
            parts.append(steps(n, t.start, t.end, t.slow))
        fade = 0
        if s.fade_in and n < s.fade_in:
            fade = 255 - 255 * n // s.fade_in
        if s.fade_out and n >= s.frames - s.fade_out:
            fade = 255 * (n - s.frames + s.fade_out + 1) // s.fade_out
        opened = divider = -1
        if s.opens:
            at = max(0, min(1, (n - s.opens[0]) / s.opens[1]))
            opened = round((at * at * (3 - 2 * at)) * 240)
        if s.layout == 'sweep':
            divider = s.divider(n)
        return tuple(parts), fade, opened, divider, s.shape(n)

    def picture(self, n):
        state = self.state(n)
        if state not in self.made:
            if len(self.made) > 40:
                self.made.clear()
            self.made = {state: self.draw(*state).tobytes()}
        return self.made[state]

    def draw(self, parts, fade, opened, divider, wide):
        s = self.shot
        im = ground(s.layout, wide).copy()
        draw = ImageDraw.Draw(im)
        if s.dim:
            draw.rectangle((0, 0, W, H), fill=(0, 0, 0, s.dim))
        if opened >= 0:                             # the black of the original goes away to all sides
            x, y = 240 - opened, round((240 - opened) * 36 / 240)
            for box in (0, 0, x - 1, H), (W - x, 0, W, H), (0, 0, W, y - 1), (0, H - y, W, H):
                if box[2] > box[0] and box[3] > box[1]:
                    draw.rectangle(box, fill=(0, 0, 0, 255))
        if divider >= 0:
            draw.rectangle((divider - 3, 0, divider + 2, H), fill=(240, 240, 240, 255))
        for t, much in zip(s.texts, parts):
            if much:
                self.put(im, window(t.heading), t.x, t.y, much)
        for t, much in zip(s.labels, parts[len(s.texts):]):
            if much:
                self.put(im, logo(t.logo) if t.logo else label(t.text, t.boxed), t.x, t.y, much)
        if fade:
            im.alpha_composite(Image.new('RGBA', (W, H), (0, 0, 0, fade)))
        return im

    @staticmethod
    def put(im, what, x, y, much):
        if much < FADE:
            what = what.copy()
            what.putalpha(what.getchannel('A').point(lambda v: v * much // FADE))
        if x is None:                               # in the middle
            x = (W - what.width) // 2
        im.alpha_composite(what, (x, y))


# ===== The shots =====

class Text:
    """a window with a heading, below the picture, or beside two screens"""

    def __init__(self, heading, start, end, layout):
        self.heading, self.start, self.end = heading, start, end
        wide, high = size_of(heading)
        room = PLACES[layout][0][0] if layout == 'screens' else W
        assert wide <= room - 40, 'too long: %s' % heading
        self.x, self.y = (room - wide) // 2, (H - high) // 2 if layout == 'screens' else TEXT_Y - (high - 180) * 3 // 4


class Label:
    def __init__(self, text, x, y, start=0, end=1 << 30, boxed=0, logo=0, slow=1):
        self.text, self.x, self.y, self.start, self.end, self.boxed, self.logo, self.slow = \
            text, x, y, start - FADE if start == 0 else start, end, boxed, logo, slow


class Shot:
    """one of trailer_script.py's, with its times in pictures"""

    def __init__(self, begin, end, bars, layout, pictures, texts=(), labels=(), sound=0, slow=1, dim=0, fade_in=0, fade_out=0, opens=None, sweep=(), crop=None, loud=1.0):
        self.begin, self.frames, self.layout, self.pictures = begin, end - begin, layout, pictures
        self.sound, self.slow, self.dim, self.fade_in, self.fade_out, self.opens, self.sweep, self.crop, self.loud = \
            sound, slow, dim, fade_in, fade_out, opens, sweep, crop, loud
        at = lambda bar: round(bar * script.BAR * SECOND)                   # noqa: E731
        self.texts = []
        for one in texts:                           # a heading for all of it, or (heading, from which bar, to which)
            heading, *when = [one] if isinstance(one, str) else one
            a, b = when or (0, bars)
            self.texts.append(Text(heading, at(a) + 12, min(at(b), self.frames) - 8, layout))
        self.labels = []
        for one in labels:
            text, where, *more = one
            more = dict(more[0]) if more else {}
            for key in 'start', 'end':
                if key in more:
                    more[key] = at(more[key])
            self.labels.append(Label(text, *where, **more))
        # each picture: one run or several, one after the other: (run, from which of its pictures[, for how many bars])
        self.parts = []
        for one in pictures:
            some, left = [], self.frames
            for run, first, *length in one if isinstance(one, list) else [one]:
                n = min(left, at(length[0]) if length else left)
                some.append((run, first, n))
                left -= n
            run, first, n = some[-1]
            some[-1] = run, first, n + left
            self.parts.append(some)

    def shape(self, n):
        """how wide the picture is that "shapes" shows then"""
        if self.layout != 'shapes':
            return 0
        for run, _, length in self.parts[0]:
            n -= length
            if n < 0:
                break
        return shape_of(run)

    def divider(self, n):
        """where the line between two pictures is: (bar, share of the width), ... with a soft way between them"""
        at = n / SECOND / script.BAR
        for (a, x), (b, y) in zip(self.sweep, self.sweep[1:]):
            if at <= b:
                part = max(0, (at - a) / (b - a))
                part = part * part * (3 - 2 * part)
                return round((x + (y - x) * part) * W)
        return round(self.sweep[-1][1] * W)


def shots(which):
    found, at = [], 0
    for one in which:
        one = dict(one)
        name, bars = one.pop('name'), one['bars']
        begin, end = (round(b * script.BAR * SECOND) for b in (at, at + bars))
        shot = Shot(begin, end, **one)
        shot.name = name
        found.append(shot)
        at += bars
    return found


# ===== The films of the game =====

SILENT = WORK / 'silent'


def silent_mod():
    """a mod with half a second of nothing for every tune"""
    if (SILENT / 'silent/done').exists():
        return
    said = subprocess.run([make.PROGRAM, '--headless', '--list-music'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout.decode('latin1')
    folder = SILENT / 'silent/music'
    folder.mkdir(parents=True, exist_ok=True)
    for name in set(re.findall(r'^(tune-[0-9A-F]{8}|disc-M\d\d-\d)', said, re.M)):
        with wave.open(str(folder / (name + '.wav')), 'wb') as w:
            w.setparams((2, 2, 44100, 0, 'NONE', ''))
            w.writeframes(bytes(4 * 22050))
    (SILENT / 'silent/done').write_text('')


def tune():
    """the music as a WAV file, from the player's disc"""
    file = WORK / (script.MUSIC + '.wav')
    if not file.exists():
        folder = WORK / 'tunes'
        subprocess.run([make.PROGRAM, '--headless', '--list-music=%s' % folder], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        next(folder.glob(script.MUSIC + '*.wav')).rename(file)
        for other in folder.glob('*'):
            other.unlink()
    return file


def is_fresh(name):
    """whether FRESH asks for this film anew: "1" for all, or the beginnings of names, as in FRESH="two states" """
    wanted = os.environ.get('FRESH', '').split()
    return wanted == ['1'] or any(name.startswith(w) for w in wanted)


def record(name):
    """plays one of RUNS and keeps its film, unless that is there already"""
    run = script.RUNS[name]
    job = make.Job({'name': 'run/' + name, 'what': ''})
    base = WORK / ('run-' + name)
    text = json.dumps({k: v for k, v in run.items() if k not in ('before', 'file')}, sort_keys=True, default=str)
    file = Path('port/media/%s.play' % run['play'])
    key = hashlib.sha1((text + file.read_text()).encode()).hexdigest()
    noted = Path('%s.key' % base)
    if noted.exists() and noted.read_text() == key and not is_fresh(name):
        return
    options = run.get('options', '')
    if '--mods=' not in options:
        options += ' --mods=%s --mod=silent' % SILENT
    if run.get('before') == 'states':
        scenes.keep(job, *run['states'])
    settings = (run['play'], options)
    if run.get('before') == 'achievements':
        with scenes.Achievements() as server:
            job.run(settings[0], options + server.options, card=run['card'], env=server.env, **run['names'])
    else:
        if callable(run.get('file')):
            options += ' ' + run['file'](job)
        job.run(settings[0], options, card=run['card'], **run['names'])
    noted.write_text(key)
    print('recorded %s: %d pictures' % (name, make.length_of('%s.mkv' % base)[0]), flush=True)


# ===== A shot becomes a piece of film =====

def film_of(run):
    """of the lower screen with "+lower" """
    if run.endswith('+lower'):
        base = WORK / ('run-' + run.removesuffix('+lower'))
        marked = Path('%s-lower-touched.mkv' % base)
        source = Path('%s-lower.mkv' % base)
        if not marked.exists() or marked.stat().st_mtime < source.stat().st_mtime:
            marked = Path('%s.mkv' % make.Job({'name': 'run/' + run, 'what': ''}).touched(base))
        return marked
    return WORK / ('run-%s.mkv' % run)


@lru_cache(None)
def shape_of(run):
    """how wide a film is when it is 720 high, in dots of 1920 x 1080"""
    _, w, h = make.length_of(film_of(run))
    return round(720 * w / h / 2) * 2


def fitted(layout, i, crop=None, film=None):
    """the filter that makes a picture as large as its place, a dot of the console's a whole number of the film's"""
    _, _, w, h = (2 * v for v in PLACES[layout][i])
    if not crop and layout == 'sweep' and make.length_of(film)[2] == 1920:      # of 8 x: 8 to 9, and no dot of it may go twice
        return 'scale=-2:%d:flags=lanczos,crop=%d:%d' % (h, w, h)
    if crop:                                        # 4 to 6 as well; of a picture of 1 x or 4 x
        return 'scale=-2:2880:flags=neighbor,crop=%d:%d:%d:%d,scale=%d:%d:flags=area' % (2 * w, 2 * h, crop[0] * 12, crop[1] * 12, w, h)
    if layout == 'framed':                          # 4 to 6: over 12, so that all are even
        return 'scale=-2:%d:flags=neighbor,scale=-2:%d:flags=area' % (2 * h, h) + ',crop=%d:%d' % (w, h)
    return "scale=-2:%d:flags=neighbor,crop='min(iw,%d)':%d,pad=%d:%d:(ow-iw)/2:0" % (h, w, h, w, h)


def joined(shot):
    """the films of "shapes" as one, each as large as its place and in the middle of black. Each is cut by itself: ffmpeg would keep all of them in memory"""
    some = shot.parts[0]
    _, _, w, h = (2 * v for v in PLACES['shapes'][0])
    pieces, listed, whole = [], WORK / ('shot-%s.txt' % shot.name), WORK / ('shot-%s-joined.mkv' % shot.name)
    for i, (run, first, n) in enumerate(some):
        pieces.append(WORK / ('shot-%s-%d.mkv' % (shot.name, i)))
        make.ffmpeg('-ss', '%.5f' % (max(0, first - 0.5) / SECOND), '-i', film_of(run), '-vf', 'scale=-2:%d:flags=neighbor,scale=-2:%d:flags=area,pad=%d:%d:(ow-iw)/2:0' % (2 * h, h, w, h), '-frames:v', n, '-an',
                    '-c:v', 'libx264rgb', '-preset', 'ultrafast', '-qp', 0, '-threads', 3, pieces[-1])
    listed.write_text(''.join("file '%s'\n" % piece.name for piece in pieces))
    make.ffmpeg('-f', 'concat', '-safe', 0, '-i', listed, '-c', 'copy', whole)
    for piece in pieces:
        piece.unlink()
    return whole


def swept(shot):
    """the two films of "sweep" as one, each as large as its place, with the line between them where it is by then: before the texts and the sizes, by an ffmpeg of its own for
    each step, for one process does not get the memory for a film of 8 x and all of that"""
    pieces, whole = [], WORK / ('shot-%s-joined.mkv' % shot.name)
    to = ('-an', '-c:v', 'libx264rgb', '-preset', 'ultrafast', '-qp', 0, '-threads', 3)
    for i, ((run, first, n),) in enumerate(shot.parts):
        pieces.append(WORK / ('shot-%s-%d.mkv' % (shot.name, i)))
        make.ffmpeg('-threads', 2, '-ss', '%.5f' % (max(0, first - 0.5) / SECOND), '-i', film_of(run), '-vf', fitted(shot.layout, i, shot.crop, film_of(run)), '-frames:v', n, *to, pieces[-1])
    # the second one from the line on: moved to the left by as much as it is then laid to the right
    way = str(2 * round(shot.sweep[-1][1] * W))
    for (a, x), (b, y) in reversed(list(zip(shot.sweep, shot.sweep[1:]))):      # the same as divider()
        part = 'max(0,(t/%f-%f)/%f)' % (script.BAR, a, b - a)
        way = 'if(lte(t/%f,%f),2*round((%f+%f*%s*%s*(3-2*%s))*%d),%s)' % (script.BAR, b, x, y - x, part, part, part, W, way)
    graph = '[0:v]settb=1001/60000,setpts=N,format=gbrp[p0];[1:v]settb=1001/60000,setpts=N,format=gbrp[p1];'
    graph += "[p1]pad=%d:%d:0:0,crop=%d:%d:x='%s':y=0:exact=1[moved];[p0][moved]overlay=x='%s':y=0:format=gbrp:eval=frame" % (4 * W, 2 * H, 2 * W, 2 * H, way, way)
    make.ffmpeg('-filter_complex_threads', 2, '-threads', 1, '-i', pieces[0], '-threads', 1, '-i', pieces[1], '-filter_complex', graph, '-r', make.RATE, '-frames:v', shot.frames, *to, whole)
    for piece in pieces:
        piece.unlink()
    return whole


def compose(shot, sizes):
    """the pieces of a shot: NAME.2160.mp4 and NAME.1080.mp4"""
    texts = [vars(t) for t in shot.texts + shot.labels]
    stamp = [film_of(run).stat().st_mtime for some in shot.parts for run, _, _ in some]
    key = hashlib.sha1(json.dumps([{k: v for k, v in vars(shot).items() if k not in ('texts', 'labels', 'begin', 'sound', 'loud')}, texts, stamp, Path(__file__).read_text().split('# ===== Sound')[0]],
                                  default=str).encode()).hexdigest()
    noted = WORK / ('shot-%s.key' % shot.name)
    if noted.exists() and noted.read_text() == key + str(sizes):
        return
    inputs, graph, layers = [], '', []
    before = {'shapes': joined, 'sweep': swept}.get(shot.layout)
    parts = [[(before(shot), 0, shot.frames)]] if before else [[(film_of(run), first, n) for run, first, n in some] for some in shot.parts]
    for i, some in enumerate(parts):
        for film, first, n in some:
            taken = -(-n // shot.slow)
            graph += '[%d:v]settb=1001/60000,setpts=N,trim=end_pts=%d,setpts=%d*N,format=gbrp[t%d];' % (len(inputs), taken, shot.slow, len(inputs))
            inputs.append((film, max(0, first - 0.5) / SECOND))
        numbers = range(len(inputs) - len(some), len(inputs))
        graph += ''.join('[t%d]%s[f%d];' % (k, 'null' if before else fitted(shot.layout, i, shot.crop, inputs[k][0]), k) for k in numbers)
        graph += ''.join('[f%d]' % k for k in numbers) + 'concat=n=%d:v=1:a=0,settb=1001/60000,fps=60000/1001:start_time=0,tpad=stop=8:stop_mode=clone[p%d];' % (len(some), i)
        layers.append('[p%d]' % i)
    places = PLACES[shot.layout]
    if shot.layout == 'full' or before:
        graph += '[p0]null[under];'
    else:
        graph += 'color=black:s=%dx%d:r=60000/1001,format=gbrp[b0];' % (2 * W, 2 * H)
        for i, (x, y, _, _) in enumerate(places):
            graph += '[b%d][p%d]overlay=%d:%d:format=gbrp[b%d];' % (i, i, 2 * x, 2 * y, i + 1)
        graph += '[b%d]null[under];' % len(places)
    graph += '[%d:v]settb=1001/60000,setpts=N,scale=%d:%d:flags=neighbor,format=gbrap[over];' % (len(inputs), 2 * W, 2 * H)
    graph += '[under][over]overlay=0:0:format=gbrp:shortest=1,trim=end_frame=%d,split=%d%s' % (shot.frames, len(sizes), ''.join('[s%d]' % h for h in sizes))
    outs, second = [], None                         # 3840 x 2160 is written by an ffmpeg of its own: one process does not get the memory for all of it
    for h in sizes:
        graph += ';[s%d]scale=%d:%d:flags=area:out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1[o%d]' % (h, h * 16 // 9, h, h)
        to = [*make.X264, *script.QUALITY[h].split(), '-an', WORK / ('shot-%s.%d.mp4' % (shot.name, h))]
        if h > 1080:
            outs += ['-map', '[o%d]' % h, '-f', 'rawvideo', '-']
            second = ['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', '-s', '%dx%d' % (h * 16 // 9, h), '-r', make.RATE, '-i', '-',
                      '-colorspace', 'bt709', *to]
        else:
            outs += ['-map', '[o%d]' % h, *to]
    command = ['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-filter_complex_threads', 3, *[x for f, at in inputs for x in ('-threads', 2, '-ss', '%.5f' % at, '-i', f)],
               '-f', 'rawvideo', '-pix_fmt', 'rgba', '-s', '%dx%d' % (W, H), '-r', make.RATE, '-i', '-', '-filter_complex', graph, *outs]
    log = WORK / ('shot-%s.log' % shot.name)
    layer = Layer(shot)
    with log.open('wb') as said:
        run = subprocess.Popen(list(map(str, command)), stdin=subprocess.PIPE, stdout=subprocess.PIPE if second else said, stderr=said)
        after = subprocess.Popen(list(map(str, second)), stdin=run.stdout, stderr=said) if second else None
        if after:
            run.stdout.close()
        try:
            for n in range(shot.frames):
                run.stdin.write(layer.picture(n))
            run.stdin.close()
        except BrokenPipeError:
            pass
        code = run.wait() or (after.wait() if after else 0)
    assert code == 0, '%s: ffmpeg: %s' % (shot.name, log.read_text()[-2500:])
    for h in sizes:
        made = make.length_of(WORK / ('shot-%s.%d.mp4' % (shot.name, h)))[0]
        assert made == shot.frames, '%s: %d pictures, not %d' % (shot.name, made, shot.frames)
    noted.write_text(key + str(sizes))
    print('%s: %.1f s' % (shot.name, shot.frames / SECOND), flush=True)


# ===== Sound =====

def seconds(bar):
    return bar * script.BAR


def mix(all_shots, music, to):
    """the music's bars, with the game's sounds softly below; music: ((from which bar of the tune, how many), ...)"""
    inputs, graph, names = [tune()], '', []
    at = 0
    for i, (first, bars) in enumerate(music):       # one part after the other, each a moment longer than it has to be, for a soft seam
        start = script.FIRST + seconds(first)
        over = 0.03 if i else 0
        length = seconds(bars) + (0.03 if i < len(music) - 1 else 0)
        graph += '[0:a]atrim=start=%.5f:end=%.5f,asetpts=PTS-STARTPTS,volume=volume=\'%s\':eval=frame,afade=t=in:d=%.3f,afade=t=out:st=%.5f:d=0.03,adelay=%d:all=1[m%d];' % (
            start - over, start + length, loudness(first - over / script.BAR), 0.03 if i else 0.005, length + over - 0.03, round((seconds(at) - over) * 1000), i)
        names.append('[m%d]' % i)
        at += bars
    for shot in all_shots:
        if shot.sound is None or shot.slow > 1:
            continue
        begin = shot.begin / SECOND
        for run, first, n in shot.parts[shot.sound]:
            sound = WORK / ('run-%s.film.wav' % run.removesuffix('+lower'))
            graph += '[%d:a]atrim=start=%.5f:end=%.5f,asetpts=PTS-STARTPTS,afade=t=in:d=0.03,afade=t=out:st=%.5f:d=0.12,volume=%.3f,adelay=%d:all=1[x%d];' % (
                len(inputs), first / SECOND, (first + n) / SECOND, n / SECOND - 0.12, script.EFFECTS * shot.loud, round(begin * 1000), len(inputs))
            names.append('[x%d]' % len(inputs))
            inputs.append(sound)
            begin += n / SECOND
    whole = (all_shots[-1].begin + all_shots[-1].frames) / SECOND
    graph += ''.join(names) + 'amix=inputs=%d:normalize=0:dropout_transition=0:duration=longest,volume=%.2fdB,alimiter=limit=0.82:attack=4:release=80:level=0,' \
        'afade=t=out:st=%.4f:d=%.4f,apad,atrim=end=%.5f[a]' % (len(names), script.GAIN, whole - script.END_FADE, script.END_FADE, whole)
    make.ffmpeg(*[x for f in inputs for x in ('-i', f)], '-filter_complex', graph, '-map', '[a]', '-ar', 48000, '-c:a', 'pcm_s24le', to)


def loudness(first):
    """ffmpeg's expression for how much louder the tune is made at a time after this bar of it: script.LEVELS has dB at some bars, straight between them"""
    points = [((bar - first) * script.BAR, db) for bar, db in script.LEVELS]
    text = '%.2f' % points[-1][1]
    for (a, x), (b, y) in reversed(list(zip(points, points[1:]))):
        text = 'if(lt(t,%.4f),%.2f+(%.2f)*max(0,(t-(%.4f))/%.4f),%s)' % (b, x, y - x, a, b - a, text)
    return 'pow(10,(%s)/20)' % text


# ===== All of it =====

def prepared(which, sizes=script.SIZES):
    """films what these shots need and makes the pieces"""
    silent_mod()
    todo = shots(which)
    runs = sorted({run.removesuffix('+lower') for shot in todo for some in shot.parts for run, _, _ in some})
    with ThreadPoolExecutor(int(os.environ.get('RECORD_JOBS', 3))) as pool:
        list(pool.map(record, runs))
    for shot in todo:                               # one after the other: it may make the spot of a finger
        for some in shot.parts:
            for run, _, _ in some:
                film_of(run)
    if os.environ.get('SHEETS'):
        for shot in todo:
            look(shot)
        sys.exit()
    with ThreadPoolExecutor(2) as pool:             # each has a film of 3840 x 2160: no more at a time
        list(pool.map(lambda shot: compose(shot, sizes), todo))
    return todo


def put_together(name, which, music, sizes):
    tune()
    todo = prepared(which, sizes)
    OUT.mkdir(parents=True, exist_ok=True)
    sound = WORK / (name + '.wav')
    mix(todo, music, sound)
    for h in sizes:
        list_file = WORK / (name + '.txt')
        list_file.write_text(''.join("file 'shot-%s.%d.mp4'\n" % (shot.name, h) for shot in todo))
        to = OUT / ('%s-%d.mp4' % (name, h))
        make.ffmpeg('-f', 'concat', '-safe', 0, '-i', list_file, '-i', sound, '-map', '0:v', '-map', '1:a', '-c:v', 'copy', '-video_track_timescale', 60000, '-c:a', 'aac', '-b:a', '320k',
                    '-shortest', '-movflags', '+faststart', to)
        print('%s: %.1f s, %.0f MB' % (to.name, make.length_of(to)[0] / SECOND, to.stat().st_size / 1e6), flush=True)
    smallest(OUT / ('%s-1080.mp4' % name), OUT / ('%s-1080-small.mp4' % name), 720)
    sheet(OUT / ('%s-1080.mp4' % name), OUT / ('%s-sheet.jpg' % name))
    said = subprocess.run(['ffmpeg', '-hide_banner', '-nostats', '-i', str(sound), '-af', 'ebur128=peak=true', '-f', 'null', '-'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(re.sub(r'\s+', ' ', said.stdout.decode()[-600:].split('Summary:')[-1]), flush=True)


def smallest(film, to, height):
    """below 10 MB, 1 or 2 passes over the film that is there"""
    pictures = make.length_of(film)[0]
    log = WORK / (to.stem + '-pass')
    for share in 0.97, 0.9, 0.8:
        bits = make.SMALL_MOST * share * 8 / (pictures / SECOND) - 100000
        look = ('scale=-2:%d:flags=area' % height) + (',fps=30000/1001' if script.SMALL_HALF else '')
        x264 = [str(x) for x in make.X264]
        if script.SMALL_HALF:
            x264[x264.index('-r') + 1] = '30000/1001'
        for step in 1, 2:
            make.ffmpeg('-i', film, '-vf', look, *x264, '-preset', 'slower', '-b:v', int(bits), '-pass', step, '-passlogfile', log,
                        *(['-an', '-f', 'null', '/dev/null'] if step == 1 else ['-c:a', 'aac', '-b:a', '96k', to]))
        if to.stat().st_size < make.SMALL_MOST:
            break
    print('%s: %.1f MB' % (to.name, to.stat().st_size / 1e6), flush=True)


def sheet(film, to, columns=10):
    """a picture of every second, with its number"""
    n = int(make.length_of(film)[0] / SECOND) + 1
    make.ffmpeg('-i', film, '-vf', "fps=1:round=down,scale=384:-2:flags=area,drawtext=fontfile=%s:text='%%{n}':fontsize=22:fontcolor=yellow:box=1:boxcolor=black:x=4:y=4,tile=%dx%d" % (
        make.FONT, columns, -(-n // columns)), '-frames:v', 1, '-update', 1, '-q:v', 4, to)


def look(shot, every=30):
    """SHEETS=1: only a sheet of a shot's first run, with every thirtieth of its pictures and their numbers"""
    for some in shot.parts:
        for run, _, _ in some:
            make.ffmpeg('-i', film_of(run), '-vf', "drawtext=fontfile=%s:text='%%{n}':fontsize=80:fontcolor=yellow:box=1:boxcolor=black:x=10:y=10,select='not(mod(n,%d))',"
                        'scale=320:-2:flags=area,tile=6x7' % (make.FONT, every), '-fps_mode', 'vfr', '-frames:v', 1, '-update', 1, '-threads', 1, '-q:v', 4, WORK / ('look-%s.jpg' % run))


def main(names):
    make.WORK = WORK
    WORK.mkdir(parents=True, exist_ok=True)
    films = {'trailer': (script.SHOTS, script.TUNE, script.SIZES), 'trailer-short': (script.SHORT, script.SHORT_TUNE, (1080,))}
    some = [shot for shot in script.SHOTS + script.SHORT if shot['name'] in names]
    if some:                                        # only these shots, not yet a film
        prepared(some)
    for name, (which, music, sizes) in films.items():
        if not some and (not names or name in names):
            put_together(name, which, music, sizes)
    if not some:
        for_the_page(films)


def for_the_page(films):
    """the list that index.py reads: the trailers come first"""
    made = []
    for name in films:
        film = OUT / ('%s-1080.mp4' % name)
        if film.exists():
            seconds = round(make.length_of(film)[0] / SECOND, 1)
            make.ffmpeg('-ss', 9 if name == 'trailer' else 6, '-i', film, '-frames:v', 1, '-update', 1, '-vf', 'scale=640:-2', '-threads', 1, film.with_name(film.stem + '-thumb.jpg'))
            made.append(dict(kind='film', name='00/' + name, file='trailer/' + film.name, w=1920, h=1080, seconds=seconds, best=1, what=script.ABOUT[name],
                             master='trailer/%s-2160.mp4' % name, note='Music: %s of the disc' % script.MUSIC))
    (make.OUT / 'lists').mkdir(parents=True, exist_ok=True)
    (make.OUT / 'lists/00-a-trailer.json').write_text(json.dumps(made, indent=1))
