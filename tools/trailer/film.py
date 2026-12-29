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
# the name above him: 15 dots in the old drawing and 30 in ours, so that he stands on the same spot of the screen in both. From step 1034 on it sinks behind him.
WALK = '--input 240:12:656,303:15:352,644:14:704,694:12:807,778:15:814 --do "828 face down" --do "860 use Lamp" --do "1022 face up"'
OLD_EYE = glide((631, 800), (644, 779), (656, 768), (694, 768), (704, 763), (778, 653), (807, 625))
EYE = glide((620, 800), (644, 764), (656, 753), (694, 753), (704, 748), (778, 638), (807, 610))
RAIN = '--do "1 day 5 10" --do "239 give Lamp" --do "239 equip Lamp" --do "239 set oIntro alarm.1 4000"'
BEHIND = ('--do "1030 set oIntro alarm.1 100" --do "1136 set oIntro alarm.1 4000" --do "1034 set global NovaCamera 1" --do "1035 auto gaze 0" --do "1040 auto stick 166 224 168 150 150 112" '
          '--do "1056 set global NovaThirdHandY -0.6" --do "1100 set oCamera Override 0" --do "1106 set global NovaThirdHandY 0"')

def hall(room, x, y, seed=''):
    """A walk towards the north wall of a room of the castle, seen from behind him. The eye rises from the floor to the windows."""
    return (f'--at {room} {seed} --do "1 set global NovaCamera 1" --do "202 clear" --do "203 place {x} {y}" --do "204 face up" --do "206 auto gaze 0" '
            '--do "230 set global NovaThirdHandY -0.5" --do "262 set global NovaThirdHandY 0" --input 280:12:460')


# Name: first and last step, quality (0 is the old drawing, 4 the best one), and what happens
FLASH = '--do "240 set oIntro alarm.1 170" --do "416 set oIntro alarm.1 4000"'  # lightning at step 410
SHOTS = {
    'forest-old': ('320:1006', 0, f'{RAIN} {WALK} {OLD_EYE}'),
    'forest': ('850:1240', 4, f'{RAIN} {WALK} {EYE} {BEHIND}'),
    'forest-above': ('1030:1064', 4, f'{RAIN} {WALK} {EYE}'),
    'glimpse-old': ('400:460', 0, f'{RAIN} {WALK} {FLASH}'),
    'glimpse': ('400:460', 4, f'{RAIN} {WALK} {FLASH}'),
    'castle-dais': ('296:476', 4, hall('1:7', 128, 200)),
}

# Name: room, its upper edge in the world, how high it is, and where our view begins in it in the opening
ROOMS = {'forest-room': (1, 512, 512, 98)}


def film(name, size, looks):
    steps, quality, how = SHOTS[name]
    first, last = map(int, steps.split(':'))
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'trailer-{name}', *shlex.split(how), '--quality', quality, '--size', size if quality else OLD, '--lines', 0, '--do', '1 safe']
    if '--hud' in call:
        call.remove('--hud')
    else:
        call.append('--bare')
    call += ['--shots', ','.join(str(first + (last - first - 1) * i // 4) for i in range(5)), '--across', 5, '--width', 640] if looks else ['--film', steps]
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
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-pattern_type', 'glob', '-i', made / 'shot_*.png', '-vf', 'tmedian=4,select=eq(n\\,4),scale=256:224:flags=area', '-frames:v', '1', made / 'part.png'], check=True)
        whole.paste(Image.open(made / 'part.png'), (0, top))
    KEPT.mkdir(parents=True, exist_ok=True)
    whole.save(KEPT / f'{name}.png')
    (KEPT / f'{name}.json').write_text(json.dumps({'camera': [[0, seen]]}))
    print(f'build/trailer/{name}.png', flush=True)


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
