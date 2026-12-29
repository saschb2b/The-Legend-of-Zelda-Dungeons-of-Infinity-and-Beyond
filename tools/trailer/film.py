#!/usr/bin/env python3
"""Records the shots of the trailer from the running game, each as build/trailer/NAME.mp4. Every one is a row below and can be filmed again at any time.

  film.py                   everything the trailer (cuts.js) shows and that is not there yet, or was made by another row or in another size
  film.py --list            only says what that would be
  film.py NAME…             these shots in any case (deep films all that begin with "deep")
  film.py --size 3840x2160  for the last cut. The old drawing keeps its size, and what is cropped is recorded as much larger as the cut needs it
  film.py --look NAME       only a sheet with five pictures of each, build/trailer/NAME.png
  film.py --accept          what lies there already counts as right, unless it is too small, and is not recorded again
  film.py --build FOLDER    by the program of another build (FOLDER/beyond and FOLDER/stage/beyond.pack)

Then `node tools/trailer/render.mjs trailer OUT.mp4 --sound MUSIC.wav` cuts the whole.
"""
import argparse
import json
import math
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
KEPT = ROOT / 'build/trailer'
BUILD = ROOT / 'build'  # where the program is. Another one is given with --build
OLD = '1792x1344'  # the flat view: 256 by 224 dots, each 7 wide and 6 high as on a television of its time


def glide(*keys, soft=12):
    """The upper edge of the old camera on its way through these places (step, y), without a sudden start or stop. Our camera goes with it."""
    def at(step):
        for (one, y), (other, z) in zip(keys, keys[1:]):
            if one <= step < other:
                return y + (z - y) * (step - one) / (other - one)
        return keys[0][1] if step < keys[0][0] else keys[-1][1]
    steps = range(keys[0][0] - soft, keys[-1][0] + soft + 1)
    return ' '.join(['--do', f'"{steps[0]} set oCamera Override 1"'] + [f'--do "{step} set oCamera Y {sum(at(step + i) for i in range(-soft, soft + 1)) / (2 * soft + 1):.2f}"' for step in steps])


# The walk of the opening. Second 0 of the trailer is step 320, 9.0 (his lamp) step 860. In the second room the camera stays ahead of him, which leaves room for
# the name above him: 15 dots in the old drawing and 30 in ours, so that he stands on the same spot of the screen in both. From step 1082 on it sinks behind him.
WALK = '--input 240:12:656,303:15:352,644:14:704,694:12:807,778:15:814 --do "828 face down" --do "860 use Lamp" --do "1066 face up"'
OLD_EYE = glide((631, 784), (644, 779), (656, 768), (694, 768), (704, 763), (778, 653), (807, 625))  # it begins where the game's own camera stands, or the picture jumps
EYE = glide((620, 800), (644, 764), (656, 753), (694, 753), (704, 748), (778, 638), (807, 610))
RAIN = '--do "1 day 5 10" --do "239 give Lamp" --do "239 equip Lamp" --do "239 set oIntro alarm.1 4000"'
BEHIND = ('--do "1060 set oIntro alarm.1 100" --do "1166 set oIntro alarm.1 4000" --do "1082 set global NovaCamera 1" --do "1083 auto gaze 0" --do "1087 auto stick 166 224 168 150 150 112" '
          '--do "1104 set global NovaThirdHandY -0.6" --do "1148 set oCamera Override 0" --do "1154 set global NovaThirdHandY 0"')


def behind(room, x=0, y=0, how='', turn=0, tilt=''):
    """The eye behind him in a room, from the place x, y on. `tilt`: from which step on it looks up, and how long"""
    looks = ''
    if tilt:
        first, long = map(int, tilt.split(':'))
        looks = f'--do "{first} set global NovaThirdHandY -0.6" --do "{first + long} set global NovaThirdHandY 0"'
    place = f'--do "203 place {x} {y}"' if y else ''  # without one he stands where the stage puts him
    return (f'--at {room} --do "1 set global NovaCamera 1" {place} --do "204 face {dict([(0, "up"), (90, "right"), (180, "down"), (270, "left")])[turn]}" '
            f'--do "206 set global NovaThirdTurn {turn}" {looks} {how}')


