#!/usr/bin/env python3
"""Writes down the adventures that a version leaves behind: leave_saves.py VERSION

When a version comes out, its own program plays without a window and saves with the buttons at a Save Tent, as a player does. The files go to
engine/tests/players/VERSION. Name the version in VERSIONS of tools/tour.py then: every later version has to go on with them.

  tent          the tent before floor 4, and he went on to floor 5 after that
  bags          every bag, all of them full
  curse         somebody who is cursed, with a pendant
  master-quest  every challenge of the Master Quest
  players       several players in the book, two of them in the middle of an adventure

The program and its pack are those of the build folder. `scene.py --build` makes them, in the checkout of the version.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CONFIRM, INVENTORY, UP, DOWN = 1, 9, 12, 13  # buttons, see scene.py
# He goes to the tent, says yes and hears what he is told. Then he saves and may go on
TENT = ['210 auto answers yes', '210 auto hears', '240 auto beside oSaveTent left', '240 auto press A', '240 auto wait 70', '240 auto press A', '240 auto wait 170', '240 auto do state', '240 auto press A',
        '240 auto wait until free', '240 auto do state']


def gives(step, *things):
    return [f'{step} give {thing}' for thing in things]


def presses(*held):
    return ','.join(f'{down}:{button}:{down + long}' for down, button, long in held)


def leaves(step):
    """The buttons that end the program from inside of a game: the menu, its last row, and yes."""
    return [(step, 8, 6), (step + 40, 12, 4), (step + 60, 12, 4), (step + 90, 1, 4), (step + 130, 13, 4), (step + 160, 1, 4)]


HAS = ['Sword 3', 'Shield 2', 'Tunic 2', 'Gloves 1', 'Lamp 1', 'HeartPiece 0 12', 'Heart 0 12', 'Rupee 0 612']
BAGS = ['BombBag', 'ArrowQuiver', 'GemBag', 'FoodBag', 'PendantBag']
THINGS = ['Bombs 0 30', 'Arrows 0 40', 'Bow 1', 'Hookshot', 'Potion 0', 'Potion 2', 'Rod 0', 'Rod 2', 'Boomerang', 'Cape', 'Ring 0', 'Gem 0 1', 'Gem 1 2', 'Gem 2 3', 'Gem 3 4', 'Gem 5 2', 'Gem 7 1', 'Kinstone 0 1',
          'Food 1 2', 'Food 3 2', 'Food 4 1', 'Pendant 1', 'Pendant 3', 'Pendant 5', 'Magic 0 90']
# Name: how it begins, the steps, what the stage does, the buttons
RUNS = {
    'tent': (['--at', 's4', '--seed', '11'], 9400,
             ['204 safe', *gives(205, 'Sword 1', 'Lamp 1', 'HeartPiece 0 2', 'Rupee 0 87', 'Bombs 0 6', 'Boomerang'), *TENT, '240 auto leave 3s', '240 auto floor 5 1500 4', '240 auto do state', '9000 state', '9380 state'],
             [(1, 10, 2), *leaves(9100)]),
    'bags': (['--at', 's8', '--seed', '12'], 1300, ['204 safe', *gives(205, *HAS), *['205 call AddInventorySlot'] * 5, *gives(205, *BAGS), *gives(206, *THINGS), *TENT], [(1, 10, 2), (900, 9, 6), (960, 1, 4), *leaves(1000)]),
    'curse': (['--at', 's6', '--seed', '13'], 1300,
              ['204 safe', *gives(205, 'Sword 2', 'Lamp 1', 'HeartPiece 0 5', 'Rupee 0 240', 'Rod 1', 'Pendant 2'), *gives(206, 'Magic 0 40'), '207 set global Cursed 1', '207 call GenerateCurse',
               *(f'208 get global {name}' for name in ('CurseEffectStr', 'CurseTaskStr', 'CurseTaskCount')), *TENT], [(1, 10, 2), (880, 8, 6), *leaves(960)]),
    'master-quest': (['--raw', '--seed', '14'], 3000,
                     ['1500 save 10', '1690 safe', *gives(1690, 'Sword 2', 'Lamp 1', 'Rupee 0 150', 'Bombs 0 5', 'Bow', 'Arrows 0 15'), *(f'{int(line.split(" ", 1)[0]) + (1490 if line.startswith("210") else 1480)} {line.split(" ", 1)[1]}' for line in TENT)],
                     [(430, 1, 4), (640, 1, 4), (760, 12, 4), (800, 15, 4), (840, 15, 4), (880, 13, 4), (1120, 1, 4), *leaves(2720)])}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('version', help='as in VERSION, 3.0.0-beta.3 for example')
    parser.add_argument('names', nargs='*', help=f'only these: {", ".join([*RUNS, "players"])}')
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--data', default=os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    parser.add_argument('--out', type=Path, help='engine/tests/players/VERSION if left out')
    given = parser.parse_args()
    out = given.out or ROOT / 'engine/tests/players' / given.version
    out.mkdir(parents=True, exist_ok=True)
    known = [*RUNS, 'players']
    if wrong := set(given.names) - set(known):
        parser.error(f'nothing is called {", ".join(sorted(wrong))}')
    missing = []
    for name in given.names or known:
        if name == 'players':  # the walk through the book of players leaves them
            folder = given.build / 'tour/book'
            call = [ROOT / 'engine/tools/tour.py', 'book', '--build', given.build, *(['--data', given.data] if given.data else [])]
        else:
            begin, steps, orders, held = RUNS[name]
            folder = given.build / 'scenes' / f'leaves-{name}'
            shutil.rmtree(folder, ignore_errors=True)
            call = [ROOT / 'engine/tools/scene.py', folder.name, *begin, '--quality', '0', '--size', '640x480', '--steps', steps, '--limit', '500', '--lines', '0', '--shots', steps - 10,
                    '--build', given.build, *(['--data', given.data] if given.data else []), *(part for order in orders for part in ('--do', order)), '--input', presses(*held)]
        done = subprocess.run([sys.executable, '-B', *map(str, call)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        log = (folder / 'log.txt').read_text(errors='replace') if (folder / 'log.txt').exists() else done.stdout
        wrong = [line for line in log.splitlines() if ' error' in line or line.startswith('error') or 'script error' in line]
        saved = name == 'players' or 'saved row' in log
        if done.returncode or wrong or not saved or not (folder / 'saves/Users').exists():
            missing.append(name)
            print(f'{name}: {"it has not saved" if saved is False else "it went wrong"}', *(wrong[:3] or done.stdout.splitlines()[-3:]), sep='\n  ')
            continue
        shutil.copy(folder / 'saves/Users', out / name)
        print(f'{name}: {(out / name).stat().st_size} bytes')
    print(f'{out}: ' + (f'{", ".join(missing)} missing' if missing else f'complete. Name it in VERSIONS of {ROOT / "engine/tools/tour.py"}'))
    return bool(missing)


if __name__ == '__main__':
    sys.exit(main())
