#!/usr/bin/env python3
"""What jumps does not glide in the pictures between two steps, in the real game: between.py PROGRAM PACK ORIGINAL [--quality 1,3]

SCENES are played with one more picture between every two steps, as for a display that is twice as fast as the game (docs/VIEW.md). While Link walks, that
picture has to be another one than both around it. But where he is put into another room, somewhere else in the same one or onto another floor, or an enemy
is, it must have nothing that neither of these two has: no camera and nobody on the way. PACK has to have the staging commands: `tools/scene.py --build`
makes one in its folder `stage`. This needs Pillow.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

WIDE, HIGH = 512, 448
FIRST, LAST = 225, 640
UNLIKE = 24                 # A pixel is another one if a colour of it is so much brighter or darker
MOST = 0.004                # So much of a picture may be like neither of both where something jumps: flames and what else has its own time
JUMP = 0.002                # At least so much is new there
AFTER = 5                   # In so many steps from its command on it does so
# Where it begins, the commands, the buttons, the steps in which something jumps, and between which ones at least how much glides
SCENES = {
    'through a door': ('1', ['200 room 7', '205 doors 0'], '230:12:256,256:14:300,300:13:362,362:15:406,406:13:500', (), ((235, 290, 0.0004), (470, 500, 0.04))),  # in the dark of a hall less of it differs
    'another room': ('1', ['200 room 7', '300 room 3', '301 clear', '350 room 7', '400 room 4', '401 clear'], '230:12:256,256:14:290', (300, 350, 400), ((235, 290, 0.0004),)),
    'somewhere else': ('1', ['200 room 7', '300 place 60 160', '350 place 190 130', '400 place 175 130'], '230:12:256,256:14:290', (300, 350, 400), ()),
    'another floor': ('1', ['200 room 7', '300 floor 2'], '230:12:256,256:14:290', (300, 351), ()),
    'an enemy': ('1', ['200 room 7', '210 spawn oEnemy_Goriya 40 10', '300 set oEnemy_Goriya x 1070', '350 set oEnemy_Goriya x 1210'], '230:12:256,256:14:290', (300, 350), ()),
    'the village': ('6', ['200 room 0', '300 room 3', '350 place 120 160'], '230:15:290', (300, 350), ((235, 290, 0.0004),)),
}


def play(given, folder, scene, quality):
    """All pictures from FIRST on, two for each step."""
    floor, commands, buttons, _, _ = SCENES[scene]
    folder.mkdir(parents=True)
    lines = ['1 day 12 25', '2 play 0', f'16 floor {floor}', '199 safe', '206 bare', *commands]  # on this day the same seed has other rooms, and the ways are for those
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(lines, key=lambda line: int(line.split()[0]))) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', f'{WIDE}x{HIGH}',
            '--steps', str(LAST + 1), '--between', '1', '--input', buttons, '--film', f'{FIRST}:{LAST}', '-', given.original]
    with (folder / 'log.txt').open('w') as log, subprocess.Popen(call, stdout=subprocess.PIPE, stderr=log) as game:
        while len(raw := game.stdout.read(WIDE * HIGH * 4)) == WIDE * HIGH * 4:
            yield Image.frombytes('RGBA', (WIDE, HIGH), raw).convert('RGB')
        if code := game.wait(timeout=900):
            sys.exit(f'{scene}: the game ended with {code}, see {folder}/log.txt')
    if problems := [line for line in (folder / 'log.txt').read_text(errors='replace').splitlines() if line.startswith('[stage]') and 'error' in line]:
        sys.exit(f'{scene}: {problems[0]}')


def unlike(one, other):
    """White where both are not the same."""
    red, green, blue = ImageChops.difference(one, other).split()
    return ImageChops.lighter(ImageChops.lighter(red, green), blue).point(lambda much: 255 * (much > UNLIKE))


def share(mask):
    return mask.histogram()[255] / (WIDE * HIGH)


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--only', help='one of the scenes')
    words.add_argument('--keep', help='a new folder for the logs, and for the pictures of what is wrong')
    given = words.parse_args()
    wrong = 0

    def tell(good, text):
        nonlocal wrong
        wrong += not good
        print(text if good else f'WRONG {text}', flush=True)

    with tempfile.TemporaryDirectory() as passing:
        for scene, (_, _, _, jumps, ways) in SCENES.items():
            for quality in given.quality.split(',') if given.only in (None, scene) else ():
                folder = Path(given.keep or passing) / f'{scene}, quality {quality}'
                before = middle = None
                new, neither = {}, {}  # Of each step: so much of its picture is new, and so much of the one in between is like neither that nor the last
                for number, picture in enumerate(play(given, folder, scene, quality)):
                    if number % 2 == 0:
                        middle = picture
                        continue
                    step = FIRST + number // 2
                    if before:
                        new[step] = share(unlike(before, picture))
                        neither[step] = share(ImageChops.darker(unlike(before, middle), unlike(middle, picture)))
                        if given.keep and neither[step] > MOST and any(0 <= step - jump < AFTER for jump in jumps):
                            for name, one in (('1', before), ('2', middle), ('3', picture)):
                                one.save(folder / f'{step}_{name}.png')
                    before = picture
                for jump in jumps:
                    steps = range(jump, jump + AFTER)
                    much, most = max(new[step] for step in steps), max(neither[step] for step in steps)
                    tell(much >= JUMP and most <= MOST, f'{scene}, quality {quality}, step {jump}: {much:.1%} is new at once, and {most:.2%} was on its way')
                for first, last, least in ways:
                    steps = [step for step in range(first, last) if neither[step] >= least]
                    tell(len(steps) > 0.9 * (last - first), f'{scene}, quality {quality}, steps {first} to {last}: in {len(steps)} of {last - first} everything is on its way')
                if given.keep:
                    (folder / 'steps.txt').write_text(''.join(f'{step} {new[step]:.3%} {neither[step]:.3%}\n' for step in new))
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
