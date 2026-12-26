"""trailer_script.py -- what is in the trailer: the films of the game that it is made of, its shots with their words, and the music. "make.py trailer" makes it

To change a line: change it below and run that again; only its shot is made anew. To change what is filmed: the same, or the script in port/media/ that a run plays.
"""
from scenes import (ARCH_SMASH, ATTACK, BEST, CARD1, CARD2, CENTOUR, CENTOUR_WALK, CECILIA, FIRE, JACK, ORIGINAL, RUDY, SEEN, SKILL, STATES, TRUMP_CARD, WIDE, WORLD, WORLD_WALK, fight,
                    in_file, mods_folder, place)

ABOUT = {'trailer': 'The trailer: all that is new, part by part', 'trailer-short': 'The trailer in under a minute, for a post'}

# ===== The films =====

# Each: the script in port/media/ that is played, with which options, which card and which names. All are at 60000/1001 pictures a second and played with --fast,
# so two runs that differ in what is only on the screen go in step.

TOWN_WALK = dict(CENTOUR_WALK, route='none 60 up 225 right 100 up 104 up+right 54 up 40 left 105 up 18 none 210')
ADLEHYDE_WALK = place(0, (4, 1152, 1264, 0), route='none 20 up 285 left 144 up 12 none 60')
CLASH = fight(77, 1, ARCH_SMASH, TRUMP_CARD)
INTO = CENTOUR | dict(encounter=77, backdrop=1, wipe=0, hold=190, seed=7)
MAPS = ' --small-map=upperright --large-map=on --map-rooms=seen --map-chests=hidden --map-people --map-shops=visited --map-count --world-on-map=explored'
BOTH = WIDE + ' --second=1240x1080 --second-screen --idle-in-menus --large-map=on --map-rooms=seen --map-people --map-shops=visited' \
       ' --battery=76 --states=build/port/media/work/two-states'
SEIM = place(0, (14, 1016, 900, 0), text=0x52D20)


def run(play, options, card, names, **more):
    return dict(play=play, options=options, card=card, names=names, **more)


