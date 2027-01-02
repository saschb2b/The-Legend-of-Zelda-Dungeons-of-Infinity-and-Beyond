#!/usr/bin/env python3
"""Whatever the two of them play with, over the net each of them walks and talks: online_hands.py PROGRAM PACK ORIGINAL [--port N]

What the input library knows comes to the guest with the host's game, also which device the host holds. The guest has his own in his hands, often another one.
In every case he walks to somebody, opens a talk with one press and closes it with the next. The host only walks. Both copies have to say the same.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Twenty seconds.
"""
import argparse
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

STEPS, BEHIND = 900, 121  # the guest's program begins so many steps later than the host's
# What stands for a button of the controller on the keys, by GameMaker's numbers, and on the glass
HANDS = {'controller': ('--input', {'up': 12, 'down': 13, 'left': 14, 'right': 15, 'talk': 1}), 'keys': ('--keys', {'up': 38, 'down': 40, 'left': 37, 'right': 39, 'talk': 164}),
         'fingers': ('--fingers', {'up': 'up', 'down': 'down', 'left': 'left', 'right': 'right', 'talk': 'A'})}
CASES = [('controller', 'keys'), ('keys', 'controller'), ('controller', 'fingers'), ('keys', 'keys'), ('controller', 'controller')]
HOST = [(206, 'up', 210), (800, 'down', 830)]
# The guest keeps his look before he stands beside somebody, who would walk on during that press
GUEST = [(60, 'left', 63), (300, 'talk', 304), *((at, 'talk', at + 4) for at in range(330, 650, 40)), (680, 'right', 720)]
STAGE = ['1 day 5 10', '2 play 0', '16 floor 6', '205 safe', '220 room 0', '430 as 1 beside oNPC 0 16', '434 as 1 face up',
         *(line for at in range(440, 888, 8) for line in (f'{at} as 1 state', f'{at} state'))]


def start(given, folder, who, hands, presses, more, steps):
    saves = folder / who
    saves.mkdir()
    (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
    (saves / 'nova-stage.txt').write_text('\n'.join(STAGE) + '\n' if who == 'host' else '')
    option, names = HANDS[hands]
    call = [given.program, '--additions', given.pack, '--saves', str(saves), '--hidden', '--fast', '--strict', '--seed', '6' if who == 'host' else '42', '--screen', '640x480',
            '--steps', str(steps), option, ','.join(f'{down}:{names[name]}:{up}' for down, name, up in presses), *(['--touch', '2'] if hands == 'fingers' else []), *more, given.original]
    with (saves / 'output').open('w') as stream:
        return subprocess.Popen(call, stdout=stream, stderr=subprocess.STDOUT)


def play(given, number):
    """What is wrong when these two meet."""
    with tempfile.TemporaryDirectory() as name:
        folder, through = Path(name), ['--through', f'home:{given.port + number}', '--together']
        said = {who: folder / who / 'output' for who in ('host', 'guest')}
        games = [start(given, folder, 'host', CASES[number][0], HOST, [*through, 'invite'], STEPS)]
        try:
            code, until = None, time.monotonic() + 60
            while not code and time.monotonic() < until and games[0].poll() is None:
                time.sleep(0.05)
                code = re.search(r'Together: code (\S+)', said['host'].read_text(errors='replace'))
            if not code:
                return ['no code']
            games.append(start(given, folder, 'guest', CASES[number][1], GUEST, [*through, f'join:{code[1]}'], STEPS - BEHIND))
            ends = [game.wait(timeout=100) for game in games]
        except subprocess.TimeoutExpired:
            return ['too slow']
        finally:
            for game in games:
                game.kill()
                game.wait()
        logs = {who: path.read_text(errors='replace') for who, path in said.items()}
    wrong = [f'the programs end with {ends}'] if any(ends) else []
    sums = [dict(re.findall(r'Together: step (\d+) sum ([0-9a-f]+)', log)) for log in logs.values()]
    both = sums[0].keys() & sums[1].keys()
    if len(both) < 7 or any(sums[0][step] != sums[1][step] for step in both):
        wrong.append(f'{len(both)} sums, and at these steps they differ: {[step for step in both if sums[0][step] != sums[1][step]]}')
    for who, log in logs.items():
        talks = ''.join(what[0] for what in re.findall(r'^\[stage\] \d+ hero 1: (playing|dialogue)', log, re.M))
        opened = len(re.findall('pd', talks))
        ways = [int(x) for x in re.findall(r'^\[stage\] \d+ hero 1: .*?Link at (-?\d+),', log, re.M)]
        host = [int(x) for x in re.findall(r'^\[state\] \d+ .*?Link at -?\d+,(-?\d+)', log, re.M)]
        if opened != 4 or not talks.endswith('p'):
            wrong.append(f'{who}: the guest opens {opened} talks of 4, and {"the last one is closed" if talks.endswith("p") else "one stays open"}')
        if not ways or ways[-1] - ways[0] < 30:
            wrong.append(f'{who}: the guest does not walk, but from {ways[:1]} to {ways[-1:]}')
        if not host or host[-1] - host[0] < 20:
            wrong.append(f'{who}: the host does not walk, but from {host[:1]} to {host[-1:]}')
    return wrong


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--port', type=int, default=21930, help='the first of five on this computer')
    given = parser.parse_args()
    bad = 0
    with ThreadPoolExecutor(2) as pool:
        for (host, guest), wrong in zip(CASES, pool.map(lambda number: play(given, number), range(len(CASES)))):
            bad += bool(wrong)
            print(f'{"WRONG" if wrong else "right"}  the host with {host}, the guest with {guest}' + ''.join(f'\n       {what}' for what in wrong), flush=True)
    print(f'{bad} wrong')
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
