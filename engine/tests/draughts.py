#!/usr/bin/env python3
"""What comes through a wall is true, and one can miss it: draughts.py PROGRAM PACK ORIGINAL [--seeds 6,9] [--play] [--stops 150] [--keep FOLDER]

Whoever stands still beside a wall feels air where there is a hidden way, sees light under a shut door, and hears water in the next room
(game/scripts/NovaDraught.gml, NovaListen.gml). This goes through all floors with these dice and puts Link to every place at every wall. Whatever he
would feel, see or hear there has to be behind that wall, and each of it has to have a place where he meets it.
With --play he plays whole adventures instead, and this counts how often somebody meets it who stands still for so many steps (--stops) where a player does that:
when he comes into a room for the first time, when the last enemy there has fallen, and when he has found something. He does not know where anything is
hidden. This takes ten minutes for each of the seeds, or more.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import collections
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import whole_game

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

FLOORS = 13
LAIRS = (3, 7, 11)
NEAR = {'crack': 60, 'vines': 60, 'blank': 36, 'illusion': 36}  # pixels, as in NovaDraught_Reach. Cracks and roots everybody sees, the others nobody
REACHES = (1, 1.5, 2, 3)  # of the counting in NovaSignsTry.gml, so many times as far
HIDDEN = ('blank', 'illusion')


def run(given, folder, seed, commands, steps, buttons=()):
    shutil.rmtree(folder, ignore_errors=True)  # An adventure that is saved there would be another one
    folder.mkdir(parents=True)
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
    command = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '320x240', '--steps', str(steps), *buttons, given.original]
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=7200)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    return done.stdout


# --- Every place at every wall ---------------------------------------------------------------------------------------

def places(given, folder, seed):
    commands, at = ['1 day 5 10', '2 play 0', '3 safe'], 16
    for floor in range(1, FLOORS + 1):
        commands += [f'{at} floor {floor}', f'{at + 232} call NovaSigns_Wake', f'{at + 234} call NovaSigns_TryAll']
        at += 240
    text = run(given, folder, seed, commands, at + 5)
    wrong, floors = 0, re.findall(r'draughts on floor (\d+): (.*?), (\d+) wrong((?:\nWRONG.*)*)', text)
    for floor, counts, mistakes, rest in floors:
        print(f'dice {seed}, floor {floor}: {counts}, {mistakes} wrong{rest}')
        wrong += int(mistakes)
        if (int(floor) in LAIRS) == (' 0 breath' in counts):
            print('  Somebody has to breathe behind one door of a floor with a lair, and nowhere else')
            wrong += 1
    if len(floors) != FLOORS:
        sys.exit('Not every floor has answered')
    return wrong


# --- Whole adventures ------------------------------------------------------------------------------------------------

def adventure(given, folder, seed):
    """What he has met on each floor."""
    commands = ['1 day 5 10', f'2 call NovaSigns_Watch {given.stops}'] + [f'1345 auto {words}' for words in whole_game.FIELD]
    commands += [f'3600 auto {words}' for words in whole_game.CASTLE + ['safe'] + ['play 120000'] * whole_game.FLOORS + ['end']]
    text = run(given, folder, seed, commands, whole_game.STEPS, ('--input', whole_game.BUTTONS))
    return [json.loads(line.split('MET ', 1)[1]) for line in text.splitlines() if 'MET {' in line]


def count(adventures):
    """How much of what is hidden somebody would find, for each adventure."""
    many = len(adventures)
    kinds, noticed, reached = (collections.Counter() for _ in range(3))
    stops = {n: collections.Counter() for n in (1, 2, 3, 5)}
    met = collections.Counter()
    for floor in (floor for floors in adventures for floor in floors):
        for door in floor['doors'].values():
            kind, steps = door['kind'], floor['rooms'][str(int(door['room']))]
            kinds[kind] += 1
            noticed[kind] += door['seen'] >= 30
            for i, reach in enumerate(REACHES):
                reached[kind, reach] += door['rests'] <= reach
                for n, share in stops.items():
                    share[kind, reach] += 1 - (1 - door['near'][i] / max(steps, 1)) ** n
        for name in floor['met']:
            met[name.split(':')[0]] += 1
    each = lambda number: f'{number / many:6.2f}'
    print(f'{many} adventures, in each of them, in the rooms that he has seen:')
    for kind, number in sorted(kinds.items()):
        print(f'  {kind:9s} {each(number)}, noticed {each(noticed[kind])}, stood within ' + ', '.join(f'{round(NEAR[kind] * reach)} pixels {each(reached[kind, reach])}' for reach in REACHES))
    for reach in REACHES:
        print(f'  Of blank walls and illusions, felt from {round(NEAR["blank"] * reach)} pixels, with some stops at any place in each room: '
              + ', '.join(f'{n}: {each(sum(share[kind, reach] for kind in HIDDEN))}' for n, share in stops.items()))
    print('  met:', ', '.join(f'{name} {number / many:.2f}' for name, number in sorted(met.items(), key=lambda pair: -pair[1])))


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--seeds', default='6,9')
    parser.add_argument('--play', action='store_true')
    parser.add_argument('--stops', type=int, default=150)
    parser.add_argument('--keep', type=Path)
    given = parser.parse_args()
    seeds = list(map(int, given.seeds.split(',')))
    with tempfile.TemporaryDirectory() as made:
        folder = given.keep or Path(made)
        if given.play:
            count([adventure(given, folder / str(seed), seed) for seed in seeds])
            return 0
        wrong = sum(places(given, folder / str(seed), seed) for seed in seeds)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
