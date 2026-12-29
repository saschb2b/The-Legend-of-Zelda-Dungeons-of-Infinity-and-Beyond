#!/usr/bin/env python3
"""Play at the arcade ice table. ice.py PROGRAM STAGED_PACK ORIGINAL [CASE ...]"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

SEATS = [('211 280', 'right'), ('301 280', 'left'), ('239 307', 'up'), ('272 307', 'up')]
CASES = {
    'alone': (1, []),
    'two': (2, []),
    'three': (3, []),
    'four': (4, []),
    'one goes home': (2, ['810 as 1 auto stops 830', '831 as 1 auto press B']),
    'first goes home': (3, ['810 auto stops 830', '831 auto press B']),
    'a controller goes': (2, []),
    'to another floor': (2, ['1200 floor 7']),
    'to another room': (2, ['1200 room 19', '1201 as 1 room 19']),
}


def play(args, case):
    count, more = CASES[case]
    away = case.startswith('to another')
    end = 1700 if away else 7600
    script = ['1 day 5 10', '1 safe', '2 play 0', '60 floor 6', '300 room 7', '304 clear', *more]
    buttons = ['--input', '240:12:244']
    if count > 1:
        script += [f'1 most {count}', f'420 auto party {count}']
    for i, (xy, way) in enumerate(SEATS[:count]):
        who = f'as {i} ' if i else ''
        step = 310 + 20 * i
        if i:
            off = ',990:16:991' if case == 'a controller goes' else ''
            buttons.extend([['', '--second', '--third', '--fourth'][i], f'{step}:1:{step + 4}{off}'])
        script += [f'{step + 30} {who}place {xy}', f'{step + 32} {who}face {way}',
                   f'{440 + 10 * i} {who}auto ice 1 {"101" if i % 2 else "0"}', f'{end - 15 + i} {who}get global Paused']
    script += [f'{end - 10} get oNovaIce Winner']
    with tempfile.TemporaryDirectory() as folder:
        saves = Path(folder)
        (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
        (saves / 'nova-stage.txt').write_text('\n'.join(sorted(script, key=lambda a: int(a.split()[0]))) + '\n')
        command = [args.program, '--additions', args.pack, '--saves', folder, '--hidden', '--fast', '--strict',
                   '--seed', '2', '--screen', '320x240', '--steps', str(end), *buttons, args.original]
        game = subprocess.run(command, capture_output=True, text=True, errors='replace', timeout=240)
    log = game.stdout + game.stderr
    poles = set(re.findall(r'ice: pole (\d)', log))
    won = re.findall(r'ice: round 1 won (\d)-(\d) with (\d)', log)
    failed = game.returncode or len(poles) != count or len(won) != int(not away)
    if won:
        west, east, players = map(int, won[0])
        failed |= max(west, east) != 5 or players != count - int('goes' in case)
    failed |= 'Paused 1' in log or 'Paused 0' not in log or bool(re.search(r'oNovaIce Winner \d', log))
    print('WRONG' if failed else 'right', case, sorted(poles), won, flush=True)
    if failed:
        print(log[-900:], flush=True)
    return bool(failed)


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('cases', nargs='*')
    given = parser.parse_args()
    cases = given.cases or list(CASES)
    wrong = sum(play(given, case) for case in cases)
    print(f'{len(cases)} games, {wrong} wrong')
    sys.exit(int(wrong > 0))