def day(month, date, hour, minute=0):
    return f'--do "1 day {month} {date}" --do "2 hour {hour} {minute}"'


FLASH = '--do "240 set oIntro alarm.1 170" --do "416 set oIntro alarm.1 4000"'  # lightning at step 410
HALL = '--at 1:4 --do "202 clear" --do "203 place 128 196" --do "204 face up" --input 290:12:352'
POOL = '--at 5:11 --seed 12 --do "202 clear" --do "203 place 140 186" --do "204 face up" --input 290:12:350,350:14:372'
STATUES = '--at 6:3 --do "203 place 276 430" --do "204 face up" --input 240:12:640'  # one walk between them and over the bridge, in four seasons
# The arrival of the last floor. It comes by itself when he goes there from the one before
SKY = '--at 12:54 --do "202 face up" --do "240 set global NovaCamera 1" --do "590 floor 13" --do "776 set global NovaThirdTurn 0" --do "776 face up"'

# The four heroes in the clearing of the first forest. They look at us, each in the light of his lamp. The frog who sits there makes room for the name of the game
HEROES = '--at 0:1 --do "1 day 5 10" --do "2 most 4" --do "210 auto party 4" --do "239 set oIntro alarm.1 4000" --do "305 as 2 call Inventory_DeleteItemClass 41" --do "325 set oFrog x -300" ' + ' '.join(
    f'--do "300 {who}give Lamp" --do "302 {who}equip Lamp" --do "{330 + i} {who}place {x} {y}" --do "{340 + i} {who}face {way}" --do "{345 + i} {who}use Lamp"'
    for i, (who, x, y, way) in enumerate([('', 109, 250, 'down'), ('as 1 ', 82, 240, 'right'), ('as 2 ', 136, 250, 'down'), ('as 3 ', 163, 240, 'left')]))

def couch():
    soldier, do = 'oEnemy_Soldier_Simple', ['2 most 4', '199 safe', '212 clear', '214 place 88 150', '216 auto party 4', '216 auto safe']
    do += [f'280 as {who} call NovaKnown_Count STATUS hud' for who in range(4) for _ in range(2)]  # they know the button, so its word is in no picture
    do += [f'300 spawn {soldier} {at}' for at in ('0 -64', '40 24', '-30 -40', '60 -40')]
    do += ['304 auto fight 900', '304 as 1 auto fight 90', '304 as 2 auto fight 150', '304 as 3 auto fight 210', '305 as 1 auto door top', '305 as 2 auto door left', '305 as 3 auto door right',
           '306 as 1 auto walk 120 150', '307 as 1 auto fight 900', '307 as 2 auto fight 900', '307 as 3 auto fight 900']
    do += [f'{step} {who}spawn {soldier} {at}' for step, who, at in ((360, '', '70 20'), (380, '', '90 30'), (430, '', '60 40'), (480, '', '-20 -60'), (600, '', '-70 -10'), (640, 'as 1 ', '10 -50'),
                                                                     (700, 'as 1 ', '-50 -20'), (700, '', '-60 -50'))]
    return '--at 1:5 --hud --seed 6 ' + ' '.join(f'--do "{one}"' for one in do)


COUCH = couch()

