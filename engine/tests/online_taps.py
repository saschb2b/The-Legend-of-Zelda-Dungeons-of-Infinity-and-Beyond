#!/usr/bin/env python3
"""A guest points at the bag, an answer in the shop and the second choice after Game Over. Both games have to agree."""
import argparse
from copy import copy
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import two_windows as windows  # noqa: E402
from scene import ROOT, fill_memory  # noqa: E402

STAGE = [
    '1 day 5 10', '230 clear', '390 as 1 give Bow 1', '391 as 1 give Hookshot', '410 as 1 give Rupee 0 347',
    '705 as 1 room 13', '750 as 1 place 114 79', '751 as 1 face up',
    '1080 as 1 room 3', '1081 as 1 clear', '1090 as 1 place 138 120', '1092 place 114 120',
    '1150 safe 0', '1151 as 1 safe 0', '1160 as 1 call HealthAdd -30', '1170 call HealthAdd -30',
]
# The guest keeps his look, opens and closes the bag, talks to the shopkeeper and closes the question if the tap missed.
BUTTONS = '400:0:406,440:9:446,650:0:656,670:0:676,788:1:794,992:0:998'
WANTED = {510: 'inventory page 1 cell 0', 560: 'inventory page 1 cell 1', 610: 'inventory page 1 cell 1 action 0',
          645: 'inventory page 1 cell 1 in hand 6', 880: 'dialogue asks 0', 960: 'playing;', 1950: 'over row 0', 2010: 'over row 1'}
EVERY = 6


def check(args, folder, hd):
    item, cancel, title = ((352, 122), (419, 390), (318, 360)) if hd else ((254, 219), (320, 392), (290, 325))
    equip = (440, 335) if hd else (232, 341)
    taps = [(525, item), (575, item), (615, equip), (915, cancel), (1970, title)]
    commands = STAGE + [f'{step} ' + ('as 1 ' if step < 1100 else '') + 'state' for step in WANTED]
    shots = [step + n for step in [*WANTED, 2050] for n in range(EVERY)]
    host = argparse.Namespace(at='6:3', do=commands, bare=False, quality=hd, sound=False, limit=240, program=args.build / 'beyond', build=args.build, seed=6,
                              size='640x480', more=['--every', str(EVERY)], input='240:12:244', friend=BUTTONS, film='',
                              shots=','.join(map(str, shots)), data=args.game, lose=0, lines=1)
    guest = copy(host)
    guest.more = host.more + ['--fingers', ','.join(f'{at - windows.LATER}:{x}:{y}:{at - windows.LATER + 12}' for at, (x, y) in taps)]
    if windows.play(host, folder, guest):
        raise RuntimeError('One of them stopped')
    logs = [(folder / who / 'log.txt').read_text(errors='replace') for who in ('host', 'guest')]
    sums = [dict(windows.SUM.findall(log)) for log in logs]
    for step in range(60, 1621, 60):
        if str(step) not in sums[0] or sums[0][str(step)] != sums[1].get(str(step)):
            raise RuntimeError(f'The games differ or stopped at step {step}')
    for who, log in zip(('host', 'guest'), logs):
        for step, wanted in WANTED.items():
            mark = f'{step} ' + ('hero 1: ' if step < 1100 else '') + wanted
            if mark not in log:
                raise RuntimeError(f'{who} missed {mark}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=ROOT.parent / 'data')
    parser.add_argument('--keep', type=Path)
    args = parser.parse_args()
    fill_memory()
    wrong = 0
    for hd in (0, 1):
        print('HD-2D' if hd else 'Flat', flush=True)
        with tempfile.TemporaryDirectory(dir=args.build) as folder:
            try:
                check(args, args.keep / str(hd) if args.keep else Path(folder), hd)
            except RuntimeError as error:
                print(error)
                wrong += 1
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
