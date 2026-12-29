#!/usr/bin/env python3
"""Records the shots of the trailer from the running game, each as build/trailer/NAME.mp4. Every one is a row of SHOTS and can be filmed again at any time.

  film.py NAME…             these shots (forest films all that begin with "forest"), all of them without a name
  film.py --size 3840x2160  for the last cut. The old drawing keeps its size
  film.py --look NAME       only a sheet with five pictures of each, build/trailer/NAME.png
"""
import argparse
import json
import math
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
KEPT = ROOT / 'build/trailer'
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
OLD_EYE = glide((631, 800), (644, 779), (656, 768), (694, 768), (704, 763), (778, 653), (807, 625))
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

    'arcade-hall': ('250:440', 4, '--at 6:7 --do "203 place 256 480" --do "204 face up" --input 240:12:420'),
    'arcade-dance': ('300:460', 4, '--at 6:7 --do "203 place 275 383" --do "204 face up" --input 300:14:306,324:15:330,348:15:354,372:14:378,396:12:402,420:13:426,444:14:450'),
    'arcade-tower': ('260:430', 4, '--at 6:7 --do "203 place 256 236" --do "205 give Rupee 0 50" --do "210 give Sword 1" --do "215 auto beside oNovaFairTower below" --input 260:1:263,297:1:300'),
    'arcade-cucco': ('250:420', 4, '--at 6:7 --do "203 place 450 284" --do "204 face up" --do "205 give Rupee 0 50" --input 240:1:243'),

    # Four who fight by themselves on one screen, and then each goes his way. With three of them the map stands in the fourth part, and it must not come as far as its name
    'together-one': ('360:540', 4, '--at 8:31 --hud --do "2 most 4" --do "199 give Sword 1" --do "210 auto party 4" --do "330 place 300 146" --do "331 as 1 place 338 160" --do "332 as 2 place 306 186" --do "333 as 3 place 344 124" '
                     '--do "335 auto fight 400" --do "336 as 1 auto fight 400" --do "337 as 2 auto fight 400" --do "338 as 3 auto fight 400" --do "450 as 1 room 16" --do "480 as 2 room 8" --do "495 as 3 room 20" --input 240:12:241'),

    # Further down: each in another colour, and no names
    'deep-sand': ('300:410', 4, '--at 7:2 --do "202 clear" --do "203 near 128 384" --do "204 face up" --input 290:12:410'),
    'deep-ruins': ('300:410', 4, '--at 8:31 --do "202 clear" --do "203 place 262 138" --do "204 face right" --input 290:15:322'),
    'deep-lake': ('300:410', 4, '--at 9:6 --do "202 clear" --do "203 place 66 188" --do "204 face right" --input 290:15:392'),
    'deep-falls': ('300:410', 4, '--at 10:6 --do "202 clear" --input 290:15:330'),
    'deep-fountain': ('300:410', 4, '--at 11:8 --do "202 clear" --do "203 place 128 180" --do "204 face up" --input 290:12:330'),

    # The castle in the sky, behind him
    'sky-arrival': ('640:800', 4, SKY),  # the flight over the clouds is longer than these steps, the game waits for it
    'sky-door': ('920:1110', 4, SKY + ' --input 800:12:1100'),
}

# One program whose window is pulled into another shape at each of these steps, within SLIDES of them: its first step, its last one, and (step, wide, high) in a
# picture of 1920x1080. A film ends when the window changes, so this one is put together from single pictures, and a list says where the window is in each.
SLIDES, LEVEL = 12, 462  # LEVEL: the middle of the window. The names of the systems stand below it
SHAPES = [(0, 382, 828), (60, 736, 828), (120, 828, 828), (180, 1104, 828), (240, 1324, 828), (300, 1472, 828), (360, 1728, 740), (420, 1920, 1080)]
PULLED = {
    'any-screen': (700, 480, 4, '--raw'),  # the title of the game, where he walks towards the castle for ever and the name finds its own place
}

