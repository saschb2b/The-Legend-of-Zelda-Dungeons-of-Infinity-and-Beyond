#!/usr/bin/env python3
"""Play the game with random buttons and compare what several programs make of it (docs/TESTS.md).

  engine/tools/random_play.py .build/plain/beyond .build/oracle/beyond
  engine/tools/random_play.py --floors 3,8 --seeds 1,2,3 --steps 20000 --things .build/checks/beyond

No recording says what is right here. It finds crashes, script errors, and differences: between interpreted and compiled scripts,
between two compilers, between a change and the version before it. With only one program it looks for the first two.
"""
import argparse
import os
import random
import re
import shutil
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import zip_longest
from pathlib import Path

from check import PLACES, ROOT, where
from gamefile import GameFile
from scene import every_picture, fill_memory

TO_THE_GAME = [(5, 12, 11), (40, 1, 44), (100, 1, 104), (165, 1, 169)]  # through the title and the menu, as in the recorded cases
ENTER, STAIRS, FREE = 319, 620, 900  # the steps in which Link enters the castle, goes to another floor and gets the first random button
DIRECTIONS, FIGHTING, REST = (12, 13, 14, 15), (0, 0, 0, 1, 1, 2, 3, 3, 4, 5), (6, 7, 8, 9, 10, 11)
NEED_THE_BUILDER = re.compile('MovingSpikeBlock|Guru_Bar|Soldier|RollingSpike')  # they fail without numbers that the game's floor builder gives them


def presses(dice, steps):
    found, at = list(TO_THE_GAME), FREE
    while at < steps:
        length = dice.randint(4, 45)
        found.append((at, dice.choice(DIRECTIONS), at + length))
        for _ in range(dice.randint(0, 3)):
            down = at + dice.randint(0, length)
            found.append((down, dice.choice(FIGHTING + REST), down + dice.choice((2, 3, 4, 12, 30))))
        at += length + dice.randint(0, 12)
    return ','.join(f'{down}:{button}:{up}' for down, button, up in sorted(found))


def commands(dice, floor, seed, steps, things):
    """What the test copy of the game does by itself (cases/NAME/given/nova-stage.txt). `tour 1` makes it write a line every five steps."""
    lines = ['199 each 1000000', '200 tour 1', f'318 seed {seed}', f'{ENTER} enter'] + ([f'{STAIRS} floor {floor}'] if floor > 1 else [])
    at = FREE + 100
    while at < steps and things:
        thing = dice.choice(things)
        lines.append(f'{at} give {thing} 0 {dice.choice((1, 1, 5, 20))}' if thing.startswith('oItem_') else
                     f'{at} spawn {thing} {dice.randint(-70, 70)} {dice.randint(-60, 60)}')
        at += dice.randint(20, 160)
    return '\n'.join(lines) + '\n'


def play(options, program, every, folder, floor, seed, things):
    """What one program writes, its script errors, and what else went wrong."""
    dice = random.Random(floor * 1000 + seed)
    shutil.rmtree(folder, ignore_errors=True)
    (folder / 'saves').mkdir(parents=True)
    (folder / 'saves/nova-stage.txt').write_text(commands(dice, floor, seed, options.steps, things))
    if options.view:
        settings = (options.reference / 'game/options.ini').read_text(errors='replace')
        (folder / 'saves/options.ini').write_text(settings + '\n[Display]\nHD2D="1"\n')
    command = [str(program), '--saves', str(folder / 'saves'), '--screen', '1280x960', '--steps', str(options.steps), '--seed', str(seed), '--fast',
               '--hidden', *every, '--game', 'oracle.droid', '--input', presses(dice, options.steps), str(options.reference / 'game')]
    (folder / 'command.txt').write_text(' '.join(command) + '\n')
    try:
        result = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, timeout=options.limit)
        out, errors, code = result.stdout, result.stderr.decode(errors='replace'), result.returncode
    except subprocess.TimeoutExpired as late:
        out, errors, code = late.stdout or b'', '', 'none, it took too long'
    (folder / 'output.txt').write_bytes(out)
    (folder / 'errors.txt').write_text(errors)
    script_errors = Counter(line for line in errors.splitlines() if line.startswith('error in '))
    others = [line for line in errors.splitlines() if line.strip() and not line.startswith(('error in ', '    in '))]
    return out.decode(errors='replace').splitlines(), script_errors, ([f'exit code {code}'] if code else []) + others[:12]


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('programs', nargs='+', type=Path)
    parser.add_argument('--floors', default=','.join(map(str, range(1, 14))))
    parser.add_argument('--seeds', default='1')
    parser.add_argument('--steps', type=int, default=8000)
    parser.add_argument('--things', action='store_true', help='also give Link random items and put random enemies beside him')
    parser.add_argument('--view', action='store_true', help='with the HD-2D view')
    parser.add_argument('--reference', type=Path, default=next((p for p in PLACES if p.exists()), PLACES[-1]))
    parser.add_argument('--keep', type=Path, default=ROOT / '.build/random-play', help='what each program wrote')
    parser.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 4) // 2))
    parser.add_argument('--limit', type=int, default=900, help='seconds that a program may take')
    options = parser.parse_args()
    names = [entry['name'] for entry in GameFile(options.reference / 'game/oracle.droid').objects()] if options.things else []
    things = [name for name in names if name.startswith(('oItem_', 'oEnemy_')) and not NEED_THE_BUILDER.search(name)]
    games = [(floor, seed) for floor in map(int, options.floors.split(',')) for seed in map(int, options.seeds.split(','))]
    programs = [(program.resolve(), every_picture(program.resolve())) for program in options.programs]
    bad = 0

    def play_all(game):
        folder = options.keep.resolve() / '{}-{}'.format(*game)
        return [play(options, program, every, folder / str(n), *game, things) for n, (program, every) in enumerate(programs)]

    with ThreadPoolExecutor(options.jobs) as pool:
        for (floor, seed), results in zip(games, pool.map(play_all, games)):
            lines, script_errors, others = results[0]
            report = [f'{count} x {error}' for error, count in script_errors.items()] + others
            for program, (its_lines, _, its_others) in zip(options.programs[1:], results[1:]):
                at = next((n for n, (a, b) in enumerate(zip_longest(lines, its_lines)) if a != b), None)
                if at is not None:
                    pair = [part[at] if at < len(part) else '' for part in (lines, its_lines)]
                    report += [f'{program} differs from line {at + 1} on', *('  ' + part for part in where(*pair))]
                report += [part for part in its_others if part not in others]
                bad += at is not None or bool(its_others)
            bad += bool(others)
            print(f'floor {floor}, seed {seed}: {len(lines)} lines', *report, sep='\n     ', flush=True)
    sys.exit(bad > 0)


if __name__ == '__main__':
    main()
