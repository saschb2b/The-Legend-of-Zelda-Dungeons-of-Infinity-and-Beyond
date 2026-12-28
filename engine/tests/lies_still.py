#!/usr/bin/env python3
"""Whoever holds nothing stands still while his friend runs about and strikes: lies_still.py PROGRAM PACK ORIGINAL [--port N]

What one of them presses must never reach the hero of the other one. The sums of two devices don't see that: if it happens it happens on both.
Over the net and on one couch, once with the first hero's controller on the table and once with the second one's. A friend who runs into him may push him.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Half a minute.
"""
import argparse
import random
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

STEPS, BEHIND = 1600, 121  # the guest's program begins so many steps later than the host's
UP, LEFT, CONFIRM, SWORD, ITEM = 12, 14, 1, 0, 2
STANDS = {'1'}  # as Link's states are numbered. 2 walks, 12 strikes
CASES = [(where, still, floor, room) for where in ('net', 'couch') for still in (0, 1) for floor, room in ((1, 0), (4, 2))]


def run_about(seed, begin, end):
    """Runs one way for a while and strikes on it. The button that lifts is left out: he may lift his friend with it."""
    dice, at, presses = random.Random(seed), begin, []
    while at < end:
        way, long = dice.choice((12, 13, 14, 15)), dice.randint(20, 60)
        presses.append((at, way, at + long))
        presses += [(n, dice.choice((SWORD, SWORD, SWORD, ITEM)), n + 4) for n in range(at + 5, at + long, 14)]
        at += long + dice.randint(0, 10)
    return presses


def written(presses):
    return ','.join(':'.join(map(str, press)) for press in presses)


def start(given, saves, stage, seed, steps, options):
    saves.mkdir()
    (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
    (saves / 'nova-stage.txt').write_text('\n'.join(stage) + '\n' if stage else '')
    call = [given.program, '--additions', given.pack, '--saves', str(saves), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '640x480', '--steps', str(steps), *options, given.original]
    with (saves / 'output').open('w') as stream:
        return subprocess.Popen(call, stdout=stream, stderr=subprocess.STDOUT)


def play(given, number):
    """What is wrong in this case."""
    where, still, floor, room = CASES[number]
    # `clear` takes the enemies away, whoever stands still would be hit. A state for each of them, every four steps
    stage = ['1 day 5 10', '2 play 0', f'16 floor {floor}', '205 safe', f'220 room {room}', '222 clear', '430 clear',
             *(line for n in range(440, STEPS - 10, 4) for line in (f'{n} state', f'{n} as 1 state'))]
    with tempfile.TemporaryDirectory() as name:
        folder, games = Path(name), []
        try:
            if where == 'couch':
                hands = [[(206, UP, 210)], [(330, CONFIRM, 334)]]
                hands[1 - still] += run_about(number, 450, STEPS - 60)
                games.append(start(given, folder / 'host', stage, 6, STEPS, ['--input', written(hands[0]), '--second', written(hands[1])]))
            else:
                hands = [[(206, UP, 210)], [(60, LEFT, 63)]]
                hands[1 - still] += run_about(number, 450 - BEHIND * (1 - still), STEPS - 60 - BEHIND * (1 - still))
                through = ['--through', f'home:{given.port + number}', '--together']
                games.append(start(given, folder / 'host', stage, 6, STEPS, ['--input', written(hands[0]), *through, 'invite']))
                code, until = None, time.monotonic() + 60
                while not code and time.monotonic() < until and games[0].poll() is None:
                    time.sleep(0.05)
                    code = re.search(r'Together: code (\S+)', (folder / 'host/output').read_text(errors='replace'))
                if not code:
                    return ['no code']
                games.append(start(given, folder / 'guest', [], 42, STEPS - BEHIND, ['--input', written(hands[1]), *through, f'join:{code[1]}']))
            ends = [game.wait(timeout=100) for game in games]
        except subprocess.TimeoutExpired:
            return ['too slow']
        finally:
            for game in games:
                game.kill()
                game.wait()
        log = (folder / 'host/output').read_text(errors='replace')
    wrong = [f'the programs end with {ends}'] if any(ends) else []
    states = [re.findall(pattern + r'[^\n]*?Link at (-?\d+,-?\d+)[^\n]*? state (\d+)', log, re.M) for pattern in (r'^\[state\] (\d+) ', r'^\[stage\] (\d+) hero 1: ')]
    if min(map(len, states)) < 250:
        return [*wrong, f'only {[len(one) for one in states]} looks at the two of them']
    if len({place for _, place, _ in states[1 - still]}) < 30:
        wrong.append('the other one does not run about')
    moves = [f'step {step}: state {state}' for step, _, state in states[still] if state not in STANDS]
    if moves:
        wrong.append(f'he does something in {len(moves)} of {len(states[still])} looks: {", ".join(moves[:4])}')
    return wrong


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--port', type=int, default=43870, help='the first of four on this computer')
    given = parser.parse_args()
    bad = 0
    with ThreadPoolExecutor(3) as pool:
        for (where, still, floor, _), wrong in zip(CASES, pool.map(lambda number: play(given, number), range(len(CASES)))):
            bad += bool(wrong)
            print(f'{"WRONG" if wrong else "right"}  {where}, floor {floor}: the {"second" if still else "first"} one holds nothing' + ''.join(f'\n       {what}' for what in wrong), flush=True)
    print(f'{bad} wrong')
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
