#!/usr/bin/env python3
"""A guest arrives after the two machines were set up. Read their offers in the guest's own picture."""
import argparse
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import two_windows as windows  # noqa: E402
from scene import ROOT, fill_memory  # noqa: E402

STAGE = [
    '1 day 5 10', '230 give Rupee 0 347', '390 as 1 give Rupee 0 347',
    '440 as 1 place 88 414', '441 as 1 face up', '610 as 1 state',
    '710 as 1 place 56 414', '711 as 1 face up', '845 as 1 state',
]
BUTTONS = '400:0:406,480:1:486,650:0:656,740:1:746,910:0:916'  # he keeps his look, then asks and leaves, twice
EVERY = 6
OFFERS = [(600, 'Pop', '15'), (840, '1 Play', '10')]


def check(args, folder, hd):
    shots = [step + n for step, _, _ in OFFERS for n in range(EVERY)] + [970]
    given = argparse.Namespace(at='6:7', do=STAGE, bare=False, quality=hd, sound=False, limit=240, program=args.build / 'beyond', build=args.build, seed=6,
                               size='640x480', more=['--texts', '--every', str(EVERY)], input='240:12:244', friend=BUTTONS,
                               film='', shots=','.join(map(str, shots)), data=args.game, lose=0, lines=1)
    if windows.play(given, folder):
        raise RuntimeError('One of them stopped')
    logs = [(folder / who / 'log.txt').read_text(errors='replace') for who in ('host', 'guest')]
    sums = [dict(windows.SUM.findall(log)) for log in logs]
    both = sums[0].keys() & sums[1].keys()
    if any(str(step) not in both for step in range(60, 541, 60)):
        raise RuntimeError('They stopped comparing their games')
    for step in both:
        if sums[0][step] != sums[1][step]:
            raise RuntimeError(f'The games differ at step {step}')
    lines = re.findall(r'^\[text\] (\d+) (?:\S+ ){7}(.*)$', logs[1], re.M)
    for step, item, price in OFFERS:
        seen = {line for when, line in lines if step <= int(when) + windows.LATER < step + EVERY}
        # In the flat view the price stays in the sentence. In HD-2D it stands on its own beside the rupee.
        wanted = {item, price} if hd else {f'{item}: {price} rupees'}
        if not all(windows.reads(seen, words) for words in wanted):
            raise RuntimeError(f'{step} wanted {sorted(wanted)}, saw {sorted(seen)}')
        print(item, price)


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
