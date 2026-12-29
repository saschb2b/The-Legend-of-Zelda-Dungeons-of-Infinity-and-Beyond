#!/usr/bin/env python3
"""Three or four programs play whole floors together, each its own hero: online_bots.py --build DIR --game ORIGINAL [--players 4] [--floor 1] [--floors 3] [--delay 40] [--loss 1]

As `whole_game.py --heroes 4`, but every hero has a program of his own. That one alone presses his buttons (tools/stage/scripts/NovaBotParty.gml), and they go over a line
of his own to the host (online_four.py). They begin on --floor and play --floors of them, from the door to the stairs. In every second all programs have to have the same
sum, nobody may stand where nobody can be (NovaMinds.gml), no script may make an error, and each hero has to get to the stairs of every floor.
"""
import argparse
import os
import re
import sys
import tempfile
import time
from pathlib import Path

from online_four import ROOT, Adventure, fill_memory

PLAYED = re.compile(r'\[play\] HERO (\d) floor (\S+) plan (\d+): (.+?) after (\d+) steps, rooms (\d+) of (\d+)')


class Floors(Adventure):
    steps = 2000000

    def __init__(self, args, folder):
        super().__init__(args, folder)
        self.read = {}
        self.ways, self.wrong = {}, []

    def stage(self, i):
        """The host steps out of the door before anybody is there: beside whoever stands in it nobody has room."""
        if i:
            return ['1 day 5 10', '2 menu']
        return ['1 day 5 10', '2 play 0', f'60 floor {self.args.floor}', '120 safe', f'121 dice {self.args.seed}', '200 set global NovaNetLets 1', '210 auto press up 40', '400 auto minds',
                f'401 auto party {self.args.players}', *[f'402 auto play {self.args.steps}'] * self.args.floors, *['3000 net direct'] * self.args.direct]

    def buttons(self, i):
        return '9:12:10'

    def look(self):
        """What the programs have told since the last time. Each tells of its own hero how he has played."""
        for i in self.players:
            path = self.folder / str(i) / 'output'
            if not path.exists():
                continue
            with path.open('rb') as log:
                log.seek(self.read.get(i, 0))
                text = log.read()
            end = text.rfind(b'\n') + 1
            self.read[i] = self.read.get(i, 0) + end
            for line in text[:end].decode(errors='replace').splitlines():
                if (match := PLAYED.search(line)) and int(match[1]) == i:
                    self.ways.setdefault(i, []).append(f'floor {match[2]} {match[4]} after {match[5]} steps, {match[6]} of {match[7]} rooms')
                if line.startswith('[wrong]') or 'script error' in line or line.startswith('error'):
                    self.wrong.append(f'{i}: {line[:300]}')

    def are_through(self):
        self.look()
        return bool(self.wrong) or all(len(self.ways.get(i, [])) >= self.args.floors for i in self.players)

    def play(self):
        self.start(0)
        self.wait(lambda: self.code)
        for i in range(1, self.args.players):
            self.start(i)
            self.wait(lambda: self.visits.get(i))
        began, first = time.monotonic(), max(self.sums[0], default=0)
        try:
            self.wait(self.are_through)
        finally:
            self.look()
            steps, seconds = max(self.sums[0], default=0) - first, time.monotonic() - began
            alike = set.intersection(*(set(sums) for sums in self.sums.values()))
            for i, ways in sorted(self.ways.items()):
                print(f'  hero {i}: ' + '; '.join(ways))
            print(*(f'  {line}' for line in self.wrong[:12]), sep='\n', end='\n' if self.wrong else '')
            print(f'{len(self.players)} programs, {self.args.delay} ms, {self.args.loss}% loss, floors from {self.args.floor}: {len(alike)} matching sums, {steps} steps, {steps / max(seconds, 1):.0f} in a second, '
                  f'{len(self.wrong)} wrong', flush=True)
        lost = [way for ways in self.ways.values() for way in ways if 'stairs' not in way and 'WINS' not in way]
        return not self.wrong and not lost


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL', ROOT.parent / 'data'))
    parser.add_argument('--players', type=int, default=4, choices=[2, 3, 4])
    parser.add_argument('--direct', action='store_true', help='after joining, let each program press the bots’ buttons itself from step 3000')
    parser.add_argument('--hd', action='store_true', help='play in HD-2D')
    parser.add_argument('--floor', type=int, default=1)
    parser.add_argument('--floors', type=int, default=3)
    parser.add_argument('--seed', type=int, default=2)
    parser.add_argument('--steps', type=int, default=60000, help='for one floor')
    parser.add_argument('--delay', type=int, default=40)
    parser.add_argument('--loss', type=int, default=0)
    parser.add_argument('--timeout', type=int, default=3000)
    parser.add_argument('--keep', type=Path)
    args = parser.parse_args()
    args.fault = None
    with tempfile.TemporaryDirectory() as work:
        folder = args.keep or Path(work)
        folder.mkdir(exist_ok=True, parents=True)
        adventure = Floors(args, folder)
        try:
            is_right = adventure.play()
        finally:
            adventure.close()
    sys.exit(not is_right)