# Name: first and last step, quality (0 is the old drawing, 4 the best one), and what happens
SHOTS = {
    'forest-old': ('320:1006', 0, f'{RAIN} {WALK} {OLD_EYE}'),
    'forest': ('850:1240', 4, f'{RAIN} {WALK} {EYE} {BEHIND}'),
    'forest-above': ('1078:1112', 4, f'{RAIN} {WALK} {EYE}'),
    'glimpse-old': ('400:460', 0, f'{RAIN} {WALK} {FLASH}'),
    'glimpse': ('400:460', 4, f'{RAIN} {WALK} {FLASH}'),

    # The castle, as nearly everything from here on, from above
    'castle-light': ('280:470', 4, '--at 1:0 --do "202 clear" --do "203 place 146 108" --do "204 face left" --input 290:14:326'),
    'castle-hall-old': ('280:470', 0, HALL),
    'castle-hall': ('280:470', 4, HALL),
    'castle-windows': ('280:470', 4, '--at 1:8 --do "202 clear" --do "203 place 128 172" --do "204 face up" --input 290:12:348'),
    'castle-pool-old': ('280:470', 0, POOL),
    'castle-pool': ('280:470', 4, POOL),

    # Every run is another one
    'run-door': ('236:300', 4, '--at 1:2 --do "202 clear" --do "203 place 100 142" --do "204 face up" --do "230 auto door top"'),
    'run-chest': ('352:432', 4, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --do "204 set oItem_Treasure ContentsObj 18" --input 352:12:366,372:1:376'),
    'run-shop': ('250:330', 4, '--at 6:14 --input 250:12:300'),
    'run-fight': ('270:350', 4, '--at 1:5 --do "199 give Sword 1" --do "240 auto fight 300"'),
    'run-rupees': ('250:310', 4, '--at 8:8 --do "202 clear" --do "203 place 128 184" --do "204 face up" --input 245:12:350'),
    'run-square': ('300:400', 4, f'--at 6:1 {day(5, 10, 11)} --do "202 place 226 446" --input 296:14:400'),
    'run-wheel': ('260:340', 4, '--at 8:16 --do "203 place 128 186" --do "204 face up" --input 256:12:276,280:15:320'),
    'run-mines': ('855:955', 4, '--at 10:0'),
    'run-tent': ('240:400', 4, '--at s6 --do "210 set global DB_ExitCode 1" --do "210 set oSaveTent DB_Started 1" --do "213 set oSaveTent alarm.0 4000" --do "216 face down"'),  # he has said Yes to a rest, and his fire burns

    'village-morning': ('250:480', 4, behind('6:0', 258, 268, f'{day(5, 10, 7, 30)} --input 245:12:480', turn=90, tilt='380:60')),  # the look into the sky
    'village-spring': ('250:620', 4, f'{STATUES} {day(4, 12, 11)}'),
    'village-summer': ('250:620', 4, f'{STATUES} {day(6, 28, 13)}'),
    'village-autumn': ('250:620', 4, f'{STATUES} {day(11, 5, 15, 30)}'),
    'village-winter': ('250:620', 4, f'{STATUES} {day(12, 20, 14)}'),
    'village-night': ('250:450', 4, f'--at 6:0 {day(5, 10, 21, 30)} --do "203 place 262 262" --do "204 face right" --input 245:15:450'),
    'village-hearth': ('260:360', 4, f'--at 6:8 {day(5, 10, 22)} --do "203 place 128 176" --do "204 face up" --input 266:12:316'),
    'village-feast': ('260:360', 4, f'--at 6:21 {day(5, 10, 19)} --input 266:12:300'),

    'arcade-hall': ('435:635', 4, '--at 6:7 --do "204 place 120 420" --do "230 auto wait 60" --do "231 auto walk 100 290" --do "232 auto walk 104 120"'),
    'arcade-dance': ('300:460', 4, '--at 6:7 --do "203 place 275 383" --do "204 face up" --input 300:14:306,323:15:329,345:15:351,368:14:374,390:12:396,413:13:419,435:14:441'),
    'arcade-tower': ('260:450', 4, '--at 6:7 --do "203 place 256 236" --do "205 give Rupee 0 50" --do "210 give Sword 1" --do "215 auto beside oNovaFairTower below" --input 260:1:263,297:1:300'),
    'arcade-cucco': ('250:420', 4, '--at 6:7 --do "203 place 450 284" --do "204 face up" --do "205 give Rupee 0 50" --input 240:1:243'),

    # Four who fight by themselves in one hall of the castle, and then one after the other leaves it through a door of his own: one picture, two from step 460 on,
    # three with the map from 556 on, four from 672 on. The map shows the name of the floor, so the cut leaves that part out
    'together-one': ('320:840', 4, COUCH),

    # Further down: each in another colour, and no names
    'deep-sand': ('300:410', 4, '--at 7:2 --do "202 clear" --do "203 near 128 384" --do "204 face up" --input 290:12:410'),
    'deep-lake': ('300:410', 4, '--at 9:6 --do "202 clear" --do "203 place 66 188" --do "204 face right" --input 290:15:392'),
    'deep-falls': ('300:410', 4, '--at 10:6 --do "202 clear" --input 290:15:330'),
    'deep-fountain': ('300:410', 4, '--at 11:8 --do "202 clear" --do "203 place 128 180" --do "204 face up" --input 290:12:330'),

    # The castle in the sky, behind him
    'heroes': ('420:870', 4, HEROES),  # behind the last card
    'sky-arrival': ('640:800', 4, SKY),  # the flight over the clouds is longer than these steps, the game waits for it
    'sky-door': ('920:1110', 4, SKY + ' --input 800:12:1100'),
}

# One program whose window is pulled into another shape at each of these steps, within SLIDES of them: its first step, its last one, and (step, wide, high) in a
# picture of 1920x1080. A film ends when the window changes, so this one is put together from single pictures, and a list says where the window is in each.
SLIDES, LEVEL, HIGH = 12, 443, 790  # LEVEL: the middle of the window, HIGH: its height. The systems stand below it
SHAPES = [(0, 364, HIGH), (60, 702, HIGH), (120, 790, HIGH), (180, 1054, HIGH), (240, 1264, HIGH), (300, 1404, HIGH), (360, 1728, 740), (420, 1920, 1080)]
PULLED = {
    'any-screen': (290, 540, 4, '--raw --do "200 set global NovaTitle_Course.words 9999"'),  # the title of the game: the camera flies back over the forest, the name comes, and with the last shape it is whole
}

# The mosaic: sixteen places from above, each from this step on. All of them are recorded in both views, and the first four and nine are seen alone before
CELLS = [
    (900, '--at 10:0'),
    (275, '--at 1:9 --do "199 give Sword 1" --do "240 auto fight 95" --input 340:14:412,412:13:460,460:12:522,522:15:559'),
    (300, f'--at 6:1 {day(5, 10, 11)} --do "202 place 232 430" --input 300:15:590'),
    (250, '--at 8:8 --do "203 place 128 210" --input 250:12:400'),
    (560, '--at 9:30 --input 300:1:304,360:1:364'),
    (300, '--at 6:14 --input 300:14:340,350:12:390,400:15:470,480:13:560'),
    (330, f'{RAIN} {WALK} {EYE}'),
    (250, '--at 6:7 --do "203 place 256 440" --input 250:12:420'),
    (300, '--at 10:6'),
    (250, '--at 8:16 --input 260:12:300,320:15:360'),
    (500, '--at 6:4 --do "1 day 12 20" --input 500:12:640'),
    (320, '--at 7:2 --do "203 near 128 300" --do "204 face up" --input 320:12:520'),
    (320, '--at 9:15 --seed 31 --input 330:15:480'),
    (320, f'--at 6:1 {day(5, 10, 11)} --do "202 place 232 430" --input 330:14:365,365:12:540 --second 240:1:244,336:14:352,352:12:540'),  # two on one screen
    (290, POOL),
    (232, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --input 352:12:366,372:1:376'),
]
for number, (first, how) in enumerate(CELLS, 1):
    SHOTS[f'cell-{number:02}'] = (f'{first}:{first + 290}', 4, how)
    SHOTS[f'cell-{number:02}-old'] = (f'{first}:{first + 290}', 0, how)

# Name: room, its upper edge in the world, how high it is, and where our view begins in it in the opening
ROOMS = {'forest-room': (1, 512, 512, 98)}


def wanted():
    """What the trailer shows: of each recording how wide its smallest part is, and how large the windows are in a picture of 1920x1080. So all is recorded as large as the cut needs it"""
    ask = """import {CUTS} from './tools/trailer/cuts.js'; const films = {}, windows = {}, see = (name, part = 1) => { if (name) films[name] = Math.min(films[name] ?? 1, part); };
        for (const {part = [0, 0, 1], film, old, ours, along, films: many = [], glimpse, melts, title, windows: all = []} of CUTS.trailer.shots) {
          for (const name of [film, old, ours, ...many]) see(name, part[0].length ? Math.min(...part.map(one => one[2])) : part[2]);
          for (const name of [along, melts?.film, title?.film]) see(name);
          see(glimpse?.film, 2 / 3); // it begins half as large again
          for (const {film: name, frame, part: seen = [0, 0, 1]} of all) windows[name] = [frame[2] / seen[2], frame[3] / seen[2]];
        }
        console.log(JSON.stringify({films, windows}));"""
    return json.loads(subprocess.run(['node', '--input-type=module', '-e', ask], cwd=ROOT, check=True, stdout=subprocess.PIPE).stdout)


def play(name, words, program=()):
    """Runs the game by engine/tools/scene.py and gives back the folder with what it has made"""
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', *words]
    if BUILD != ROOT / 'build':
        call, program = [*call, '--program', BUILD / 'beyond'], [*program, '--additions', BUILD / 'stage/beyond.pack']
    subprocess.run(list(map(str, [*call, *(['--', *program] if program else [])])), check=True, stdout=subprocess.DEVNULL)
    KEPT.mkdir(parents=True, exist_ok=True)
    return ROOT / 'build/scenes' / f'trailer-{name}'


def size_of(name):
    """How much larger than the trailer a recording has to be, so that its smallest part still has all its pixels"""
    return 0.5 if name.startswith('cell-') else 1 / wanted()['films'].get(name, 1)


def width(path):
    told = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width', '-of', 'csv=p=0', path], stdout=subprocess.PIPE, text=True).stdout.strip() if path.exists() else ''
    return int(told) if told.isdigit() else 0


def film(name, size, looks):
    steps, quality, how = SHOTS[name]
    first, last = map(int, steps.split(':'))
    scale = 1 if looks else size_of(name)
    size = '{}x{}'.format(*(2 * math.ceil(int(side) * scale / 2) for side in size.split('x')))
    call = [*shlex.split(how), '--quality', quality, '--size', size if quality else OLD, '--lines', 0, '--do', '1 safe']
    program = []
    for one in ('--second', '--third', '--fourth'):  # more controllers. The stage gives them to the program as they are
        if one in call:
            at = call.index(one)
            program, call[at:at + 2] = [*program, *call[at:at + 2]], []
    if '--hud' in call:
        call.remove('--hud')
    else:
        call.append('--bare')
    call += ['--shots', ','.join(str(first + (last - first - 1) * i // 4) for i in range(5)), '--across', 5, '--width', 400] if looks else ['--film', steps]
    made = play(name, call, program)
    kept = KEPT / (name + ('.png' if looks else '.mp4'))
    shutil.move(made / ('sheet.png' if looks else 'film.mp4'), kept)
    shutil.copy(made / 'log.txt', KEPT / f'{name}.txt')
    print(kept.relative_to(ROOT), flush=True)


def shape_at(step, scale):
    """How wide and high the window is so many steps after the first one"""
    number = max(i for i, (begins, _, _) in enumerate(SHAPES) if step >= begins)
    begins, *now = SHAPES[number]
    part = 1 - (1 - min(1, (step - begins + 1) / SLIDES)) ** 3 if number else 1
    before = SHAPES[number - 1][1:] if number else now
    return tuple(2 * round((a + (b - a) * part) * scale / 2) for a, b in zip(before, now))


def pulled(name, size, looks):
    """The film of such a window on a black ground, and the place of the window in each of its pictures"""
    first, long, quality, how = PULLED[name]
    wide, high = map(int, size.split('x'))
    scale = wide / 1920
    shapes = [shape_at(step, scale) for step in range(long)]
    pulls = [f'{first + i}:{one[0]}x{one[1]}' for i, one in enumerate(shapes) if i and one != shapes[i - 1]]
    steps = [begins + 40 for begins, _, _ in SHAPES] if looks else range(long)
    made, places = play(name, [*shlex.split(how), '--quality', quality, '--size', '{}x{}'.format(*shapes[0]), '--bare', '--lines', 0, '--shots', ','.join(str(first + step) for step in steps), '--limit', 1800],
                        ['--pull', ','.join(pulls)]), []
    call = ['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgb24', '-video_size', size, '-framerate', 60, '-i', '-',
            '-c:v', 'libx264', '-crf', 12, '-preset', 'veryfast', '-pix_fmt', 'yuv420p', KEPT / f'{name}.mp4']
    writer = None if looks else subprocess.Popen(list(map(str, call)), stdin=subprocess.PIPE)
    for number, step in enumerate(steps):
        picture = Image.open(made / f'shot_{first + step}.png').convert('RGB')
        if picture.size != shapes[step]:
            sys.exit(f'{name}: the picture of step {first + step} has {picture.size} and not {shapes[step]}')
        opens = max(0, (picture.height / high - HIGH / 1080) / (1 - HIGH / 1080))  # on its way to the whole frame it moves into the middle
        left, top = (wide - picture.width) // 2, round((LEVEL + (540 - LEVEL) * opens) * scale - picture.height / 2)
        whole = Image.new('RGB', (wide, high))
        whole.paste(picture, (left, top))
        places.append([left / wide, top / high, picture.width / wide, picture.height / high])
        if writer:
            writer.stdin.write(whole.tobytes())
            (made / f'shot_{first + step}.png').unlink()  # they are large, and there are hundreds of them
        else:
            whole.save(made / f'whole_{number}.png')
    if writer:
        writer.stdin.close()
        if writer.wait():
            sys.exit(f'{name}: no film')
        (KEPT / f'{name}.json').write_text(json.dumps({'places': places}))
    print(f'build/trailer/{name}', flush=True)


def drawing(name):
    """The old drawing of a whole room, for what lies beyond the old view when it leans back. Every dot is the middle one of nine pictures, so rain and leaves are gone."""
    room, corner, high, seen = ROOMS[name]
    whole = Image.new('RGB', (256, high))
    for top in [*range(0, high - 224, 200), high - 224]:
        steps = [330 + 14 * i for i in range(9)]
        made = play(name, ['--quality', 0, '--size', OLD, '--bare', '--lines', 0, '--shots', ','.join(map(str, steps)),
                           '--do', '1 day 5 10', '--do', '1 safe', '--do', '241 set oIntro alarm.1 4000', '--do', f'242 room {room}', '--do', '246 clear',
                           '--do', '300 set oCamera Override 1', '--do', f'300 set oCamera Y {corner + top}'])
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-pattern_type', 'glob', '-i', made / 'shot_*.png', '-vf', 'tmedian=4,scale=256:224:flags=area', '-frames:v', '1', made / 'part.png'], check=True)
        whole.paste(Image.open(made / 'part.png'), (0, top))
    whole.save(KEPT / f'{name}.png')
    (KEPT / f'{name}.json').write_text(json.dumps({'camera': [[0, seen]]}))
    print(f'build/trailer/{name}.png', flush=True)


def mosaic(size):
    """The small recordings beside each other, each in the thin line of gold that all windows of the trailer have: mosaic-4, -9, -16, and -16-old, which is how the same places were drawn"""
    wide, high = map(int, size.split('x'))
    edge, gap, line = (2 * round(one * wide / 3840) for one in (28, 14, 2))
    for across, old in ((2, ''), (3, ''), (4, ''), (4, '-old')):
        many, one, two = across * across, *(2 * ((side - 2 * edge - (across - 1) * gap) // across // 2) for side in (wide, high))
        call = ['ffmpeg', '-v', 'error', '-y']
        for number in range(1, many + 1):
            call += ['-i', KEPT / f'cell-{number:02}{old}.mp4']
        inner = f'{one - 2 * line}:{two - 2 * line}'
        parts = [f'[{i}:v]scale={inner}:force_original_aspect_ratio=increase:flags={"area" if old else "lanczos"},crop={inner},pad={one}:{two}:{line}:{line}:color=0xD8AE66[p{i}]' for i in range(many)]
        places = '|'.join(f'{i % across * (one + gap)}_{i // across * (two + gap)}' for i in range(many))
        around = f'pad={wide}:{high}:(ow-iw)/2:(oh-ih)/2:color=0x05080B'
        call += ['-filter_complex', ';'.join([*parts, ''.join(f'[p{i}]' for i in range(many)) + f'xstack=inputs={many}:layout={places}:fill=0x05080B,{around},format=yuv420p[out]']),
                 '-map', '[out]', '-an', '-c:v', 'libx264', '-crf', 14, '-preset', 'veryfast', KEPT / f'mosaic-{many}{old}.mp4']
        subprocess.run(list(map(str, call)), check=True)
        print(f'build/trailer/mosaic-{many}{old}.mp4', flush=True)


# Programs that play one adventure, each in a window of its own shape (cuts.js) with the picture of its own hero: first and last step, room, what happens, and the buttons
# of each of them. All steps are those of the first one, who invites the others
JOINED = {  # all four fight in one hall, so it does not matter who comes in as which hero
    'online': ('600:880', '1:6', ['1 safe', '559 as 1 room 6', '559 as 2 room 6', '559 as 3 room 6', '562 place 124 236', '563 as 1 place 156 250', '564 as 2 place 104 262', '565 as 3 place 136 276', '570 auto fight 400'],
               ['240:12:241', '604:12:612,616:0:620,634:0:638,660:15:676,682:0:686,704:0:708,740:14:752,760:0:764,800:0:804,830:12:842,850:0:854', '606:12:626,632:0:636,652:0:656,672:14:690,696:0:700,730:0:734,752:12:764,772:0:776,810:0:814,840:0:844',
                '600:12:616,622:0:626,646:0:650,668:15:684,690:0:694,716:0:720,744:12:760,768:0:772,806:0:810,836:0:840']),
}
LATER = 120  # the others are so many steps behind
WARM = 150  # so many pictures before the shot are drawn and thrown away: the first ones take seconds, and who is late gets the adventure sent anew and leaves steps out


def together(name, sizes):
    """One try. As which hero each of them has played, or nothing if somebody was lost"""
    sys.path.insert(0, str(ROOT / 'engine/tools'))
    import scene
    steps, room, do, press = JOINED[name]
    first, last = map(int, steps.split(':'))
    folder, running = ROOT / 'build/scenes' / f'trailer-{name}', []
    shutil.rmtree(folder, ignore_errors=True)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as line:
        line.bind(('127.0.0.1', 0))
        port = line.getsockname()[1]

    def begin(i, code=''):
        here, late, (floor, number) = folder / str(i), LATER if i else 0, room.split(':')
        (here / 'saves').mkdir(parents=True)
        commands = ['1 most 4', '1 bare', *(['2 menu'] if i else ['2 play 0', f'16 floor {floor}', f'200 room {number}', *do])]
        (here / 'saves/nova-stage.txt').write_text('\n'.join(sorted(commands, key=lambda one: int(one.split()[0]))) + '\n')
        (here / 'saves/options.ini').write_text(scene.options(4, 5).replace('Vol="1"', 'Vol="0"'))
        keys = ','.join(f'{int(down) - late}:{button}:{int(up) - late}' for down, button, up in (one.split(':') for one in press[i].split(',')))
        call = ['timeout', 600, BUILD / 'beyond', '--additions', BUILD / 'stage/beyond.pack', '--saves', here / 'saves', '--hidden', '--fast', '--strict', '--every-picture', '--seed', 6 + i,
                '--screen', '{}x{}'.format(*sizes[i]), '--steps', last - late + (2 if i else 3000), '--together', 'join:' + code if i else 'invite', '--through', f'home:{port}', '--input', keys,
                '--film', f'{first - WARM - late}:{last - late}', '-', os.environ['BEYOND_ORIGINAL']]
        write = ['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgba', '-video_size', '{}x{}'.format(*sizes[i]), '-framerate', 60, '-i', '-', '-c:v', 'libx264', '-crf', 6,
                 '-preset', 'veryfast', '-pix_fmt', 'yuv420p', here / 'film.mp4']
        with (here / 'log.txt').open('w') as log:
            game = subprocess.Popen(list(map(str, call)), stdout=subprocess.PIPE, stderr=log)
        running.append((game, subprocess.Popen(list(map(str, write)), stdin=game.stdout)))
        game.stdout.close()

    begin(0)
    until, invites = time.monotonic() + 90, None
    while not invites and time.monotonic() < until and running[0][0].poll() is None:
        invites = re.search(r'Together: code (\d+-\d+-\d+-\d+)', (folder / '0/log.txt').read_text(errors='replace'))
        time.sleep(0.05)
    for i in range(1, len(sizes)) if invites else ():
        begin(i, invites[1])  # all at once, or the invitation has ended
    for game, writer in running[1:]:
        game.wait()
        writer.wait()
    time.sleep(2)  # the first one stays until the others have their pictures. Then it has its own, too
    running[0][0].terminate()
    for one in running[0]:
        one.wait()
    logs = [(folder / str(i) / 'log.txt').read_text(errors='replace') for i in range(len(running))]
    places = [re.search(r'as place (\d)', log) for log in logs[1:]]
    steady = [all(int(step) <= first for step in re.findall(r'received step (\d+)', log)) and 'back home' not in log for log in logs]
    many = [pictures(folder / str(i) / 'film.mp4') for i in range(len(running))]
    print(f'{name}: heroes', *(place and place[1] for place in places), 'without a break', *steady, 'pictures', *many, flush=True)
    if len(running) < len(sizes) or not all(places) or not all(steady) or min(many) < last - first:
        return None
    for i, had in enumerate(many):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', folder / str(i) / 'film.mp4', '-vf', f'trim=start_frame={had - (last - first)},setpts=PTS-STARTPTS', '-c:v', 'libx264', '-crf', '12',
                        '-preset', 'fast', '-pix_fmt', 'yuv420p', folder / str(i) / 'shot.mp4'], check=True)
    return [0, *(int(place[1]) for place in places)]


def pictures(path):
    told = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=nb_frames', '-of', 'csv=p=0', path], stdout=subprocess.PIPE, text=True).stdout.strip() if path.exists() else ''
    return int(told) if told.isdigit() else 0


def joined(name, size):
    """NAME-0.mp4, NAME-1.mp4 … On a busy computer one of them can lose the others, so it is tried three times"""
    windows, scale, many = wanted()['windows'], int(size.split('x')[0]) / 1920, len(JOINED[name][3])
    sizes = [tuple(2 * round(side * scale / 2) for side in windows[f'{name}-{i}']) for i in range(many)]
    places = next(filter(None, (together(name, sizes) for _ in range(3))), None)
    if not places:
        sys.exit(f'{name}: somebody was lost in all three tries, see build/scenes/trailer-{name}/*/log.txt')
    KEPT.mkdir(parents=True, exist_ok=True)
    for i in range(many):
        shutil.move(ROOT / 'build/scenes' / f'trailer-{name}' / str(i) / 'shot.mp4', KEPT / f'{name}-{i}.mp4')
        print(f'build/trailer/{name}-{i}.mp4', flush=True)
    (KEPT / f'{name}.json').write_text(json.dumps({'places': places}))


def everything():
    """All recordings in their order: name, how it is made, and the row it comes from"""
    for name, row in SHOTS.items():
        yield name, film, row
    for name, row in PULLED.items():
        yield name, pulled, [row, SHAPES, SLIDES, LEVEL]
    for name, row in ROOMS.items():
        yield name, lambda name, size, looks: drawing(name), row
    for name, row in JOINED.items():
        yield name, lambda name, size, looks: joined(name, size), row
    yield 'mosaic', lambda name, size, looks: mosaic(size), [CELLS, 'gold']


def shown():
    """The names of all that the trailer shows"""
    seen = wanted()
    names = {*seen['films'], *(name.rsplit('-', 1)[0] for name in seen['windows'])}
    if any(name.startswith('mosaic') for name in names):
        names |= {'mosaic', *(name for name in SHOTS if name.startswith('cell-') and (not name.endswith('-old') or 'mosaic-16-old' in names))}
    return names


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('names', nargs='*')
    parser.add_argument('--size', default='1920x1080')
    parser.add_argument('--look', action='store_true')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--accept', action='store_true')
    parser.add_argument('--build', type=Path, default=BUILD)
    given = parser.parse_args()
    BUILD, needs = given.build.resolve(), shown()
    for one, make, row in everything():
        how, note = json.dumps([row, given.size, wanted()['films'].get(one, 1) if make is film and not one.endswith('old') else 1]), KEPT / f'{one}.how'
        if given.names:
            if not any(one.startswith(name) for name in given.names):
                continue
        elif one not in needs or (note.exists() and note.read_text() == how):
            continue
        if given.list:
            print(one)
            continue
        if given.accept:
            wide, needs_wide = width(KEPT / f'{one}.mp4'), int(given.size.split('x')[0]) * size_of(one)
            if make is not film or one.endswith('-old') or wide >= needs_wide:
                if wide or (KEPT / f'{one}.png').exists() or (KEPT / f'{one}.json').exists():
                    note.write_text(how)
            elif wide:
                print(f'{one}: {wide} pixels wide, the cut needs {needs_wide:.0f}')
            continue
        make(one, given.size, given.look)
        if not given.look:
            note.write_text(how)
