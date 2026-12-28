#!/usr/bin/env python3
"""Two heroes who part again and again: halves.py PROGRAM PACK ORIGINAL [--quality 1,3] [--size 960x540]

Each time the window opens into two halves, and closes again when they meet (docs/PARTY.md). Only canvases may be made for that, for nobody shall have to wait.
So every place of PLACES is played twice, for as many steps: they part once in one game and TIMES times in the other one. The program says at the end how many
rooms were built for each of the two, and in both games it has to be the same.
Then each of them has a bomb in a room where the other one is not. What it leaves on the floor has to lie there for both.
At last the first one falls. The picture is his friend's from there on, and rain still has to run down the windows in it.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words  # noqa: E402

PLACES = {'a dungeon': (['16 floor 1', '199 safe', '200 room 4'], 5, 4), 'the forest': ([], 1, 0)}  # what brings them there, where the second one goes, and back
JOINS, BEGIN, APART, TIMES, REST = 300, 340, 60, 4, 300  # steps
FALLS, LATER = 400, 8  # steps after he has fallen, and between two pictures
PANES = (0.141, 0.056, 0.188, 0.278)  # of a window in that dungeon, on the left of the picture and outside of its middle: left, top, right, bottom
BUILT = re.compile(r'the HD-2D view: .* and (\d+) were built')
MARKS = re.compile(r'the HD-2D view: .* (\d+) marks lie on its floors')


def run(given, folder, quality, commands, steps, *more, joins=JOINS, **how):
    folder.mkdir(parents=True)
    (folder / 'nova-stage.txt').write_text('\n'.join(['1 day 12 25', '2 play 0', *commands]) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    # The first one has to press something before, otherwise the second one's button makes that controller his
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--every-picture', '--seed', '1', '--screen', given.size,
            '--steps', str(steps), '--input', '240:12:244', '--second', f'{joins}:1:{joins + 6}', *more, given.original]
    return subprocess.run(call, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, timeout=600, **how)


def told(given, folder, quality, commands, steps, what, joins=JOINS):
    """What the program says at the end of the view of each of them."""
    done = run(given, folder, quality, commands, steps, '--time', joins=joins, stderr=subprocess.STDOUT, text=True, errors='replace')
    numbers = [int(number) for number in what.findall(done.stdout)]
    if done.returncode or len(numbers) != 2:
        sys.exit('\n'.join([f'{folder.name}: the program ended with {done.returncode} and told of {len(numbers)} views', *last_words(done.stdout.splitlines(), 12)]))
    return numbers


def play(given, folder, place, quality, times):
    """How many rooms were built for each of them."""
    begin, there, back = PLACES[place]
    ways = [f'{BEGIN + (2 * time + is_back) * APART} as 1 room {(there, back)[is_back]}' for time in range(times) for is_back in range(2)]
    return told(given, folder, quality, [*begin, *ways], BEGIN + 2 * TIMES * APART + REST, BUILT)


def leave_marks(given, folder, quality):
    """How many marks lie on the floors for each of them. The first bomb goes off before there is a second one, the others in two halves."""
    begin, there, _ = PLACES['a dungeon']
    joins, parts = 360, 400  # a bomb takes about 120 steps

    def bomb(step, who=''):
        return [f'{step} {who}give Bombs 0 1', f'{step + 1} {who}equip Bombs', f'{step + 2} {who}use Bombs']
    return told(given, folder, quality, [*begin, *bomb(202), f'{parts} as 1 room {there}', *bomb(parts + 20), *bomb(parts + 30, 'as 1 ')], parts + 260, MARKS, joins)


def rains_on(given, folder, quality):
    """How much of the panes of a window is another colour a moment later, from 0 to 1, while the first one lies there. Two views share the time of wind and rain."""
    begin, _, _ = PLACES['a dungeon']
    done = run(given, folder, quality, [*begin, f'{BEGIN} call HealthAdd -16'], FALLS + LATER + 2, '--film', f'{FALLS}:{FALLS + LATER + 1}:{LATER}', '-', stderr=subprocess.PIPE)
    wide, high = map(int, given.size.split('x'))
    size = 4 * wide * high
    if done.returncode or len(done.stdout) != 2 * size:
        sys.exit('\n'.join([f'The first one falls: the program ended with {done.returncode}', *last_words(done.stderr.decode(errors='replace').splitlines(), 12)]))
    left, top, right, bottom = (round(part * all_of_it) for part, all_of_it in zip(PANES, (wide, high, wide, high)))
    places = [4 * (y * wide + x) for y in range(top, bottom) for x in range(left, right)]
    return sum(done.stdout[at:at + 3] != done.stdout[size + at:size + at + 3] for at in places) / len(places)


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--size', default='960x540')
    given = words.parse_args()
    wrong = 0
    with tempfile.TemporaryDirectory() as folder:
        for place in PLACES:
            for quality in given.quality.split(','):
                once, often = (play(given, Path(folder) / f'{place} {quality} {times}', place, quality, times) for times in (1, TIMES))
                wrong += once != often
                print(f'{"right" if once == often else "WRONG"}: {place}, quality {quality}: {once[0]} and {once[1]} rooms were built when they had parted once, and {often[0]} and {often[1]} after {TIMES} times', flush=True)
        for quality in given.quality.split(','):
            first, second = leave_marks(given, Path(folder) / f'marks {quality}', quality)
            wrong += not first == second >= 3
            print(f'{"right" if first == second >= 3 else "WRONG"}: three bombs, quality {quality}: {first} marks lie on the floors for the first one, and {second} for the second one', flush=True)
        for quality in given.quality.split(','):
            much = rains_on(given, Path(folder) / f'falls {quality}', quality)
            wrong += much < 0.05
            print(f'{"right" if much >= 0.05 else "WRONG"}: the first one has fallen, quality {quality}: {LATER} steps later {much:.0%} of a window is new', flush=True)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
