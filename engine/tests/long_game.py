#!/usr/bin/env python3
"""A game that goes on for hours needs no more memory than after its first round: long_game.py PROGRAM PACK ORIGINAL [--quality 1,3] [--behind] [--rounds 5]

One game goes from the title through all floors and back to the title, again and again, with four doors on each floor, while somebody without a plan
presses buttons and opens pages. Every round begins with the same dice and lists and has the same buttons, so in the same step of two rounds he sees
the same, and the program has to be as large as before. It is never quite so: what is made in the background is ready a little earlier or later. So the
middle of all these differences counts. In the first two rounds the view makes what it needs for every kind of floor, and the game opens its rooms. From
the third on the program may not grow by more than MORE in each. A machine that is slower than its game is late with something now and then, and one round
of a sound program is larger by some MB then. What is never given back makes every round larger. So of all rounds the one in the middle counts, and a slow
machine needs more of them (`--rounds 8`). OpenGL draws with the processor here, so pictures, meshes and shaders lie in the memory
of the program and count as well. What is large goes back to the system as soon as nobody needs it (LARGE), or the program would keep some of it from
round to round, a little more each time, only because something small lies above it. That needs Linux. With less than four rounds nothing is left to
compare, and it only plays: what a program with the sanitizers has given back stays with it for a while, so its size says nothing.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import os
import random
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import every_picture, fill_memory, last_words, memory_of, options  # noqa: E402
from soak import buttons  # noqa: E402

FLOORS = 14
FIRST, BEGIN = 2, 300                    # the step in which the first round begins, and the steps from the title to the first door
EACH, DOORS = 300, 4                     # the steps on each floor, and the doors there
ROUND, LOOK = BEGIN + EACH * FLOORS, 20  # the steps of a round, and between two looks at the memory
# The game gives a player every plan of a floor and every room before one comes again, as long as the program runs. Each round begins these lists anew
LISTS = 'call DungeonSeq_Init 0', 'call NovaBench_FreeLists', 'call NovaBench_RenewLists'
EVERY = 12                               # so many steps for each picture. A round is a multiple of it, or its steps would not have the same pictures
MORE = 4                                 # MB
LARGE = 128 * 1024                       # bytes


class Game:
    def __init__(self, given, quality, folder):
        self.name, self.sizes, self.log = f'quality {quality}', {}, folder / 'log.txt'
        folder.mkdir(parents=True)
        steps = FIRST + ROUND * given.rounds
        presses = [tuple(map(int, press.split(':'))) for press in buttons(random.Random(7), EACH * FLOORS, []).split(',')]
        keys, lines = [], [(step, 'here') for step in range(FIRST, steps, LOOK)]
        for start in range(FIRST, steps, ROUND):
            keys += [f'{start + BEGIN + down}:{button}:{start + min(BEGIN + up, ROUND)}' for down, button, up in presses]
            lines += [(start, 'quit')] if start > FIRST else []
            lines += [(start + 20, 'dice 5'), (start + 20, 'play 3'), (start + 60, 'safe')]
            lines += [(start + 60, line) for line in ('dice 5', *LISTS)]
            for floor in range(FLOORS):
                at = start + BEGIN + EACH * floor
                lines += [(at, 'dice 5')] + ([(at, f'free floor {floor}')] if floor else [])
                if floor != FLOORS - 1:  # the gate of the last one is closed
                    lines += [(at + 60 * door, 'free leave') for door in range(1, DOORS + 1)]
        (folder / 'nova-stage.txt').write_text('\n'.join(f'{step} {line}' for step, line in sorted(lines, key=lambda each: each[0])) + '\n')
        (folder / 'options.ini').write_text(options(int(quality), 0) + ('Camera="1"\r\n' if given.behind else ''))
        call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', *every_picture(given.program), '--every', str(EVERY),
                '--seed', '5', '--screen', given.screen, '--steps', str(steps), '--input', ','.join(keys), given.original]
        with self.log.open('wb') as log:
            self.process = subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=log, stderr=log, env=dict(os.environ, LIBGL_ALWAYS_SOFTWARE='1'))

    def look(self):
        """How large the program is now, for the step in which it is."""
        with self.log.open('rb') as log:
            log.seek(max(self.log.stat().st_size - 4000, 0))
            told = [line.split() for line in log.read().decode(errors='replace').splitlines() if line.startswith('[stage] ')]
        steps = [int(words[1]) for words in told if len(words) > 1 and words[1].isdigit()]
        size = memory_of(self.process)
        if size and steps and steps[-1] >= FIRST:
            turn, step = divmod(steps[-1] - FIRST, ROUND)
            if turn > 0 and turn not in self.sizes:
                print(f'{self.name}: round {turn} is over, {self.usual(turn - 1):.0f} MB', flush=True)
            self.sizes.setdefault(turn, {}).setdefault(step // LOOK, size)

    def usual(self, turn):
        """How many MB it had in the middle of all steps of a round"""
        return statistics.median(self.sizes.get(turn, {0: 0}).values())

    def grown(self, before, after):
        """By how many MB it has grown between two rounds, step by step, and of all these the one in the middle"""
        both = self.sizes[before].keys() & self.sizes[after].keys()
        return statistics.median(self.sizes[after][step] - self.sizes[before][step] for step in both) if both else 0

    def judge(self, rounds):
        """What is wrong, or nothing. All sizes stay in the folder, one line for each round"""
        (self.log.parent / 'sizes.txt').write_text(''.join(' '.join(f'{step * LOOK}:{size}' for step, size in sorted(sizes.items())) + '\n' for _, sizes in sorted(self.sizes.items())))
        if self.process.returncode:
            return f'ended with {self.process.returncode}:\n' + '\n'.join(last_words(self.log.read_text(errors='replace').splitlines(), 6))
        if len(self.sizes) < rounds:
            return f'seen in {len(self.sizes)} of {rounds} rounds only'
        grown = statistics.median(self.grown(turn, turn + 1) for turn in range(2, rounds - 1)) if rounds > 3 else 0
        return f'it has grown by {grown:.1f} MB in each round since its third one' if grown > MORE else ''


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('--quality', default='1,3', help='of the HD-2D view, 0 is the flat one')
    parser.add_argument('--behind', action='store_true', help='from behind the player')
    parser.add_argument('--rounds', type=int, default=5)
    parser.add_argument('--screen', default='640x480')
    parser.add_argument('--keep', help='a folder that is not there yet, for what the games were told and what they said')
    given = parser.parse_args()
    fill_memory()
    os.environ['MALLOC_MMAP_THRESHOLD_'] = str(LARGE)
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(given.keep or temporary).resolve()
        games = [Game(given, quality, folder / quality) for quality in given.quality.split(',')]
        try:
            while any([game.process.poll() is None for game in games]):
                time.sleep(0.1)
                for game in games:
                    game.look()
        finally:
            for game in games:
                game.process.kill()
        wrong = 0
        for game in games:
            fault = game.judge(given.rounds)
            wrong += bool(fault)
            print(f'{game.name}: {", ".join(f"{game.usual(turn):.0f}" for turn in sorted(game.sizes))} MB, round by round. {fault or "right"}')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
