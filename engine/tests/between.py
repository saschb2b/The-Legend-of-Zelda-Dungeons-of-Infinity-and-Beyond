#!/usr/bin/env python3
"""What jumps does not glide in the pictures between two steps, in the real game: between.py PROGRAM PACK ORIGINAL [--quality 1,3]

SCENES are played with one more picture between every two steps, as for a display that is twice as fast as the game (docs/VIEW.md). While Link walks, that
picture has to be another one than both around it. But where he is put into another room, somewhere else in the same one or onto another floor, or an enemy
is, it must have nothing that neither of these two has: no camera and nobody on the way. Where two play and each has a half of the window, whoever walks
glides in his half, and whoever stands does not in the other one. PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder
`stage`. This needs Pillow.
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
# Where it begins, the commands, the buttons, the steps in which something jumps, and between which ones at least how much glides: in the whole window, or in
# its left half (0) or its right one (1). Nothing at all does where that is 0.
SCENES = {
    'through a door': ('1', ['200 room 7', '205 doors 0'], '230:12:256,256:14:300,300:13:362,362:15:406,406:13:500', (), ((235, 290, 0.0004), (470, 500, 0.04))),  # in the dark of a hall less of it differs
    'another room': ('1', ['200 room 7', '300 room 3', '301 clear', '350 room 7', '400 room 4', '401 clear'], '230:12:256,256:14:290', (300, 350, 400), ((235, 290, 0.0004),)),
    'somewhere else': ('1', ['200 room 7', '300 place 60 160', '350 place 190 130', '400 place 175 130'], '230:12:256,256:14:290', (300, 350, 400), ()),
    'another floor': ('1', ['200 room 7', '300 floor 2'], '230:12:256,256:14:290', (300, 351), ()),
    'an enemy': ('1', ['200 room 7', '210 spawn oEnemy_Goriya 40 10', '300 set oEnemy_Goriya x 1070', '350 set oEnemy_Goriya x 1210'], '230:12:256,256:14:290', (300, 350), ()),
    'the village': ('6', ['200 room 0', '300 room 3', '350 place 120 160'], '230:15:290', (300, 350), ((235, 290, 0.0004),)),
    'two rooms': ('1', ['200 room 7', '300 as 1 room 4', '302 as 1 clear'], '190:12:194,230:12:256,256:14:290,340:13:375,380:12:410,415:13:445', (),
                  ((345, 375, 0.0004, 0), (380, 410, 0.0004, 0), (330, 445, 0, 1))),
}
SECOND = {'two rooms': '202:1:206'}  # The buttons of the second player, who comes in with the first of them (docs/PARTY.md)


def play(given, folder, scene, quality):
    """All pictures from FIRST on, two for each step."""
    floor, commands, buttons, _, _ = SCENES[scene]
    folder.mkdir(parents=True)
    lines = ['1 day 12 25', '2 play 0', f'16 floor {floor}', '199 safe', '206 bare', *commands]  # on this day the same seed has other rooms, and the ways are for those
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(lines, key=lambda line: int(line.split()[0]))) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', f'{WIDE}x{HIGH}',
            '--steps', str(LAST + 1), '--between', '1', '--input', buttons, *(['--second', SECOND[scene]] if scene in SECOND else []), '--film', f'{FIRST}:{LAST}', '-', given.original]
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


def share(mask, half=None):
    if half is not None:
        mask = mask.crop((half * WIDE // 2, 0, (half + 1) * WIDE // 2, HIGH))
    return mask.histogram()[255] / (mask.width * mask.height)


def four_pictures(given, folder, quality, menu, tell):
    """The camera in the title and the rain behind the menu at 240 Hz. Every fourth picture must still be the one at 60 Hz."""
    first, count = (180 if menu else 380), 12
    size = 320 * 240 * 4
    name = 'main menu' if menu else 'title'

    def film(between):
        home = folder / str(between)
        home.mkdir(parents=True)
        (home / 'nova-stage.txt').write_text('1 day 5 10\n' + ('2 menu\n' if menu else ''))
        (home / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
        call = [given.program, '--additions', given.pack, '--saves', str(home), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', '320x240',
                '--steps', str(first + count), '--between', str(between), '--film', f'{first}:{first + count - 1}', '-', given.original]
        with (home / 'log.txt').open('w') as log:
            data = subprocess.run(call, check=True, stdout=subprocess.PIPE, stderr=log, timeout=900).stdout
        if len(data) != count * (between + 1) * size:
            sys.exit(f'{name}: missing pictures, see {home}/log.txt')
        return [data[i:i + size] for i in range(0, len(data), size)]

    ordinary, fast = film(0), film(3)
    moving = sum(len(set(fast[i:i + 4])) == 4 for i in range(0, len(fast), 4))
    tell(moving == count, f'{name}, quality {quality}: four distinct pictures in {moving} of {count} steps')
    tell(ordinary == fast[3::4], f'{name}, quality {quality}: every fourth picture matches 60 Hz')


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
        for quality in given.quality.split(',') if given.only in (None, 'title') else ():
            for menu in (False, True):
                four_pictures(given, Path(given.keep or passing) / f'{"menu" if menu else "title"}, quality {quality}', quality, menu, tell)
        for scene, (_, _, _, jumps, ways) in SCENES.items():
            for quality in given.quality.split(',') if given.only in (None, scene) else ():
                folder = Path(given.keep or passing) / f'{scene}, quality {quality}'
                before = middle = None
                new, neither = {}, {}  # Of each step: so much of its picture is new, and so much of the one in between is like neither that nor the last,
                halves = {}            # also in each half of the window
                for number, picture in enumerate(play(given, folder, scene, quality)):
                    if number % 2 == 0:
                        middle = picture
                        continue
                    step = FIRST + number // 2
                    if before:
                        new[step] = share(unlike(before, picture))
                        between = ImageChops.darker(unlike(before, middle), unlike(middle, picture))
                        neither[step], halves[step] = share(between), (share(between, 0), share(between, 1))
                        if given.keep and neither[step] > MOST and any(0 <= step - jump < AFTER for jump in jumps):
                            for name, one in (('1', before), ('2', middle), ('3', picture)):
                                one.save(folder / f'{step}_{name}.png')
                    before = picture
                for jump in jumps:
                    steps = range(jump, jump + AFTER)
                    much, most = max(new[step] for step in steps), max(neither[step] for step in steps)
                    tell(much >= JUMP and most <= MOST, f'{scene}, quality {quality}, step {jump}: {much:.1%} is new at once, and {most:.2%} was on its way')
                for first, last, least, *half in ways:
                    much = {step: halves[step][half[0]] if half else neither[step] for step in range(first, last)}
                    where = f'{scene}, quality {quality}, steps {first} to {last}' + (f', {("left", "right")[half[0]]} half' if half else '')
                    if least:
                        steps = [step for step in much if much[step] >= least]
                        tell(len(steps) > 0.9 * len(much), f'{where}: in {len(steps)} of {len(much)} everything is on its way')
                    else:
                        tell(max(much.values()) <= MOST, f'{where}: nobody moves, and {max(much.values()):.2%} is like neither step')
                if given.keep:
                    (folder / 'steps.txt').write_text(''.join(f'{step} {new[step]:.3%} {neither[step]:.3%} {halves[step][0]:.3%} {halves[step][1]:.3%}\n' for step in new))
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
