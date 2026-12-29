#!/usr/bin/env python3
"""Cucco Hop, alone and with friends. dance.py PROGRAM PACK ORIGINAL [CASE ...]"""
import argparse
from collections import defaultdict
import re
import subprocess
import tempfile
from pathlib import Path

from pool import Case, fill_memory

HALL = ['1 day 5 10', '1 safe', '2 play 0', '60 floor 6', '300 room 7', '304 clear', '306 place 275 401', '308 face up']
FEET = ['275 401', '236 401', '287 402', '224 402']


class Dance(Case):
    def __init__(self, heroes, rounds=1, misses='', more=(), off=0):
        super().__init__(heroes, 1550 + rounds * 768, more=more, off=off)
        self.rounds, self.misses = rounds, misses

    def commands(self):
        said = HALL + ['1 most 4']
        if self.heroes > 1:
            said.append(f'420 auto party {self.heroes}')
        for i in range(self.heroes):
            said += [f'{430 + i} as {i} place {FEET[i]}', f'{435 + i} as {i} face up',
                     f'{440 + 4*i} as {i} auto dance {self.rounds} ' + (self.misses if i == 0 else '')]
        said += self.more + ['530 net tell', '560 get oNovaDance Beat', f'{self.steps - 36} get oNovaDance Beat']
        for i in range(self.heroes):
            said.append(f'{self.steps - 30 + i} as {i} get global Paused')
        return sorted(said, key=lambda line: int(line.split()[0]))


CASES = {
    'alone': Dance(1),
    'two': Dance(2, 4),
    'one miss': Dance(2, misses='000010'),
    'three': Dance(3, 3),
    'four': Dance(4, 2),
    'one goes home': Dance(3, more=['850 as 2 call NovaParty_Part 2']),
    'a dancer goes home': Dance(2, more=['850 as 1 call NovaParty_Part 1']),
    'a seat opens': Dance(3, more=['850 as 1 call NovaParty_Part 1']),
    'a controller goes': Dance(2, off=850),
    'to another floor': Dance(2, more=['850 floor 7']),
    'to another room': Dance(2, more=['850 room 19']),
}


def play(args, name):
    case = CASES[name]
    with tempfile.TemporaryDirectory() as folder:
        saves = Path(folder)
        (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
        (saves / 'nova-stage.txt').write_text('\n'.join(case.commands()) + '\n')
        call = [args.program, '--additions', args.pack, '--saves', folder, '--hidden', '--fast', '--strict',
                '--seed', '2', '--screen', '320x240', '--steps', str(case.steps), *case.presses(), args.original]
        game = subprocess.run(call, capture_output=True, text=True, errors='replace', timeout=150)
    said = game.stdout
    rounds = re.findall(r'dance: round (\d+) together (\d+) of 28 pad (\d) of (\d)', said)
    wrong = []
    if game.returncode or 'error:' in said:
        wrong.append('a script failed')
    if f'Together: heroes {case.heroes},' not in said or not re.search(r'560 oNovaDance Beat \d', said):
        wrong.append('they did not come')
    if not name.startswith('to another'):
        if len(set(r[0] for r in rounds)) != case.rounds:
            wrong.append('wrong number of rounds')
        if any(int(r[1]) != 28 - case.misses.count('1') for r in rounds):
            wrong.append('wrong number of beats')
    if re.search(rf'{case.steps - 36} oNovaDance Beat \d', said) or said.count('Paused 0') < case.heroes:
        wrong.append('somebody is not free to walk')
    if name == 'a seat opens' and sorted(r[2] for r in rounds) != ['0', '1']:
        wrong.append('a friend stayed in the queue beside a free pad')
    if name in ('three', 'four'):
        turns = defaultdict(dict)
        for hero, number, pad in re.findall(r'\[bot\] HERO (\d+) \d+ dance: round (\d+) together \d+ of 28 pad (\d)', said):
            turns[int(number)][int(hero)] = int(pad)
        expected = [0, 1] + [2] * (case.heroes - 2)
        for n in range(1, case.rounds + 1):
            if sorted(turns[n].values()) != expected:
                wrong.append(f'wrong places in round {n}')
            if n > 1 and any(turns[n - 1].get(i) == turns[n].get(i) == 2 for i in range(case.heroes)):
                wrong.append('somebody waited twice')
    print(('WRONG' if wrong else 'right'), name, rounds, ', '.join(wrong), flush=True)
    if wrong:
        print('\n'.join(line for line in (said + game.stderr).splitlines() if line.startswith(('[stage]', '[bot]', 'Together: heroes')) or 'error' in line.lower())[-2000:])
    return bool(wrong)


def finger(args):
    """Tap two opposite corners and the middle in the close picture of an upright phone."""
    taps = [(425, 300, 300), (455, 390, 370), (485, 347, 337)]
    commands = ['1 day 5 10', '1 safe', '2 play 0', '16 floor 6', '200 room 7', '204 clear',
                '212 place 275 401', '213 face up']
    for at, _, _ in taps:
        commands += [f'{at + 15} get oLink x', f'{at + 16} get oLink y']
    commands.append('548 get global Paused')
    with tempfile.TemporaryDirectory() as folder:
        saves = Path(folder)
        (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="1"\r\nHD2DQuality="3"\r\n')
        (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
        presses = ['340:A:346', *(f'{at}:{x}:{y}:{at + 10}' for at, x, y in taps), '510:B:516']
        call = [args.program, '--additions', args.pack, '--saves', folder, '--hidden', '--fast', '--strict',
                '--seed', '6', '--screen', '540x1170', '--steps', '550', '--touch', '1.5', '--fingers', ','.join(presses),
                '--shots', '330,410,441,470,500', '--shots-to', folder, args.original]
        game = subprocess.run(call, capture_output=True, text=True, errors='replace', timeout=150)
    said = game.stdout
    feet = [int(n) for n in re.findall(r'\[stage\] \d+ oLink [xy] (\d+)', said)]
    wrong = game.returncode or 'error:' in said or '548 global Paused 0' not in said or len(feet) != 6
    if not wrong:
        x, y = feet[-2:]
        wrong = feet[:4] != [x - 12, y - 12, x + 12, y + 12]
    print('WRONG' if wrong else 'right', 'finger', feet, flush=True)
    if wrong:
        print((said + game.stderr)[-1000:])
    return bool(wrong)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('program', 'pack', 'original'):
        parser.add_argument(key)
    parser.add_argument('case', nargs='*')
    args = parser.parse_args()
    fill_memory()
    wrong = sum(finger(args) if name == 'finger' else play(args, name) for name in args.case or [*CASES, 'finger'])
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    raise SystemExit(main())
