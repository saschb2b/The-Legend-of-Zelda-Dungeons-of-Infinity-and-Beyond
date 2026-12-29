#!/usr/bin/env python3
"""Records the shots of the trailer from the running game, each as build/trailer/NAME.mp4. Every one is a row of SHOTS and can be filmed again at any time.

  film.py NAME…             these shots (forest films all that begin with "forest"), all of them without a name
  film.py --size 3840x2160  for the last cut. The old drawing keeps its size
  film.py --look NAME       only a sheet with five pictures of each, build/trailer/NAME.png
"""
import argparse
import json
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


def hall(room, x, y, seed=''):
    """A walk towards the north wall of a room of the castle, seen from behind him. The eye rises from the floor to the windows."""
    return (f'--at {room} {seed} --do "1 set global NovaCamera 1" --do "202 clear" --do "203 place {x} {y}" --do "204 face up" --do "206 auto gaze 0" '
            '--do "230 set global NovaThirdHandY -0.5" --do "262 set global NovaThirdHandY 0" --input 280:12:392')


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
STATUES = '--input 240:12:640,390:15:402'  # one walk between them and over the bridge, in four seasons
# The arrival of the last floor. It comes by itself when he goes there from the one before
SKY = '--at 12:54 --do "202 face up" --do "590 floor 13" --do "776 set global NovaThirdTurn 0" --do "776 face up"'

