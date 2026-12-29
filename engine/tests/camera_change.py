#!/usr/bin/env python3
"""The flight between the cameras in the forest, the castle and the village.

camera_change.py PROGRAM PACK ORIGINAL [--quality 1,3] [--size 960x540] [--before PROGRAM PACK] [--keep FOLDER]

The rain alone changes a little over 1% of the forest per step. The two eyes see different reflections and different trees.
When they changed in a single step the difference was over 6%, even though the camera had hardly moved.
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

from title import Picture, fill_memory

WHOLE = [(0, 0, 1, 1)]
ROOMS = ('0:1', '1:4', '6:1')
# Relative to the step that asks for the other camera. On the way back the eye reaches the top at 103.
PAIRS = (1, 2, 102, 103, 104)
# Before either move, at rest behind the player and after both fades. Even the rain should fall in the same places.
SAME = (0, 6, 51, 55, 102, 108, 126, 210)


def play(given, folder, quality, room, program, pack):
    folder.mkdir(parents=True)
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    floor, number = room.split(':')
    start = 150 if room == '0:1' else 300
    travel = '' if room == '0:1' else f'16 floor {floor}\n200 room {number}\n'
    (folder / 'nova-stage.txt').write_text(f'1 day 5 10\n2 play 0\n{travel}{start} set global NovaCamera 1\n{start + 55} set global NovaCamera 0\n')
    shots = sorted({at - back for at in PAIRS for back in (0, 1)} | {0, 51, 100} | (set(SAME) if given.before else set()))
    call = [program, '--additions', pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--time', '--seed', '6', '--screen', given.size,
            '--steps', str(start + shots[-1] + 1), '--every-picture', '--shots', ','.join(str(start + at) for at in shots), '--shots-to', str(folder), given.original]
    with (folder / 'log.txt').open('w') as log:
        subprocess.run(call, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=600)
    return {at: Picture(folder / f'shot_{start + at}.png') for at in shots}


def change(frames, at):
    return 100 * frames[at].apart(frames[at - 1], WHOLE) / 255


def check(given, folder, quality, room):
    pictures = play(given, folder, quality, room, given.program, given.pack)
    before = play(given, folder / 'before', quality, room, *given.before) if given.before else None
    wrong = 0
    print(f'{room}, quality {quality}, {given.size}')
    for at in PAIRS:
        difference = change(pictures, at)
        previous = f'{change(before, at):.2f}% -> ' if before else ''
        print(f'  +{at}: {previous}{difference:.2f}%')
        # On the last moving step even a small shift of the cobbles changes many pixels. The camera must be slowing down.
        if difference > 4 and (at != 102 or difference > change(pictures, 101)):
            print('WRONG the two views change in one step')
            wrong += 1
    if pictures[103].width * 3 > pictures[103].height * 4:
        for edge in [(0, 0, 0.1, 1), (0.9, 0, 1, 1)]:
            if pictures[103].light([edge]) < pictures[102].light([edge]) / 2:
                print('WRONG a side went dark on the way back')
                wrong += 1
    if pictures[51].apart(pictures[0], WHOLE) < 20:
        print('WRONG the camera did not go behind the player')
        wrong += 1
    if before:
        changed = [at for at in SAME if pictures[at].rows != before[at].rows]
        if changed:
            print(f'WRONG pictures outside the fades differ at {changed}')
            wrong += 1
    return wrong


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--size', default='640x480')
    words.add_argument('--before', nargs=2, metavar=('PROGRAM', 'PACK'))
    words.add_argument('--keep', type=Path)
    given = words.parse_args()
    with tempfile.TemporaryDirectory() as place:
        wrong = sum(check(given, (given.keep or Path(place)) / room.replace(':', '-') / quality, quality, room)
                    for room in ROOMS for quality in given.quality.split(','))
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    raise SystemExit(main())
