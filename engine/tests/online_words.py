#!/usr/bin/env python3
"""The words and pages on the guest's own screen. Run after scene.py --build."""
import argparse
from copy import copy
import os
import re
import sys
import tempfile
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import two_windows as windows  # noqa: E402
from scene import ROOT, fill_memory  # noqa: E402

PAIRS = {'both': (1, 1, '640x480'), 'flat-host': (0, 1, '640x480'), 'flat-guest': (1, 0, '640x480'), 'narrow': (1, 1, '320x240')}
EVERY = 10
STAGE = [
    '1 day 5 10', '232 clear',
    # The upper door of room 5, with a curtain over it
    '370 as 1 room 5', '371 as 1 clear', '375 as 1 doors 10', '380 as 1 place 128 52 1', '381 as 1 face up',
    '460 as 1 room 1', '470 as 1 place 110 145', '471 as 1 spawn oPot 17 -2', '474 as 1 face right',
    '565 as 1 place 120 118', '570 as 1 spawn oItem_Treasure 0 -16', '571 as 1 face up',
    '760 as 1 get oMap HD', '880 as 1 state', '1020 as 1 state',
    '1080 as 1 place 120 160', '1082 as 0 place 130 160', '1085 as 0 call HealthAdd -99',
]
# The guest keeps his look. Map, bag (left from the first item goes to Gear in HD-2D), pause
BUTTONS = '400:0:406,700:3:706,785:0:791,820:9:826,850:14:856,905:0:911,950:8:956,1040:0:1046'
WORDS = {440: 'Open', 540: 'Lift', 640: 'Open', 1240: 'Help up'}
STEPS = [*WORDS, 760, 880, 1020]


def check(args, folder, host, guest, size):
    # A packet may end a group of steps early. Leave a second at the end for the last sum.
    shots = [step + n for step in STEPS for n in range(EVERY)] + [1320]
    given = argparse.Namespace(at='5:1', do=STAGE, bare=False, quality=host, sound=False, limit=180, program=args.program, build=args.build, seed=6,
                               size='640x480', more=['--texts', '--every', str(EVERY)], input='240:12:244', friend=BUTTONS, film='',
                               shots=','.join(map(str, shots)), data=args.game, lose=0, lines=1)
    friend = copy(given)
    friend.quality, friend.size = guest, size
    if windows.play(given, folder, friend):
        raise RuntimeError('One of them stopped')
    logs = [(folder / name / 'log.txt').read_text(errors='replace') for name in ('host', 'guest')]
    sums = [dict(windows.SUM.findall(log)) for log in logs]
    for step in range(60, 901, 60):
        if str(step) not in sums[0] or sums[0][str(step)] != sums[1].get(str(step)):
            raise RuntimeError(f'The games differ or stopped at step {step}')
    wrong = []
    # The map is drawn locally. The arrows in the bag follow its owner on both devices.
    for name, log, quality in zip(('host', 'guest'), logs, (host, guest)):
        wrong.extend(re.findall(r'^\[stage\].*error:.*$', log, re.M))
        for mark in (f'760 hero 1: oMap HD {quality}', f'880 hero 1: inventory page {1 - guest} ', '1020 hero 1: pause row 0'):
            if mark not in log:
                wrong.append(f'{name} missed {mark}')
    lines = re.findall(r'^\[text\] (\d+) (?:\S+ ){7}(.*)$', logs[1], re.M)
    for step, word in {**WORDS, 880: 'Gear' if guest else 'ITEMS', 1020: 'Resume'}.items():
        seen = {line for when, line in lines if step <= int(when) + windows.LATER < step + EVERY}
        # The first letter on a page may be a larger one, which is drawn by itself
        if word not in seen and not {word[0], word[1:]} <= seen and (guest or word.upper() not in seen):
            wrong.append(f'{step} wanted {word}, saw {sorted(seen)}')
    # The map is drawn once, onto a sheet. The parchment fills most of the picture.
    pictures = [folder / 'guest' / f'shot_{760 + n - windows.LATER}.png' for n in range(EVERY)]
    path = next((path for path in pictures if path.exists()), None)
    if not path:
        raise RuntimeError('No picture of the map')
    with Image.open(path) as picture:
        parchment = sum(picture.convert('L').histogram()[160:]) > picture.width * picture.height / 3
        if parchment != bool(guest):
            wrong.append('the wrong map')
    if wrong:
        raise RuntimeError(', '.join(wrong))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL', ROOT.parent / 'data'))
    parser.add_argument('--pair', choices=PAIRS)
    args = parser.parse_args()
    args.program = args.program or args.build / 'beyond'
    fill_memory()
    wrong = 0
    for name in [args.pair] if args.pair else PAIRS:
        print(name, flush=True)
        with tempfile.TemporaryDirectory(dir=args.build) as folder:
            try:
                check(args, Path(folder), *PAIRS[name])
            except RuntimeError as error:
                print(error)
                wrong += 1
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
