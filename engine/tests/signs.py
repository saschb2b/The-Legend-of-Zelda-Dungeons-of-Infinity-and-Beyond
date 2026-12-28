#!/usr/bin/env python3
"""What the game draws to tell the player something is there in the HD-2D view too, however much happens at once: signs.py PROGRAM PACK ORIGINAL

SCENES are played in a pitch-dark room, once in the flat view and in ours, with the same dice. Whoever burns there, freezes or is beaten shows it with
spots of a bright colour and with nothing else. For every such spot of the flat picture ours needs one of that colour at its place that has at least
KEPT of its size, a star of ice KEPT_IN_ICE. PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Other options, like --pixels 1, go to
the program. This needs Pillow.
"""
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

ROOM = ['2 play 0', '16 floor 10', '199 safe', '200 room 7', '206 bare', '212 clear', '217 place 60 50']  # there Link stands with his lamp, far from all of it
BELOW = 110
KEPT = 0.4
KEPT_IN_ICE = 0.15          # the game's star of ice is a cross with thick arms, ours is white with thin rays (docs/VIEW.md, "A spark is a light")
ASIDE = 8                   # pixels of the game. Our camera looks down at a slant, so in the lower half of the picture both nearly agree
LEAST = 6                   # so many of them are a spot
MANY = [(x, y) for y in (14, 48) for x in (-60, -36, -12, 12, 36, 60)]


def is_fire(red, green, blue):
    return red > 220 and green > 110 and red - blue > 90


def is_cold(red, green, blue):
    return green > 100 and blue > 170


def spawn(name, *places):
    return [f'216 spawn {name} {x} {y}' for x, y in places]


SCENES = {
    # Two who fly, each as high as it does, and one who walks
    'on fire': ([*spawn('oEnemy_Keese', (-56, 40)), *spawn('oEnemy_Bari', (56, 40)), *spawn('oEnemy_Soldier_Simple', (0, 44)),
                 '218 set oEnemy_Keese z 20', '219 let oEnemy Enemy_UpdateState 16'], is_fire, (232, 244, 256)),
    'frozen': ([*spawn('oEnemy_Soldier_Simple', *MANY), '219 let oEnemy Enemy_UpdateState 15'], is_cold, (230, 260, 285, 310, 340)),
    'beaten': (spawn('oEnemy_Destroy', *MANY), is_cold, (236, 240, 246)),
}


def play(given, folder, quality, commands, steps, every=()):
    shutil.rmtree(folder, ignore_errors=True)  # with an old game there the dice fall in another way
    folder.mkdir(parents=True)
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(ROOM + commands, key=lambda line: int(line.split()[0]))) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="{int(quality > 0)}"\r\nHD2DQuality="{quality}"\r\nHD2DBlur="0"\r\n')
    done = subprocess.run([given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '1', '--screen', '640x480',
                           '--steps', str(steps[-1] + 2), '--shots', ','.join(map(str, steps)), '--shots-to', str(folder), *given.more, *every, given.original],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=900)
    if done.returncode == 4 and not every:  # A picture needs an earlier one that was left out (docs/SYSTEM.md).
        return play(given, folder, quality, commands, steps, ['--every-picture'])
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    return [Image.open(folder / f'shot_{step}.png').convert('RGB') for step in steps]


def bright(picture, is_sign):
    """Where such a colour is, in pixels of the game, and how much of each has it."""
    found, data = {}, picture.load()
    for y in range(picture.height):
        for x in range(picture.width):
            if is_sign(*data[x, y]):
                found[x // 2, y // 2] = found.get((x // 2, y // 2), 0) + 0.25
    return found


def spots(places):
    """What hangs together: left, top, right, bottom and the size."""
    left = set(places)
    while left:
        spot, edge = [], [left.pop()]
        while edge:
            x, y = edge.pop()
            spot.append((x, y))
            near = {(x + i, y + j) for i in (-1, 0, 1) for j in (-1, 0, 1)} & left
            left -= near
            edge += near
        if len(spot) >= LEAST:
            across, down = zip(*spot)
            yield min(across), min(down), max(across), max(down), len(spot)


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--keep', help='a folder for the pictures')
    given, given.more = words.parse_known_args()
    wrong = 0
    with tempfile.TemporaryDirectory() as passing:
        base = Path(given.keep or passing)
        for name, (commands, is_sign, steps) in SCENES.items():
            kept = KEPT_IN_ICE if name == 'frozen' else KEPT
            flat = [[spot for spot in spots(bright(picture, is_sign)) if spot[1] > BELOW] for picture in play(given, base / name / 'flat', 0, commands, steps)]
            for quality in map(int, given.quality.split(',')):
                least, count = 1, 0
                for step, wanted, picture in zip(steps, flat, play(given, base / name / str(quality), quality, commands, steps)):
                    ours = bright(picture, is_sign)
                    for left, top, right, bottom, size in wanted:
                        there = sum(much for (x, y), much in ours.items() if left - ASIDE <= x <= right + ASIDE and top - ASIDE <= y <= bottom + ASIDE) / size
                        least, count = min(least, there), count + 1
                        if there < kept:
                            wrong += 1
                            print(f'  wrong: step {step}, the spot at {(left + right) // 2},{(top + bottom) // 2} has {there:.0%} of its size')
                print(f'{name}, quality {quality}: {count} spots, all of them with {least:.0%} of their size or more')
                wrong += not count
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