RUNS = {
    'town-original': run('town', ORIGINAL, CARD2, TOWN_WALK),
    'town': run('town', WIDE, CARD2, TOWN_WALK),
    'world': run('world', WIDE + ' --world-zoom=1/2', BEST, WORLD_WALK),
    'world-4x3': run('world', WIDE.replace('428x240', '320x240') + ' --world-zoom=1/2', BEST, WORLD_WALK),
    'world-16x10': run('world', WIDE.replace('428x240', '384x240') + ' --world-zoom=1/2', BEST, WORLD_WALK),
    'world-21x9': run('world', WIDE.replace('428x240', '560x240') + ' --world-zoom=1/2', BEST, WORLD_WALK),
    'fire-1x': run('fight', WIDE.replace('resolution=4', 'resolution=1'), BEST, fight(77, 1, FIRE)),
    'fire': run('fight', WIDE.replace('resolution=4', 'resolution=8'), BEST, fight(77, 1, FIRE)),
    'battle': run('fight', WIDE, BEST, CLASH),
    'battle-30': run('fight', WIDE.replace(' --sixty', ''), BEST, CLASH),
    'zoom-far': run('town', WIDE + ' --field-zoom=1/2', BEST, ADLEHYDE_WALK),
    'zoom-original': run('town', WIDE, BEST, ADLEHYDE_WALK),
    'zoom-near': run('town', WIDE + ' --field-zoom=2', BEST, ADLEHYDE_WALK),
    'into-original': run('into', WIDE, CARD2, INTO),
    'into-quick': run('into', WIDE + ' --quick-battle', CARD2, INTO),
    'battle-4x': run('fight', WIDE + ' --battle-speed=4', BEST, fight(77, 1, ARCH_SMASH, TRUMP_CARD, (CECILIA, SKILL, 29), then=((RUDY, SKILL, 2), (JACK, SKILL, 0)), hold=12)),
    'forward': run('forward', WIDE + ' --fast-forward=3', BEST, place(0, (4, 1152, 1264, 0), route='none 20 up 110 up+r3 4 up 84 left 336 up 80 up+r3 4 up 44 none 60')),
    'bars': run('fight', WIDE + SEEN, CARD2, fight(203, 1, (CECILIA, SKILL, 29), (3, ATTACK, 0), (RUDY, SKILL, 2), then=((JACK, SKILL, 0),), slot=12, lasting=0, hold=70, hp=(600, 0, 300))),
    'still': run('idle', WIDE, BEST, dict(slot=0, encounter=77, backdrop=1, seed=7, hold=480)),
    'moving': run('idle', WIDE + ' --idle-in-menus', BEST, dict(slot=0, encounter=77, backdrop=1, seed=7, hold=480)),
    'minimap': run('town', WIDE + MAPS, BEST, place(0, (37, 256, 496, 0), 1, route='up 265 none 150 up 105 none 60')),
    'world-map': run('trailer_world', WIDE + MAPS.replace('world-on-map=explored', 'world-on-map=whole') + ' --world-zoom=1/2', BEST, dict(WORLD, known=0x7FFF000)),
    'states': run('states', WIDE + ' --states=%s' % STATES, CARD2, CENTOUR | dict(which=1), before='states', states=(
        (CARD1, -1, 0, place(0)), (CARD1, -1, 0, place(9)), (CARD1, -1, 0, place(14)), (CARD2, -1, 0, place(9)), (CARD2, 203, 1, place(12)))),
    'quick': run('trailer_quick', WIDE + ' --states=build/port/media/work/quick-states', CARD2, CENTOUR),
    'achievements': run('earn_battle', WIDE, BEST, dict(slot=0, encounter=77, backdrop=1, seed=7, who=0, kind=3, act=7, group=-2, force=0), before='achievements'),
    'buttons': run('rebind', '--buttons=xbox', CARD2, dict(slot=1), file=lambda job: in_file(job, largemap='on')),
    'words-original': run('words', WIDE, BEST, SEIM),
    'words-fixed': run('words', WIDE + mods_folder('words', 'translation-fixed') + ' --mod=translation-fixed', BEST, SEIM),
    'mods': run('mods', mods_folder('page', 'example-choices', 'translation-fixed'), CARD2, dict(slot=1), file=in_file),
    'rates': run('trailer_rates', '', CARD2, CENTOUR, file=in_file),
    'won': run('trailer_won', WIDE + ' --exp=3 --gella=3', BEST, dict(slot=0, encounter=77, backdrop=1, seed=7)),
    'two-battle': run('second_battle', BOTH, BEST, dict(slot=0, encounter=77, backdrop=1, seed=7)),
    'two-menu': run('second_menu', BOTH, CARD2, CENTOUR),
}

# ===== The music =====

MUSIC = 'disc-WAOP-1'                               # that of the opening film, recorded on the disc: 105 beats a minute from beginning to end
BAR = 4 * 0.57125                                   # seconds
FIRST = 2.285                                       # where its first bar is; the band comes in at bar 20 and goes at 46
TUNE = (0, 57.5),                                   # all of it: (from which bar, how many)
SHORT_TUNE = (16, 19), (45, 6)                      # bar 35 sounds like bar 45: from there on its end
# quiet parts are made louder, dB at a bar
LEVELS = (0, 7), (18, 7), (20, 0), (45.5, 0), (47, 5), (57, 5)
GAIN = 1.5
EFFECTS = 0.5                                       # the game's own sounds below it
END_FADE = 1.5

# ===== How it is written =====

SIZES = 2160, 1080
QUALITY = {2160: '-preset faster -crf 17 -rc-lookahead 12', 1080: '-preset medium -crf 16'}
SMALL_HALF = 0                                      # 1: 30 pictures a second in the small one

# ===== The shots =====

