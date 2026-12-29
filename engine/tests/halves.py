#!/usr/bin/env python3
"""Two to four heroes who part again and again: halves.py PROGRAM PACK ORIGINAL [--heroes 2] [--quality 1,3] [--size 960x540]

Each time the window opens into two halves, or a part for each of them, and closes again when they meet (docs/PARTY.md). Only canvases may be made for that, for
nobody shall have to wait. So every place of PLACES is played twice, for as many steps: they part once in one game and TIMES times in the other one. The program
says at the end how many rooms were built for each of them, and in both games it has to be the same.
Then each of them has a bomb in a room where the others are not. What it leaves on the floor has to lie there for all.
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

# What brings them there, where all are, and where the others go. With their neighbours these rooms fit into what a view keeps in a test (Workshop::keep), or they would be built again for that
PLACES = {'a dungeon': (['16 floor 1', '199 safe', '200 room 4'], (4, 5, 6, 3)), 'the forest': ([], (0, 1, 2, 3))}
JOINS, NEXT, BEGIN, APART, TIMES, REST = 300, 20, 360, 60, 4, 300  # steps. NEXT: from one who comes in to the next one
FALLS, LATER = 420, 8  # steps after he has fallen, and between two pictures
PANES = (0.141, 0.056, 0.188, 0.278)  # of a window in that dungeon, on the left of the picture and outside of its middle: left, top, right, bottom
BUILT = re.compile(r'the HD-2D view: .* and (\d+) were built')
MARKS = re.compile(r'the HD-2D view: .* (\d+) marks lie on its floors')


def run(given, folder, quality, commands, steps, *more, joins=JOINS, **how):
    folder.mkdir(parents=True)
    commands = sorted(['1 day 12 25', '2 play 0', f'3 most {given.heroes}', *commands], key=lambda command: int(command.split()[0]))
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    # The first one has to press something before, otherwise the second one's button makes that controller his
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--every-picture', '--seed', '1', '--screen', given.size,
            '--steps', str(steps), '--room-memory', str(16 * given.heroes), '--input', '240:12:244', *more, given.original]  # as much for each of them as one alone has in a test, whatever they share
    for number, who in enumerate(('--second', '--third', '--fourth')[:given.heroes - 1]):
        call[-1:-1] = [who, f'{joins + number * NEXT}:1:{joins + number * NEXT + 6}']
    return subprocess.run(call, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, timeout=600, **how)


def told(given, folder, quality, commands, steps, what, joins=JOINS):
    """What the program says at the end of the view of each of them."""
    done = run(given, folder, quality, commands, steps, '--time', joins=joins, stderr=subprocess.STDOUT, text=True, errors='replace')
    numbers = [int(number) for number in what.findall(done.stdout)]
    if done.returncode or len(numbers) != given.heroes:
        sys.exit('\n'.join([f'{folder.name}: the program ended with {done.returncode} and told of {len(numbers)} views', *last_words(done.stdout.splitlines(), 12)]))
    return numbers


def play(given, folder, place, quality, times):
    """How many rooms were built for each of them."""
    begin, rooms = PLACES[place]
    ways = [f'{BEGIN + (2 * time + is_back) * APART} as {who} room {rooms[0 if is_back else who]}' for time in range(times) for is_back in range(2) for who in range(1, given.heroes)]
    return told(given, folder, quality, [*begin, *ways], BEGIN + 2 * TIMES * APART + REST, BUILT)


def leave_marks(given, folder, quality):
    """How many marks lie on the floors for each of them. The first bomb goes off before there is a second one, the others in rooms of their own."""
    begin, rooms = PLACES['a dungeon']
    joins, parts, others = 360, 420, range(1, given.heroes)  # a bomb takes about 120 steps

    def bomb(step, who=''):
        return [f'{step} {who}give Bombs 0 1', f'{step + 1} {who}equip Bombs', f'{step + 2} {who}use Bombs']
    bombs = [line for who in others for line in bomb(parts + 20 + 10 * who, f'as {who} ')]
    return told(given, folder, quality, [*begin, *bomb(202), *(f'{parts} as {who} room {rooms[who]}' for who in others), *bomb(parts + 20), *bombs], parts + 280, MARKS, joins)


def rains_on(given, folder, quality):
    """How much of the panes of a window is another colour a moment later, from 0 to 1, while the first one lies there. Two views share the time of wind and rain."""
    begin, _ = PLACES['a dungeon']
    done = run(given, folder, quality, [*begin, f'{BEGIN} call HealthAdd -16'], FALLS + LATER + 2, '--film', f'{FALLS}:{FALLS + LATER + 1}:{LATER}', '-', stderr=subprocess.PIPE)
    wide, high = map(int, given.size.split('x'))
    size = 4 * wide * high
    if done.returncode or len(done.stdout) != 2 * size:
        sys.exit('\n'.join([f'The first one falls: the program ended with {done.returncode}', *last_words(done.stderr.decode(errors='replace').splitlines(), 12)]))
    left, top, right, bottom = (round(part * all_of_it) for part, all_of_it in zip(PANES, (wide, high, wide, high)))
    places = [4 * (y * wide + x) for y in range(top, bottom) for x in range(left, right)]
    return sum(done.stdout[at:at + 3] != done.stdout[size + at:size + at + 3] for at in places) / len(places)


def each(numbers):
    return ', '.join(map(str, numbers[:-1])) + f' and {numbers[-1]}'


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--heroes', type=int, default=2, choices=(2, 3, 4))
    words.add_argument('--quality', default='1,3')
    words.add_argument('--size', default='960x540')
    given = words.parse_args()
    wrong = 0
    with tempfile.TemporaryDirectory() as folder:
        for place in PLACES:
            for quality in given.quality.split(','):
                once, often = (play(given, Path(folder) / f'{place} {quality} {times}', place, quality, times) for times in (1, TIMES))
                wrong += once != often
                print(f'{"right" if once == often else "WRONG"}: {place}, quality {quality}: {each(once)} rooms were built when they had parted once, and {each(often)} after {TIMES} times', flush=True)
        for quality in given.quality.split(','):
            marks = leave_marks(given, Path(folder) / f'marks {quality}', quality)
            is_right = min(marks) == max(marks) > given.heroes
            wrong += not is_right
            print(f'{"right" if is_right else "WRONG"}: {given.heroes + 1} bombs, quality {quality}: {each(marks)} marks lie on the floors for each of them', flush=True)
        for quality in given.quality.split(','):
            much = rains_on(given, Path(folder) / f'falls {quality}', quality)
            wrong += much < 0.05
            print(f'{"right" if much >= 0.05 else "WRONG"}: the first one has fallen, quality {quality}: {LATER} steps later {much:.0%} of a window is new', flush=True)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
