#!/usr/bin/env python3
"""Two friends play on a device each, and at least one of them on the glass of a phone. The button of the thing in hand has to come with the first thing for it, and to use it."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import two_windows as windows  # noqa: E402
from scene import ROOT, fill_memory  # noqa: E402

EMPTY, FOUND, USED, ALONE = 395, 440, (450, 510), 780  # when somebody looks at the glass, and when each of the two puts a finger on X
EVERY = 6  # steps for a picture, as on a slow phone
SHOOTS = 17  # LinkState.Hookshot
LATE = range(4, 40, 4)  # so many steps later he does it, for what he presses goes over the line
STAGE = ['1 day 5 10', '220 clear', '370 place 100 140', '371 face up', '372 as 1 place 156 140', '373 as 1 face up', f'{EMPTY} touch', '400 give Hookshot', '401 equip Hookshot',
         '402 as 1 give Hookshot', '403 as 1 equip Hookshot', f'{FOUND} touch', *(f'{USED[0] + n} get oLink State' for n in LATE), *(f'{USED[1] + n} as 1 get oLink State' for n in LATE),
         '560 net leave 1', f'{ALONE} touch']
CASES = [('fingers', 'controller', 1), ('controller', 'fingers', 1), ('fingers', 'fingers', 1), ('fingers', 'controller', 0)]


def one(args, hand, who, hd):
    """What one of them holds in his hands. A controller takes the buttons off the glass"""
    down = USED[who] - who * windows.LATER * (hand == 'fingers')  # two_windows.py counts the presses of the guest's controller itself
    given = argparse.Namespace(at='1', do=STAGE, bare=False, quality=hd, sound=False, limit=110, program=args.build / 'beyond', build=args.build, seed=6, size=args.size,
                               more=['--every', str(EVERY)], input='', friend='', film='', data=args.game, lose=0, lines=0,
                               shots=','.join(str(step + n) for step in (EMPTY, FOUND, *USED, ALONE) for n in range(EVERY)))
    if hand == 'fingers':
        given.more += ['--touch', args.touch, '--fingers', f'{down}:X:{down + 12}']
    else:
        given.input = given.friend = f'240:12:241,{down}:2:{down + 12}'
    return given


def check(args, folder, host, guest, hd):
    """What is wrong when these two play together, or None if they never began to: a guest who needs more than half a second to take the game may wait for the host, and the host for him"""
    wrong = ['one of them stopped'] if windows.play(one(args, host, 0, hd), folder, one(args, guest, 1, hd)) else []
    logs = {who: (folder / who / 'log.txt').read_text(errors='replace') for who in ('host', 'guest')}
    sums = [dict(windows.SUM.findall(log)) for log in logs.values()]
    if not all(sums):
        return None
    wrong += [f'the games differ or stopped at step {step}' for step in range(60, 181, 60) if str(step) not in sums[0] or sums[0][str(step)] != sums[1].get(str(step))]
    for who, hand in zip(logs, (host, guest)):
        for step in (EMPTY, FOUND, ALONE) if who == 'host' else (EMPTY, FOUND):
            told = re.search(rf'^\[stage\] {step} (?:.*?\b(X \d[^,]*)|)', logs[who], re.M)
            there = bool(told and told[1] and not told[1].endswith('away'))
            if there != (hand == 'fingers' and step != EMPTY):
                wrong.append(f'{who} with {hand}: X is {"there" if there else "away"} at step {step}')
        for name, moment in (('host', ''), ('guest', 'hero 1: ')):
            if not re.search(rf'^\[stage\] \d+ {moment}oLink State {SHOOTS}$', logs[who], re.M):
                wrong.append(f'{who} does not see that the {name} uses what he has in his hand')
    return wrong


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=ROOT.parent / 'data')
    parser.add_argument('--keep', type=Path, help='a folder for the pictures and the logs')
    parser.add_argument('--size', default='640x360', help='of each window')
    parser.add_argument('--touch', default='1', help='so many pixels one unit of the glass has')
    parser.add_argument('--case', type=int, choices=range(len(CASES)), help='only this one')
    args = parser.parse_args()
    args.build = args.build.resolve()
    fill_memory()
    chosen = CASES if args.case is None else [CASES[args.case]]

    def play(case):
        for _ in range(3):
            with tempfile.TemporaryDirectory(dir=args.build) as made:
                folder = args.keep.resolve() / '-'.join(map(str, case)) if args.keep else Path(made)
                shutil.rmtree(folder, ignore_errors=True)
                try:
                    wrong = check(args, folder, *case)
                except SystemExit as stopped:
                    wrong = [str(stopped)]
            if wrong is not None:
                return wrong
        return ['they never began to play together']

    bad = 0
    with ThreadPoolExecutor(2) as pool:
        for (host, guest, hd), wrong in zip(chosen, pool.map(play, chosen)):
            bad += bool(wrong)
            print(f'{"WRONG" if wrong else "right"}  the host with {host}, the guest with {guest}, {"HD-2D" if hd else "flat"}' + ''.join(f'\n       {what}' for what in wrong), flush=True)
    print(f'{bad} wrong')
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