# name; bars (2.285 s each); layout: full, sweep (two in step with a line between), framed, shapes (one after the other, each as wide as it is), pair, screens (an upper and a lower one); pictures: for each place
# (run, from which of its pictures), or a list of those one after the other, each with its bars; texts: a heading, with \\n and a line below it where the heading says too little, or (that, from which bar, to which);
# crop: only a part of the pictures of a pair, from this place on in the console's dots, 285 x 160 of them;
# labels: (words, (x, y)[, {start, end, boxed, logo, slow}]) in dots of 1920 x 1080; logo: the name in stone instead, so wide; slow: it comes so many times as slowly; sound: of which picture, None: none

LEFT, RIGHT = 492, 1428                             # the middles of a pair


def over(text, middle, y=90):
    return text, (middle - len(text) * 21, y)


def corner(text, start, end):
    return text, (48, 48), dict(start=start, end=end, boxed=1)


def shape(text, wide, start, end):
    return text, ((1920 - wide) // 2 + 30, 64), dict(start=start, end=end, boxed=1)


OPENING = dict(name='original', bars=2, layout='full', pictures=[('town-original', 70)], fade_in=50)
WIDER = dict(name='wide', bars=3, layout='full', pictures=[('town', 344)], opens=(6, 80), labels=[('', (None, 56), dict(logo=1300, start=0.1, slow=6))],
             texts=[('A native port of Wild Arms', 0.8, 3)])
SHAPES = dict(name='shapes', bars=3, layout='shapes', pictures=[[('world-4x3', 60, 0.5), ('world-16x10', 128, 0.5), ('world', 197, 0.5), ('world-21x9', 265, 1.5)]],
              texts=['Fits your screen'],
              labels=[shape('4:3', 960, 0, 0.5), shape('16:10', 1152, 0.5, 1), shape('16:9', 1284, 1, 1.5), shape('21:9', 1680, 1.5, 3)])
RESOLUTION = dict(name='resolution', bars=3, layout='sweep', pictures=[('fire-1x', 100), ('fire', 100)], texts=['Up to 8x the resolution'],
                  labels=[('Original', (48, 48), dict(boxed=1)), ('8x', (1690, 48), dict(boxed=1))], sweep=((0, 0.5), (0.8, 0.5), (1.5, 0.25), (2.3, 0.75), (2.8, 0.5)))
SIXTY = dict(name='sixty', bars=3, layout='pair', pictures=[('battle-30', 575), ('battle', 575)], crop=(71, 56), texts=['60 fps in battles'],
             labels=[over('Original: 30 fps', LEFT), over('60 fps', RIGHT)], slow=2)
ZOOM = dict(name='zoom', bars=3, layout='full', pictures=[[('zoom-original', 60, 1), ('zoom-far', 197, 1), ('zoom-near', 334, 1)]],
            texts=['Zoom'], labels=[corner('Original', 0, 1), corner('0.5x', 1, 2), corner('2x', 2, 3)])
QUICK = dict(name='transition', bars=3, layout='pair', pictures=[('into-original', 10), ('into-quick', 10)], texts=['Quick battle transition'],
             labels=[over('Original', LEFT), over('Quick', RIGHT)], sound=1)
SPEED = dict(name='speed', bars=3, layout='full', pictures=[('battle-4x', 80)], texts=['Battle Speed\nFights speed up, menus move at regular speed'])
FORWARD = dict(name='forward', bars=2.5, layout='full', pictures=[('forward', 30)], texts=['Fast forward\nMusic plays at the regular pace'])
RATES = dict(name='rates', bars=2.5, layout='framed', pictures=[[('rates', 0, 1.5), ('won', 95, 1)]], texts=['Encounters, Exp and Gella'])
BARS = dict(name='bars', bars=2.5, layout='framed', pictures=[('bars', 130)], texts=['HP bars and weaknesses'])
IDLE = dict(name='idle', bars=2, layout='pair', pictures=[('still', 30), ('moving', 30)], crop=(50, 38), texts=['Idle in menus'],
            labels=[over('Original', LEFT), over('Idle in menus', RIGHT)])
MINIMAP = dict(name='minimap', bars=3, layout='full', pictures=[('minimap', 60)], texts=['Minimap\nOptional treasure indicators'])
WORLDMAP = dict(name='world-map', bars=3, layout='framed', pictures=[('world-map', 60)], texts=['Better World Map'])
KEPT = dict(name='states', bars=3.5, layout='framed', pictures=[[('states', 165, 1.5), ('quick', 0, 2)]],
            texts=[('Save states', 0, 1.5), ('Quick save', 1.5, 3.5)])
EARNED = dict(name='achievements', bars=2, layout='framed', pictures=[('achievements', 575)], texts=['RetroAchievements'])
BUTTONS = dict(name='buttons', bars=2, layout='framed', pictures=[('buttons', 150)], texts=['Your own buttons'])
WORDS = dict(name='words', bars=2, layout='pair', pictures=[('words-original', 0), ('words-fixed', 0)], crop=(72, 80), texts=['Mods'],
             labels=[over('Original', LEFT), over('With the mod', RIGHT)])
MODS = dict(name='mods', bars=2, layout='framed', pictures=[('mods', 400)], texts=['Mods'], sound=None)
TWO_BATTLE = dict(name='two-battle', bars=2.5, layout='screens', pictures=[('two-battle', 385), ('two-battle+lower', 385)],
                  texts=['Two screens\nWorks on supported\nAndroid devices'])
TWO_MENU = dict(name='two-menu', bars=2, layout='screens', pictures=[('two-menu', 15), ('two-menu+lower', 15)],
                texts=['Touch menus\nWhen using dual screens'])
END = dict(name='end', bars=3, layout='full', pictures=[('world', 170)], dim=110, labels=[('', (None, 240), dict(logo=1300, start=0.1, slow=3))],
           texts=['Bring your own disc'], fade_out=80)

SHOTS = (OPENING, WIDER, SHAPES, RESOLUTION, SIXTY, ZOOM, QUICK,                 # 20 bars, then the band
         SPEED, FORWARD, RATES, BARS, IDLE, MINIMAP, WORLDMAP, KEPT, EARNED, BUTTONS,           # 26, then it is quiet again
         MODS, WORDS, TWO_BATTLE, TWO_MENU, END)

# Those of the short film; dict(X, ...) is X with something else
SHORT = (
    dict(WIDER, name='short-wide', bars=2, pictures=[[('town-original', 70, 0.4), ('town', 125, 1.6)]], fade_in=20, opens=(55, 50),
         labels=[('', (None, 56), dict(logo=1300, start=0.45, slow=3))], texts=[('A native port of Wild Arms', 0.7, 2)]),
    dict(SHAPES, name='short-shapes', bars=2, pictures=[[('world-4x3', 60, 0.5), ('world-16x10', 128, 0.5), ('world', 197, 0.5), ('world-21x9', 265, 0.5)]],
         labels=[shape('4:3', 960, 0, 0.5), shape('16:10', 1152, 0.5, 1), shape('16:9', 1284, 1, 1.5), shape('21:9', 1680, 1.5, 2)]),      # 4 bars, then the band
    dict(RESOLUTION, name='short-resolution', bars=2, pictures=[('fire-1x', 230), ('fire', 230)], sweep=((0, 0.5), (0.5, 0.5), (1.1, 0.25), (1.8, 0.75))),
    dict(SIXTY, name='short-sixty', bars=2),
    dict(QUICK, name='short-transition', bars=2),
    dict(SPEED, name='short-speed', bars=2),
    dict(MINIMAP, name='short-map', bars=2, pictures=[('minimap', 185)]),
    dict(KEPT, name='short-states', bars=2, pictures=[('states', 165)], texts=['Save states']),
    dict(EARNED, name='short-achievements', bars=2),
    dict(TWO_BATTLE, name='short-two', bars=2),                                         # 16, then it is quiet again
    dict(WORDS, name='short-words'),
    dict(END, name='short-end'),
)
