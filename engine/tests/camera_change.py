#!/usr/bin/env python3
"""The two ends of the flight between the cameras in the forest.

camera_change.py PROGRAM PACK ORIGINAL [--quality 1,3] [--size 960x540] [--keep FOLDER]

The rain alone changes a little over 1% of the picture per step. The two eyes see different reflections and different trees.
When they changed in a single step the difference was over 6%, even though the camera had hardly moved.
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

from title import Picture, fill_memory

WHOLE = [(0, 0, 1, 1)]
# The first two steps on the way down and the last two on the way up. The option takes effect a step after it is set.
PAIRS = (151, 152, 252, 253)


def play(given, folder, quality):
    folder.mkdir(parents=True)
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    (folder / 'nova-stage.txt').write_text('1 day 5 10\n2 play 0\n150 set global NovaCamera 1\n205 set global NovaCamera 0\n')
    shots = sorted({at - back for at in PAIRS for back in (0, 1)} | {201})
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--time', '--seed', '6', '--screen', given.size,
            '--steps', '255', '--every-picture', '--shots', ','.join(map(str, shots)), '--shots-to', str(folder), given.original]
    with (folder / 'log.txt').open('w') as log:
        subprocess.run(call, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=600)
    pictures = {at: Picture(folder / f'shot_{at}.png') for at in shots}
    wrong = 0
    for at in PAIRS:
        change = 100 * pictures[at].apart(pictures[at - 1], WHOLE) / 255
        print(f'quality {quality}, step {at}, change {change:.2f}%')
        if change > 4:
            print('WRONG the two views change in one step')
            wrong += 1
    # On a wide screen the last step back used to leave the sides black for just one picture.
    if pictures[253].width * 3 > pictures[253].height * 4:
        for edge in [(0, 0, 0.1, 1), (0.9, 0, 1, 1)]:
            if pictures[253].light([edge]) < pictures[252].light([edge]) / 2:
                print('WRONG a side of the forest went dark on the way back')
                wrong += 1
    if pictures[201].apart(pictures[150], WHOLE) < 20:
        print('WRONG the camera did not go behind the player')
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
    words.add_argument('--keep', type=Path)
    given = words.parse_args()
    with tempfile.TemporaryDirectory() as place:
        wrong = sum(play(given, (given.keep or Path(place)) / quality, quality) for quality in given.quality.split(','))
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    raise SystemExit(main())