# Name: first and last step, quality (0 is the old drawing, 4 the best one), and what happens
SHOTS = {
    'forest-old': ('320:1006', 0, f'{RAIN} {WALK} {OLD_EYE}'),
    'forest': ('850:1240', 4, f'{RAIN} {WALK} {EYE} {BEHIND}'),
    'forest-above': ('1078:1112', 4, f'{RAIN} {WALK} {EYE}'),
    'glimpse-old': ('400:460', 0, f'{RAIN} {WALK} {FLASH}'),
    'glimpse': ('400:460', 4, f'{RAIN} {WALK} {FLASH}'),

    'castle-dais': ('296:540', 4, hall('1:7', 128, 200)),
    'castle-hall-old': ('280:470', 0, HALL),
    'castle-hall': ('280:470', 4, HALL),
    'castle-windows': ('296:486', 4, hall('1:8', 128, 200)),
    'castle-pool-old': ('280:470', 0, POOL),
    'castle-pool': ('280:470', 4, POOL),

    # Every run is another one
    'run-door': ('250:340', 4, behind('1:2', 128, 120, '--do "202 clear" --do "240 auto door top"')),
    'run-chest': ('352:432', 4, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --do "204 set oItem_Treasure ContentsObj 18" --input 352:12:366,372:1:376'),
    'run-shop': ('250:330', 4, '--at 6:14 --input 250:12:300'),
    'run-fight': ('262:352', 4, behind('1:2', 128, 190, '--do "240 auto door top"')),  # two soldiers are in his way
    'run-rupees': ('250:350', 4, behind('8:8', 128, 182, '--input 245:12:350')),
    'run-square': ('300:400', 4, f'--at 6:1 {day(5, 10, 11)} --do "202 place 226 446" --input 296:14:400'),
    'run-wheel': ('280:370', 4, behind('8:16', 128, 200, '--input 260:12:300')),
    'run-mines': ('855:955', 4, '--at 10:0'),
    'run-tent': ('240:400', 4, '--at s6 --do "210 set global DB_ExitCode 1" --do "210 set oSaveTent DB_Started 1" --do "213 set oSaveTent alarm.0 4000" --do "216 face down"'),  # he has said Yes to a rest, and his fire burns

    'village-morning': ('250:480', 4, behind('6:0', 258, 268, f'{day(5, 10, 7, 30)} --input 245:12:480', turn=90, tilt='380:60')),
    'village-spring': ('260:640', 4, behind('6:3', 280, 340, f'{day(4, 12, 11)} {STATUES}')),
    'village-summer': ('260:640', 4, behind('6:3', 280, 340, f'{day(6, 28, 13)} {STATUES}')),
    'village-autumn': ('260:640', 4, behind('6:3', 280, 340, f'{day(11, 5, 15, 30)} {STATUES}')),
    'village-winter': ('260:640', 4, behind('6:3', 280, 340, f'{day(12, 20, 16, 30)} {STATUES}')),
    'village-night': ('250:450', 4, behind('6:0', 258, 268, f'{day(5, 10, 23)} --do "207 give Lamp" --do "208 equip Lamp" --do "210 use Lamp" --do "212 set global NovaThirdTurn 100" --input 245:12:450', turn=90)),
    'village-hearth': ('260:460', 4, behind('6:8', 128, 190, f'{day(5, 10, 22)} --input 280:12:330')),
    'village-library': ('260:380', 4, behind('6:15', how=f'{day(5, 10, 22)} --input 270:12:330')),
    'village-feast': ('260:380', 4, behind('6:21', how=f'{day(5, 10, 19)} --input 270:12:330')),

    'arcade-hall': ('250:410', 4, behind('6:7', 256, 480, '--input 240:12:420')),
    'arcade-dance': ('300:460', 4, behind('6:7', 275, 383, '--input 300:14:306,324:15:330,348:15:354,372:14:378,396:12:402,420:13:426,444:14:450')),
    'arcade-tower': ('260:430', 4, behind('6:7', 256, 236, '--do "205 give Rupee 0 50" --do "210 give Sword 1" --do "215 auto beside oNovaFairTower below" --input 260:1:263,297:1:300')),
    'arcade-cucco': ('250:420', 4, behind('6:7', 450, 284, '--do "205 give Rupee 0 50" --input 240:1:243')),

    # Further down: each in another colour, and no names
    'deep-sand': ('300:410', 4, behind('7:8', 128, 168, '--do "202 clear" --input 280:12:410')),
    'deep-green': ('300:410', 4, behind('8:31', how='--do "202 clear" --input 270:12:410')),
    'deep-lake': ('300:410', 4, behind('9:15', 128, 200, '--do "202 clear" --input 280:12:410')),
    'deep-torches': ('300:410', 4, behind('10:2', 128, 400, '--do "202 clear" --input 280:12:410')),
    'deep-fountain': ('300:410', 4, behind('11:8', 128, 200, '--do "202 clear" --input 280:12:350')),

    'sky-arrival': ('640:800', 4, SKY),  # the flight over the clouds is longer than these steps, the game waits for it
    'sky-door': ('920:1110', 4, SKY + ' --do "240 set global NovaCamera 1" --input 800:12:1100'),
}

CLOSER = {'run-tent': 2}  # recorded so many times as large, because the cut shows only a part of it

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
    (320, f'--at 6:1 {day(5, 10, 11)} --do "202 place 232 430" --input 330:13:380,400:14:460 --second 240:1:244,340:15:400,410:13:470'),  # two on one screen
    (290, POOL),
    (352, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --input 352:12:366,372:1:376'),
]
for number, (first, how) in enumerate(CELLS, 1):
    SHOTS[f'cell-{number:02}'] = (f'{first}:{first + 290}', 3, how)
    SHOTS[f'cell-{number:02}-old'] = (f'{first}:{first + 290}', 0, how)

# Name: room, its upper edge in the world, how high it is, and where our view begins in it in the opening
ROOMS = {'forest-room': (1, 512, 512, 98)}


def film(name, size, looks):
    steps, quality, how = SHOTS[name]
    first, last = map(int, steps.split(':'))
    scale = 0.5 if name.startswith('cell-') else CLOSER.get(name, 1) if not looks else 1
    size = '{}x{}'.format(*(round(int(side) * scale) for side in size.split('x')))
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', *shlex.split(how), '--quality', quality, '--size', size if quality else OLD, '--lines', 0, '--do', '1 safe']
    program = []
    if '--second' in call:  # another controller. The stage gives that to the program as it is
        at = call.index('--second')
        program, call[at:at + 2] = ['--', *call[at:at + 2]], []
    if '--hud' in call:
        call.remove('--hud')
    else:
        call.append('--bare')
    call += ['--shots', ','.join(str(first + (last - first - 1) * i // 4) for i in range(5)), '--across', 5, '--width', 400] if looks else ['--film', steps]
    call += program
    subprocess.run(list(map(str, call)), check=True, stdout=subprocess.DEVNULL)
    made = ROOT / 'build/scenes' / f'trailer-{name}'
    KEPT.mkdir(parents=True, exist_ok=True)
    kept = KEPT / (name + ('.png' if looks else '.mp4'))
    shutil.move(made / ('sheet.png' if looks else 'film.mp4'), kept)
    shutil.copy(made / 'log.txt', KEPT / f'{name}.txt')
    print(kept.relative_to(ROOT), flush=True)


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
    for one in ROOMS:
        if not given.look and (not given.names or any(one.startswith(name) for name in given.names)):
            drawing(one)
    if not given.look and (not given.names or 'mosaic' in given.names):
        mosaic(given.size)
