#!/usr/bin/env python3
"""Somebody plays the whole game by himself, from the title to the end: whole_game.py PROGRAM PACK ORIGINAL [--seeds 2,6,9] [--one-life] [--view]

NovaBot (tools/stage/scripts/) presses the buttons of a controller. He lifts the bushes, blows up the castle's wall, finds what he finds, opens, buys
and eats what a player would, walks to every exit himself and fights whoever is there, Agahnim with all of his energy too. He sees where walls,
enemies and shots are, but he fights worse than a player. So he gets every heart back that somebody takes from him, and they are counted. That is the
only help. With --one-life he gets none, and says how far he came.
For every floor: its plan, the steps, the rooms that he saw and the hearts that he lost. He has to get to the end, no script may make an error, and every
room has to have its song 200 steps after he has come into it (NovaBotSongs.gml).
A game takes about ten minutes. The log of each is in FOLDER (--keep), with everything that he did and every button.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

# The title, a new adventure, and the bomb at the crack in the castle's wall
BUTTONS = '430:1:434,640:1:644,1120:1:1124,3600:2:3606'
BUSH = ['hands', 'beside oBush below', 'press A', 'wait 40', 'press A', 'wait 50', 'take oItem_Bombs']
FIELD = ['walk 184 40', 'press up 60', 'wait until free', *BUSH * 8, 'hands', 'beside oCastleWallDoor below']
CASTLE = ['wait 20', 'press down 45', 'wait 240', 'walk 168 100', 'press up 120', 'wait 100', 'wait until free']
FLOORS = 26                 # with the rooms of the tent
STEPS = 900000
PLAYED = re.compile(r'\[play\] floor (\S+) plan (\d+): (.+?) after (\d+) steps, rooms (\d+) of (\d+), lost ([\d.]+), now at step (\d+), (.*)')


def play(given, seed, folder):
    """A game that starts with nothing in its folder, because what another one has saved changes the title and with it the floors. So does the day."""
    after = ([] if given.one_life else ['safe']) + [f'play {given.steps}'] * FLOORS + ['end']
    commands = ['1 day 5 10'] + [f'1345 auto {words}' for words in FIELD] + [f'3600 auto {words}' for words in CASTLE + after]
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(given.view)}"\r\nHD2DQuality="1"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '320x240', '--steps', str(STEPS),
            *(['--every-picture'] if given.view else []), '--input', BUTTONS, given.original]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=3600)
    if given.keep:
        given.keep.mkdir(parents=True, exist_ok=True)
        (given.keep / f'{seed}.txt').write_text(done.stdout)
    return done


def tell(seed, done, one_life):
    """Prints what came of a game. True if it is what it has to be."""
    floors = [PLAYED.match(line).groups() for line in done.stdout.splitlines() if PLAYED.match(line)]
    for floor, plan, how, steps, seen, rooms, lost, *_ in floors:
        if not floor.endswith('s'):  # the tent
            print(f'  floor {floor:>2} plan {plan:>2}: {how}, {steps} steps, {seen} rooms, {float(lost):g} hearts lost')
    errors = [line for line in done.stdout.splitlines() if line.startswith('error') or 'script error' in line]
    songs = [line for line in done.stdout.splitlines() if line.startswith('[song]')]
    print(*(f'  {line}' for line in songs), sep='\n', end='\n' if songs else '')
    end = floors[-1][2] if floors else 'did not get into the castle'
    print(f'seed {seed}: {end}{"" if end == "WINS" or not floors else ", " + floors[-1][8]}, {len(errors)} errors, {len(songs)} wrong songs, the program ended with {done.returncode}', flush=True)
    return not errors and not songs and done.returncode == 0 and (end == 'WINS' or one_life and end == 'DIES')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--seeds', default='2,6,9')
    parser.add_argument('--one-life', action='store_true')
    parser.add_argument('--view', action='store_true', help='in the HD-2D view')
    parser.add_argument('--steps', type=int, default=120000, help='for one floor')
    parser.add_argument('--keep', type=Path, metavar='FOLDER')
    given = parser.parse_args()
    wrong = 0
    for seed in map(int, given.seeds.split(',')):
        with tempfile.TemporaryDirectory() as folder:
            wrong += not tell(seed, play(given, seed, Path(folder)), given.one_life)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
