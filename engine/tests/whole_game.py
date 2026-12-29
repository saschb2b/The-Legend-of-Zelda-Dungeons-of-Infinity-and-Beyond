#!/usr/bin/env python3
"""Somebody plays the whole game by himself, from the title to the end: whole_game.py PROGRAM PACK ORIGINAL [--seeds 2,6,9] [--one-life] [--view [QUALITY] [--behind]] [--heroes 4]

NovaBot (tools/stage/scripts/) presses the buttons of a controller. He lifts the bushes, blows up the castle's wall, finds what he finds, opens, buys
and eats what a player would, walks to every exit himself and fights whoever is there, Agahnim with all of his energy too. He sees where walls,
enemies and shots are, but he fights worse than a player. So he gets every heart back that somebody takes from him, and they are counted. That is the
only help. With --one-life he gets none, and says how far he came.
For every floor: its plan, the steps, the rooms that he saw and the hearts that he lost. He has to get to the end, no script may make an error, and every
room has to have its song 200 steps after he has come into it (NovaBotSongs.gml). Where he knows no way on he has failed, but he is put on the next floor and
plays on, because something may go wrong there as well.
With --heroes 2, 3 or 4 the others step out of him before the hole in the castle's wall, and each of them plays by himself from there on (NovaBotParty.gml).
Then none of them may ever stand in a wall, outside of the picture or the like (NovaMinds.gml).
Who finds no way to his friend on the stairs steps back and comes in again beside him, as people would. That is told: look why he had to.
The first one cannot do that. He is brought to his friend, and that is told, too.
With --visits 6000 one after the other of them goes home, each time after so many steps, and comes in again after half as many. The first one always stays.
A game takes about ten minutes. The log of each is in FOLDER (--keep), with everything that he did and every button, also of one that hangs or takes
longer than --limit. Then gdb says where it stands. With a program that has the sanitizers (scene.py --checks) give it more time.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import LETS_GDB_IN, fill_memory, last_words, where  # noqa: E402

# The title and a new adventure. In HD-2D the flight into the forest waits until every picture is ready, so nothing after it has a fixed step
BUTTONS = '430:1:434,640:1:644,1120:1:1124'
BUSH = ['hands', 'beside oBush below', 'press A', 'wait 40', 'press A', 'wait 50', 'take oItem_Bombs']
FIELD = ['walk 184 40', 'press up 60', 'wait until free', *BUSH * 8, 'hands', 'beside oCastleWallDoor below']
BANG = ['press X 6', 'wait 11', 'press down 45', 'wait 240']  # the bomb at the crack in the castle's wall
CASTLE = ['walk 168 100', 'press up 120', 'wait 100', 'wait until free']
FLOORS = 26                 # with the rooms of the tent
STEPS = 900000
SILENT = 600                # seconds after which a game hangs that says nothing. He always does something
HEROES = 'first', 'second', 'third', 'fourth'
LOST = 'KNOWS NO WAY ON'    # then he is put on the next floor, for the sake of what may happen there
PLAYED = re.compile(r'\[play\] (?:HERO (\d) )?floor (\S+) plan (\d+): (.+?) after (\d+) steps, rooms (\d+) of (\d+), lost ([\d.]+), now at step (\d+), (.*)')


def play(given, seed, folder, log):
    """A game that starts with nothing in its folder, because what another one has saved changes the title and with it the floors. So does the day.
    Returns its exit code, or what was wrong when it had to be stopped."""
    after = BANG + [f'party {given.heroes}'] * (given.heroes > 1) + CASTLE + ['safe'] * (not given.one_life) + [f'play {given.steps}'] * FLOORS + ['end']
    commands = ['1 day 5 10', *(['200 set global NovaThirdKeysOfRoom 1'] if given.behind else []), *(['2 auto minds'] * (given.heroes > 1)), *([f'2 auto visits {given.visits}'] * (given.visits > 0))]
    commands += [f'1345 auto {words}' for words in FIELD] + [f'3600 auto {words}' for words in after]
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(given.view > 0)}"\r\nHD2DQuality="{max(given.view, 1)}"\r\nCamera="{int(given.behind)}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '320x240', '--steps', str(STEPS),
            *(['--every-picture', '--every', str(given.every)] if given.view else []), '--input', BUTTONS, given.original]
    began = heard = time.monotonic()
    size = 0
    with log.open('wb') as text, subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=text, stderr=text, **LETS_GDB_IN) as game:
        try:
            while True:
                try:
                    return game.wait(2)
                except subprocess.TimeoutExpired:
                    now, before, size = time.monotonic(), size, log.stat().st_size
                    heard = now if size > before else heard
                    if now - heard > SILENT or now - began > given.limit * 60:
                        why = f'nothing heard for {SILENT} s' if now - heard > SILENT else f'not at its end after {given.limit:g} minutes'
                        return '\n    '.join([f'{why}, it is in', *where(game)])
        finally:
            game.kill()


def tell(seed, end, lines, one_life):
    """Prints what came of a game. True if it is what it has to be."""
    floors = [PLAYED.match(line).groups() for line in lines if PLAYED.match(line)]
    for who, floor, plan, how, steps, seen, rooms, lost, *_ in floors:
        if not floor.endswith('s'):  # the tent
            print(f'  {"" if who is None else f"{HEROES[int(who)]:<7}"}floor {floor:>2} plan {plan:>2}: {how}, {steps} steps, {seen} rooms, {float(lost):g} hearts lost')
    errors = [line for line in lines if line.startswith('error') or 'script error' in line]
    songs = [line for line in lines if line.startswith('[song]')]
    places = [line for line in lines if line.startswith('[wrong]')]
    again = [line for line in lines if line.startswith('[bot]') and ('steps back and comes in again' in line or 'is brought to his friend' in line)]
    visits = sum(line.startswith('[bot]') and 'goes home' in line for line in lines)
    print(*(f'  {line}' for line in songs + places + again), sep='\n', end='\n' if songs or places or again else '')
    if end != 0:
        print(*(f'  | {line}' for line in last_words(lines, 20)), sep='\n')
    how = floors[-1][3] if floors else 'did not get into the castle'
    lost_ways = [floor for _, floor, _, came, *_ in floors if came == LOST]
    print(f'seed {seed}: {how}{"" if how == "WINS" or not floors else ", " + floors[-1][9]}{", lost his way on floor " + ", ".join(lost_ways) if lost_ways else ""}, '
          f'{f"one went home {visits} times, " if visits else ""}{len(errors)} errors, {len(songs)} wrong songs, {len(places)} wrong places, ' + (f'the program ended with {end}' if isinstance(end, int) else end), flush=True)
    return not errors and not songs and not places and end == 0 and not lost_ways and (how == 'WINS' or one_life and how == 'DIES')


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--seeds', default='2,6,9')
    parser.add_argument('--one-life', action='store_true')
    parser.add_argument('--view', nargs='?', type=int, const=1, default=0, metavar='QUALITY', help='in the HD-2D view, 1 smallest to 4 best')
    parser.add_argument('--behind', action='store_true', help='with that: from behind the player. Up stays north for him')
    parser.add_argument('--every', type=int, default=1, help='with --view: only draw after so many steps')
    parser.add_argument('--limit', type=float, default=60, metavar='MINUTES', help='for one game')
    parser.add_argument('--heroes', type=int, choices=(1, 2, 3, 4), default=1, help='so many, each with a head of his own')
    parser.add_argument('--visits', type=int, default=0, metavar='STEPS', help='with --heroes: one of the others goes home each time after so many steps, and comes in again later')
    parser.add_argument('--steps', type=int, help='for one floor: 120000, and 200000 for several, who often go the same ways twice')
    parser.add_argument('--keep', type=Path, metavar='FOLDER')
    given = parser.parse_args()
    given.steps = given.steps or (200000 if given.heroes > 1 else 120000)
    wrong = 0
    for seed in map(int, given.seeds.split(',')):
        with tempfile.TemporaryDirectory() as folder:
            log = (given.keep or Path(folder)) / f'{seed}.txt'
            log.parent.mkdir(parents=True, exist_ok=True)
            end = play(given, seed, Path(folder), log)
            wrong += not tell(seed, end, log.read_text(errors='replace').splitlines(), given.one_life)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
