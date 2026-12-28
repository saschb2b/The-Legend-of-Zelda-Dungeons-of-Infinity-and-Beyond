#!/usr/bin/env python3
"""What somebody does in one room counts where his friend is, too: two_rooms.py PROGRAM PACK ORIGINAL

Two heroes stand in two rooms of floor 11, each before blocks of another colour, and neither sees what lies beside the other (PARTY.md). A crystal that one of
them strikes, and the pearl that one of them carries, still move the blocks of both.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Ten seconds.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

UP, CONFIRM = 12, 1
BEGIN = ['1 day 5 10', '1 safe', '2 play 0', '60 floor 11', '300 clear']
RAISED = 'as 1 get oSwitchBlock Raised'  # of all that he sees: in room 4 its block and that of room 2, in room 2 only this one
CASES = {
    'a crystal': ([*BEGIN, '360 as 1 room 4', '361 as 1 clear', '364 room 3', '365 clear', f'390 {RAISED}', '400 set oCrystalSwitch Hit 1', f'440 {RAISED}',
                   '470 set oCrystalSwitch Hit 1', f'510 {RAISED}'], {390: '1 0', 440: '0 1', 510: '1 0'}),
    'the pearl': ([*BEGIN, '360 as 1 room 2', '361 as 1 clear', '364 room 4', '365 clear', f'390 {RAISED}', '400 give MoonPearl', '402 beside oSwitchBlock 0 24',
                   f'460 {RAISED}'], {390: '0', 460: '1'}),
}


def play(given, commands):
    with tempfile.TemporaryDirectory() as folder:
        saves = Path(folder)
        (saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\n')
        (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
        call = [given.program, '--additions', given.pack, '--saves', folder, '--hidden', '--fast', '--strict', '--seed', '2', '--screen', '320x240', '--steps', '520',
                '--input', f'240:{UP}:244', '--second', f'330:{CONFIRM}:334', given.original]
        return subprocess.run(call, capture_output=True, text=True, errors='replace', timeout=100)


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    given = parser.parse_args()
    wrong = 0
    for name, (commands, expected) in CASES.items():
        game = play(given, commands)
        said = {int(step): what for step, what in re.findall(r'^\[stage\] (\d+) hero 1: oSwitchBlock Raised (.*?)\s*$', game.stdout, re.M)}
        good = game.returncode == 0 and said == expected
        wrong += not good
        print(f'{"right" if good else "WRONG"}  {name}: {said}' + ('' if good else f', expected {expected}\n' + '\n'.join((game.stdout + game.stderr).splitlines()[-12:])), flush=True)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