# The mosaic: sixteen places from above, each from this step on. All of them are recorded in both views, and the first four and nine are seen alone before
CELLS = [
    (900, '--at 10:0'),
    (300, '--at 1:9 --do "199 give Sword 1" --do "240 auto fight 500"'),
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
    (352, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --input 352:12:366,372:1:376'),
]
for number, (first, how) in enumerate(CELLS, 1):
    SHOTS[f'cell-{number:02}'] = (f'{first}:{first + 290}', 3, how)
    SHOTS[f'cell-{number:02}-old'] = (f'{first}:{first + 290}', 0, how)

# Name: room, its upper edge in the world, how high it is, and where our view begins in it in the opening
ROOMS = {'forest-room': (1, 512, 512, 98)}


def closest():
    """How wide the smallest part is that cuts.js shows of each recording, so that it is recorded as large as that needs"""
    ask = """import {CUTS} from './tools/trailer/cuts.js'; const all = {};
        for (const {part, film, ours, films = []} of CUTS.trailer.shots) if (part) for (const name of [film, ours, ...films]) if (name) all[name] = Math.min(...part.map(one => one[2]));
        console.log(JSON.stringify(all));"""
    return json.loads(subprocess.run(['node', '--input-type=module', '-e', ask], cwd=ROOT, check=True, stdout=subprocess.PIPE).stdout)


def film(name, size, looks):
    steps, quality, how = SHOTS[name]
    first, last = map(int, steps.split(':'))
    scale = 0.5 if name.startswith('cell-') else 1 / closest().get(name, 1) if not looks else 1
    size = '{}x{}'.format(*(2 * math.ceil(int(side) * scale / 2) for side in size.split('x')))
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', *shlex.split(how), '--quality', quality, '--size', size if quality else OLD, '--lines', 0, '--do', '1 safe']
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
    call += ['--', *program] if program else []
    subprocess.run(list(map(str, call)), check=True, stdout=subprocess.DEVNULL)
    made = ROOT / 'build/scenes' / f'trailer-{name}'
    KEPT.mkdir(parents=True, exist_ok=True)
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
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', *shlex.split(how), '--quality', quality, '--size', '{}x{}'.format(*shapes[0]), '--bare', '--lines', 0,
            '--shots', ','.join(str(first + step) for step in steps), '--limit', 1200, '--', '--pull', ','.join(pulls)]
    subprocess.run(list(map(str, call)), check=True, stdout=subprocess.DEVNULL)
    made, places = ROOT / 'build/scenes' / f'trailer-{name}', []
    KEPT.mkdir(parents=True, exist_ok=True)
    call = ['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgb24', '-video_size', size, '-framerate', 60, '-i', '-',
            '-c:v', 'libx264', '-crf', 12, '-preset', 'veryfast', '-pix_fmt', 'yuv420p', KEPT / f'{name}.mp4']
    writer = None if looks else subprocess.Popen(list(map(str, call)), stdin=subprocess.PIPE)
    for number, step in enumerate(steps):
        picture = Image.open(made / f'shot_{first + step}.png').convert('RGB')
        if picture.size != shapes[step]:
            sys.exit(f'{name}: the picture of step {first + step} has {picture.size} and not {shapes[step]}')
        opens = max(0, (picture.height / high - 828 / 1080) / (1 - 828 / 1080))  # on its way to the whole frame it moves into the middle
        left, top = (wide - picture.width) // 2, round((LEVEL + (540 - LEVEL) * opens) * scale - picture.height / 2)
        whole = Image.new('RGB', (wide, high))
        whole.paste(picture, (left, top))
        places.append([left / wide, top / high, picture.width / wide, picture.height / high])
        if writer:
            writer.stdin.write(whole.tobytes())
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
        call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', '--quality', 0, '--size', OLD, '--bare', '--lines', 0, '--shots', ','.join(map(str, steps)),
                '--do', '1 day 5 10', '--do', '1 safe', '--do', '241 set oIntro alarm.1 4000', '--do', f'242 room {room}', '--do', '246 clear',
                '--do', '300 set oCamera Override 1', '--do', f'300 set oCamera Y {corner + top}']
        subprocess.run(list(map(str, call)), check=True, stdout=subprocess.DEVNULL)
        made = ROOT / 'build/scenes' / f'trailer-{name}'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-pattern_type', 'glob', '-i', made / 'shot_*.png', '-vf', 'tmedian=4,scale=256:224:flags=area', '-frames:v', '1', made / 'part.png'], check=True)
        whole.paste(Image.open(made / 'part.png'), (0, top))
    KEPT.mkdir(parents=True, exist_ok=True)
    whole.save(KEPT / f'{name}.png')
    (KEPT / f'{name}.json').write_text(json.dumps({'camera': [[0, seen]]}))
    print(f'build/trailer/{name}.png', flush=True)


def mosaic(size):
    """The small recordings beside each other: mosaic-4, -9, -16, and -16-old, which is how the same places were drawn"""
    wide, high = map(int, size.split('x'))
    for across, old in ((2, ''), (3, ''), (4, ''), (4, '-old')):
        many, one, two = across * across, wide // across, high // across
        call = ['ffmpeg', '-v', 'error', '-y']
        for number in range(1, many + 1):
            call += ['-i', KEPT / f'cell-{number:02}{old}.mp4']
        cut = 'crop=iw:iw*9/16,' if old else ''  # the old picture is as high as a television of its time
        parts = [f'[{i}:v]{cut}scale={one}:{two}:flags={"area" if old else "lanczos"}[p{i}]' for i in range(many)]
        places = '|'.join(f'{i % across * one}_{i // across * two}' for i in range(many))
        lines = f'drawgrid=w={one}:h={two}:t={max(2, wide // 480)}:c=black@1'
        call += ['-filter_complex', ';'.join([*parts, ''.join(f'[p{i}]' for i in range(many)) + f'xstack=inputs={many}:layout={places},{lines},format=yuv420p[out]']),
                 '-map', '[out]', '-an', '-c:v', 'libx264', '-crf', 14, '-preset', 'veryfast', KEPT / f'mosaic-{many}{old}.mp4']
        subprocess.run(list(map(str, call)), check=True)
        print(f'build/trailer/mosaic-{many}{old}.mp4', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('names', nargs='*')
    parser.add_argument('--size', default='1920x1080')
    parser.add_argument('--look', action='store_true')
    given = parser.parse_args()
    for one in SHOTS:
        if not given.names or any(one.startswith(name) for name in given.names):
            film(one, given.size, given.look)
    for one in PULLED:
        if not given.names or any(one.startswith(name) for name in given.names):
            pulled(one, given.size, given.look)
    for one in ROOMS:
        if not given.look and (not given.names or any(one.startswith(name) for name in given.names)):
            drawing(one)
    if not given.look and (not given.names or 'mosaic' in given.names):
        mosaic(given.size)
