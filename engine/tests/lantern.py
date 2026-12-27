#!/usr/bin/env python3
"""The lantern at Link's belt dangles, comes to rest, and is there when it should be: lantern.py PROGRAM PACK ORIGINAL [--quality 1]

Link stands, walks to every side, stops, strikes and spins, all in an empty room, and the game says in every step where his lantern hangs
(game/scripts/NovaLantern.gml). At most two pixels from its place, behind him when he begins to walk and before him when he stops, and then to and fro less
and less until it hangs still. When he comes to us it is behind him, looks out less as he walks than when he stands, and swings out when he stops. When he goes
away from us it stays on his back. It is gone in the step in which he puts on his cape or has no lamp any more, and in the flat view it never is there.
Somebody who has switched it off (`Options > Game > Lantern on belt`) sees the same pictures without these few pixels, and his light hangs where it did.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. This needs Pillow.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

UP, DOWN, LEFT, RIGHT = 12, 13, 14, 15
SIDES = {'down': (DOWN, 1), 'left': (LEFT, 1), 'up': (UP, -1), 'right': (RIGHT, -1)}  # the button, and on which side of the picture the lantern hangs then
BEGIN, WALKS, RESTS = 260, 45, 130     # steps
STRIKE, SPIN, WITHOUT, CAPE, END = 1000, 1130, 1400, 1440, 1520
LAMP = 24                              # ItemClass.Lamp in game/scripts/__Items.gml
SHOTS = {side: BEGIN + (i + 1) * (WALKS + RESTS) - 5 for i, side in enumerate(SIDES)}  # a picture of each side, in which it hangs still
UNLIKE = 40                            # A pixel is another one if a colour of it is so much brighter or darker. The soft glow around its flame is less
WIDEST = 12                            # so many pixels of 320 x 240 it is wide and high at most


def play(given, folder, quality, wanted=True):
    """What the game says of the lantern after each step: how far it swings, and where its flame is. `wanted` is what the player has chosen in the options"""
    folder.mkdir(parents=True)
    lines = ['1 day 5 10', '2 play 0', '3 safe', '16 floor 1', '200 room 4', '204 give Sword 2', '205 clear', '207 place 128 100', f'{SPIN - 2} face down', f'{WITHOUT} call Inventory_DeleteItemClass {LAMP}',
             f'{WITHOUT + 20} give Lamp 1', f'{CAPE - 30} give Magic 0 60', f'{CAPE - 29} give Cape', f'{CAPE - 28} equip Cape']
    lines += [f'{step} get oLink {name}' for step in range(BEGIN - 5, END) for name in ('LanternSwing', 'LanternPlace')]
    buttons = [f'{BEGIN + i * (WALKS + RESTS)}:{button}:{BEGIN + i * (WALKS + RESTS) + WALKS}' for i, (button, _) in enumerate(SIDES.values())]
    buttons += [f'{STRIKE}:0:{STRIKE + 3}', f'{SPIN}:0:{SPIN + 110}', f'{CAPE}:2:{CAPE + 3}']
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(lines, key=lambda line: int(line.split()[0]))) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="{int(quality > 0)}"\r\nHD2DQuality="{max(quality, 1)}"\r\n[Preferences]\r\nLantern="{int(wanted)}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', '320x240', '--steps', str(END),
            '--input', ','.join(buttons), '--shots', ','.join(map(str, SHOTS.values())), '--shots-to', str(folder), given.original]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=900)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    swings = {int(step): float(value) for step, value in re.findall(r'^\[stage\] (\d+) .*?oLink LanternSwing (\S+)', done.stdout, re.M)}
    places = {int(step): [float(number) for number in re.findall(r'-?[\d.]+', value)] for step, value in re.findall(r'^\[stage\] (\d+) .*?oLink LanternPlace (.*)', done.stdout, re.M)}
    return swings, places


def turns(swings, first, last):
    """How far it comes on each side, one after the other, in whole pixels as they are seen"""
    found = []
    for step in range(first, last):
        seen = round(swings[step])
        if seen == 0:
            continue
        if found and found[-1] * seen > 0:
            found[-1] = max(found[-1], seen, key=abs)
        else:
            found.append(seen)
    return found


def unlike(one, other):
    """The part of two pictures that is not the same: left, top, right and bottom, or None"""
    with Image.open(one) as with_it, Image.open(other) as without:
        red, green, blue = ImageChops.difference(with_it.convert('RGB'), without.convert('RGB')).split()
        return ImageChops.lighter(ImageChops.lighter(red, green), blue).point(lambda much: 255 * (much > UNLIKE)).getbbox()


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', type=int, default=1)
    words.add_argument('--keep', type=Path, help='a new folder for the logs')
    given = words.parse_args()
    wrong = []

    def check(right, text):
        if not right:
            wrong.append(text)

    with tempfile.TemporaryDirectory() as passing:
        base = given.keep or Path(passing)
        swings, places = play(given, base / 'view', given.quality)
        flat, off = play(given, base / 'flat', 0), play(given, base / 'off', given.quality, wanted=False)
        parts = {side: unlike(*(base / kind / f'shot_{step}.png' for kind in ('view', 'off'))) for side, step in SHOTS.items()}
    check(len(swings) == len(places) == END - BEGIN + 5, f'only {len(swings)} answers')
    check(max(map(abs, swings.values())) < 2.5, 'it swings further than two pixels')
    for i, (side, (_, out)) in enumerate(SIDES.items()):
        begins = BEGIN + i * (WALKS + RESTS)
        stops, ends = begins + WALKS, begins + WALKS + RESTS
        started, stopped, rest = turns(swings, begins, begins + 20), turns(swings, stops + 2, ends), {tuple(places[step]) for step in range(ends - 40, ends)}
        print(f'to the {side}: it begins with {started}, stops with {stopped} and rests at {rest}')
        check(len(rest) == 1 and all(round(swings[step]) == 0 for step in range(ends - 40, ends)), f'{side}: it does not come to rest')
        check(all(place and place[0] * out > 0 for place in rest), f'{side}: it hangs on the wrong side')
        check(1 < len(stopped) < 6 and all(abs(a) >= abs(b) for a, b in zip(stopped, stopped[1:])), f'{side}: it does not swing out')
        still, walking, after = places[ends - 1], [places[step] for step in range(begins + 2, stops)], [places[step] for step in range(stops + 2, ends)]
        check(all(place and place[2] == (-1 if side == 'down' else 1) for place in walking + after), f'{side}: it hangs on the wrong side of him')
        if side in ('left', 'right'):
            check(started and started[0] == 2 * out and stopped[0] * out < 0, f'{side}: it does not come after him')
        elif side == 'up':
            check(all(abs(place[0]) <= 4 for place in walking + after), 'up: it is not on his back')
        else:
            check(max(place[0] for place in walking) <= still[0] < max(place[0] for place in after), 'down: it comes out as he walks, or not when he stops')
    for name, begins, ends in (('a stroke', STRIKE, SPIN), ('a spin', SPIN + 105, WITHOUT)):
        swung = turns(swings, begins, ends)
        print(f'{name}: {swung}')
        check(swung and abs(swung[0]) == 2 and round(swings[ends - 1]) == 0, f'{name} does not swing it')
    for name, step, there in (('without a lamp', WITHOUT + 1, False), ('with another lamp', WITHOUT + 21, True), ('under the cape', CAPE + 12, False)):
        check(bool(places[step]) == there, f'{name} it is {"not there" if there else "still there"}')
    check(not any(flat[1].values()) and not any(flat[0].values()), 'it is there in the flat view')
    check((swings, places) == off, 'when it is switched off, his light hangs somewhere else')
    for side, part in parts.items():
        size = part and (part[2] - part[0], part[3] - part[1])
        print(f'switched off, to the {side}: {f"{size[0]} x {size[1]} pixels are others" if size else "nothing is another"}')
        check(size and max(size) <= WIDEST, f'{side}: when it is switched off, ' + ('more than the lantern is gone' if size else 'it is still there'))
    for text in wrong:
        print('  wrong:', text)
    print(f'{len(wrong)} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
