#!/usr/bin/env python3
"""A hidden door sounds hollow, and nothing else does: knocks.py PROGRAM PACK ORIGINAL [--seeds 6,9] [--keep FOLDER]

A wall answers the sword (game/scripts/NovaKnock.gml). This goes through all floors with these dice and puts Link to every place at every wall from which
he could tap it. The doors that a bomb would open there have to be hollow over their own width and on both sides, walls that he can walk through must not
answer, and no other wall is hollow. Then he goes to each of these doors and strikes for real, before it, beside it and before it when it is open, shoots an
arrow and throws the boomerang and the hookshot at some of them, and what is heard has to be right.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

FLOORS = 13
LONGEST = 120000  # steps
SOUNDS = {'nothing': None, 'stone': 'Sound_NovaKnock', 'hollow': 'Sound_NovaKnock_Hollow'}
HITS = {'arrow': 'Sound_Arrow_Hit', 'boomerang': 'Sound_Hookshot', 'hookshot': 'Sound_Hookshot'}  # what one hears of the game itself then, at every wall


def play(given, folder, seed):
    """All floors with these dice, one after the other. What the game has written."""
    shutil.rmtree(folder, ignore_errors=True)  # An adventure that is saved there would be another one
    folder.mkdir(parents=True)
    lines = ['1 day 5 10', '2 play 0', '3 safe', '10 auto hears', '16 floor 1', *(f'240 give {thing} 0' for thing in ('Bow', 'Boomerang', 'Hookshot')), '246 call NovaKnock_Wake', '248 call NovaKnock_TryAll']
    (folder / 'nova-stage.txt').write_text('\n'.join(lines) + '\n')
    (folder / 'options.ini').write_text('[Display]\r\nHD2D="0"\r\n')
    command = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '320x240', '--steps', str(LONGEST), given.original]
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=3600)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    return done.stdout


def places(text, seed):
    """Every place at every wall"""
    wrong, floors = 0, re.findall(r'taps on floor (\d+): (.*?), (\d+) wrong((?:\n(?:WRONG|silent|crack|blank|illusion).*)*)', text)
    for floor, counts, mistakes, rest in floors:
        print(f'dice {seed}, floor {floor}: {counts}, {mistakes} wrong{rest if int(mistakes) else ""}')
        wrong += int(mistakes)
    if len(floors) != FLOORS:
        sys.exit('Not every floor has answered')
    return wrong


def strokes(text, seed):
    """What was heard after each real stroke, and after each shot"""
    wrong, hurt, count = 0, 0, dict.fromkeys(('stroke', *HITS), 0)
    for what, right, name, after in re.findall(r'^\[bot\] \d+ say (stroke|arrow|boomerang|hookshot) (\w+) at (.*)\n((?:(?!\[bot\] \d+ say ).*\n)*)', text, re.M):
        sounds = re.findall(r'^\[hear\] \d+ (\w+)', after, re.M)
        taps = [sound.rstrip('123') for sound in sounds if sound.startswith('Sound_NovaKnock')]
        count[what] += 1
        if what == 'stroke':
            is_right = any(sound.startswith('Sound_Sword') for sound in sounds) and taps == ([SOUNDS[right]] if SOUNDS[right] else [])
        else:  # Stone sounds as it always did. Where a wall is none they fly on, and may meet stone behind it
            is_right = taps == ([SOUNDS[right]] if right == 'hollow' else []) and (HITS[what] in sounds or right == 'nothing')
        if not is_right and 'Sound_Hurt' in sounds:  # Something has thrown him aside before he shot
            count[what] -= 1
            hurt += 1
        elif not is_right:
            wrong += 1
            print(f'dice {seed}, {what}, {name}: heard {" ".join(sounds) or "nothing"} instead of {right}')
    left_out = hurt + len(re.findall(r'^\[bot\] \d+ say no place', text, re.M))
    print(f'dice {seed}: at hidden doors ' + ', '.join(f'{number} times the {what}' for what, number in count.items()) + f', {wrong} wrong, {left_out} left out because something is in the way')
    return wrong


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--seeds', default='6,9')
    parser.add_argument('--keep', type=Path)
    given = parser.parse_args()
    wrong = 0
    with tempfile.TemporaryDirectory() as made:
        folder = given.keep or Path(made)
        for seed in map(int, given.seeds.split(',')):
            text = play(given, folder / str(seed), seed)
            wrong += places(text, seed) + strokes(text, seed)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
