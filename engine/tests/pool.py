#!/usr/bin/env python3
"""The pool table of the pub: pool.py PROGRAM PACK ORIGINAL [CASE ...]

Somebody plays by himself there (tools/stage/scripts/NovaBotPool.gml), alone, with one friend or with three, up to the golden ball. In other rounds one goes home, a controller is switched
off, or all of them are taken to another floor. Each time whoever is left plays on, everybody can walk again afterwards, and nothing of the game stays behind. The best round of whoever has
played alone is still known when the program begins anew.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. A minute.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

UP, CONFIRM, OFF = 12, 1, 16
PUB = ['1 day 5 10', '1 safe', '2 play 0', '60 floor 6', '300 room 19', '304 clear', '306 beside oPoolTable', '308 face right']
FREE = ['get global Paused', 'get oNovaPool State', 'get oLink State']  # a moment before the end
JOINS = {1: ('--second', 330, '204 88', 'left'), 2: ('--third', 350, '174 114', 'up'), 3: ('--fourth', 370, '188 114', 'up')}


class Case:
    """Who plays, for how many strokes, and what else happens. `wins` is what somebody has to say in the end. `keeps`: the program begins anew, and then knows the best round."""

    def __init__(self, heroes, steps, more=(), leaves=None, off=0, wins=1, keeps=False):
        self.heroes, self.steps, self.more, self.leaves, self.off, self.wins, self.keeps = heroes, steps, list(more), leaves or {}, off, wins, keeps

    def commands(self):
        said = [*PUB, *([f'1 most {self.heroes}'] if self.heroes > 2 else [])]
        for hero in range(1, self.heroes):
            _, step, place, way = JOINS[hero]
            said += [f'{step + 30} as {hero} place {place}', f'{step + 32} as {hero} face {way}']
        if self.heroes > 1:
            said.append(f'420 auto party {self.heroes}')  # so that each of them has a player of his own
        for hero in range(self.heroes):
            said.append(f'{440 + 10 * hero} ' + (f'as {hero} ' if hero else '') + f'auto pool 1 {self.leaves.get(hero, 1000)}')
        said += self.more + [f'{self.steps - 20 + i} {word}' for i, word in enumerate(FREE)]
        return sorted(said, key=lambda line: int(line.split()[0]))

    def presses(self):
        given = ['--input', f'240:{UP}:244']
        for hero in range(1, self.heroes):
            option, step, _, _ = JOINS[hero]
            given += [option, f'{step}:{CONFIRM}:{step + 4}' + (f',{self.off}:{OFF}:{self.off + 1}' if self.off and hero == 1 else '')]
        return given


CASES = {
    'alone': Case(1, 7000, keeps=True),
    'two': Case(2, 14000),
    'four': Case(4, 26000),
    'one goes home': Case(2, 12000, leaves={1: 3}),
    'whoever has the cue goes home': Case(3, 16000, leaves={0: 2}),
    'a controller goes': Case(2, 12000, off=1100),
    'to another floor': Case(2, 1700, ['1300 floor 7'], wins=0),
    'to another room': Case(2, 1700, ['1300 room 7'], wins=0),
}


def play(given, case):
    with tempfile.TemporaryDirectory() as folder:
        saves = Path(folder)
        (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
        (saves / 'nova-stage.txt').write_text('\n'.join(case.commands()) + '\n')
        call = [given.program, '--additions', given.pack, '--saves', folder, '--hidden', '--fast', '--strict', '--seed', '2', '--screen', '320x240', '--steps', str(case.steps), *case.presses(), given.original]
        game = subprocess.run(call, capture_output=True, text=True, errors='replace', timeout=300)
        if not case.keeps or game.returncode:
            return game, None
        (saves / 'nova-stage.txt').write_text('\n'.join([*PUB, '440 auto pool 1 1000', '520 get oNovaPool Best']) + '\n')
        call[call.index('--steps') + 1] = '530'
        later = subprocess.run(call, capture_output=True, text=True, errors='replace', timeout=300).stdout
        known = re.search(r'oNovaPool Best (\d+)', later)
        return game, int(known[1]) if known else 0


def look_at(given, name):
    case = CASES[name]
    game, best = play(given, case)
    said = game.stdout
    won = re.findall(r'pool: round (\d+) won by (\d) of (\d) with (\d+) strokes', said)
    left = {int(step): what.strip() for step, what in re.findall(r'^\[stage\] (\d+) (.*)$', said, re.M) if int(step) >= case.steps - 20}
    wrong = []
    if game.returncode:
        wrong.append(f'exit {game.returncode}')
    if len(won) != case.wins:
        wrong.append(f'{len(won)} rounds have been won and not {case.wins}')
    if case.keeps and won and best != int(won[0][3]):
        wrong.append(f'the best round is {best} afterwards')
    if not any('Paused 0' in what for what in left.values()):
        wrong.append('somebody cannot walk')
    if any(re.search(r'oNovaPool State \d', what) for what in left.values()):
        wrong.append('the game at the table is still there')
    return name, won, left, wrong, said + game.stderr


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('case', nargs='*', help=', '.join(CASES))
    given = parser.parse_args()
    bad = 0
    with ThreadPoolExecutor(2) as workers:
        for name, won, left, wrong, said in workers.map(lambda name: look_at(given, name), given.case or CASES):
            bad += bool(wrong)
            print(f'{"WRONG" if wrong else "right"}  {name}: ' + (', '.join(f'{strokes} strokes, won by {who}' for _, who, _, strokes in won) or 'nobody has won'), flush=True)
            if wrong:
                print('       ' + ', '.join(wrong) + f'\n       {left}\n' + '\n'.join(said.splitlines()[-25:]))
    print(f'{bad} wrong')
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
