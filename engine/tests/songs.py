#!/usr/bin/env python3
"""The song that was wished last is heard: songs.py PROGRAM PACK ORIGINAL

A door, a house, a warp, the stairs and the end of a star lead to another song, and a menu or a house makes one quieter for a while (game/scripts/__Music.gml).
This lets the music go through every two of these wishes with 0 to 95 steps between them, and through every three with some of these distances. Then Link
goes with a star through a door between two songs and through a warp, for real. Whether every room of a whole game has its song says whole_game.py.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402


def play(given, seed, commands, steps, buttons=''):
    """A new adventure with these commands of the stage. What the game has written."""
    with tempfile.TemporaryDirectory() as folder:
        lines = ['1 day 5 10', '2 play 0', *commands]
        (Path(folder) / 'nova-stage.txt').write_text('\n'.join(lines) + '\n')
        (Path(folder) / 'options.ini').write_text('[Display]\r\nHD2D="0"\r\n')
        command = [given.program, '--additions', given.pack, '--saves', folder, '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '320x240', '--steps', str(steps)]
        done = subprocess.run([*command, *(['--input', buttons] if buttons else []), given.original], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=1800)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    return done.stdout


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    given = parser.parse_args()
    text = play(given, 6, ['16 floor 1', '246 call NovaSongs_TryAll'], 2000)
    told = re.search(r'^songs: (\d+) orders of wishes, (\d+) wrong', text, re.M)
    if not told:
        sys.exit('The trial of the wishes has not come to its end')
    print(*(line[:300] for line in re.findall(r'^WRONG .*', text, re.M)[:40]), told[0], sep='\n')
    wrong = int(told[2])
    for name, seed, floor, room, commands in [
        ('a door while the star goes out', 6, 10, 4, ['202 place 128 60 0', '214 set oLink alarm.8 100']),
        ('a warp with the star', 9, 7, 32, ['202 beside oWarp 8 48'])]:
        commands = [f'16 floor {floor}', f'200 room {room}', '201 clear', commands[0], '203 face up', '212 let oLink UpdateState 21', *commands[1:], '700 get global CurrentRoomIndex']
        text = play(given, seed, commands, 710, '240:12:300')
        there = re.search(r'global CurrentRoomIndex (\d+)', text)
        if not there or int(there[1]) == room:
            sys.exit(f'{name}: he has not come into another room')
        mistakes = re.findall(r'^\[song\] (.*)', text, re.M)
        print(f'{name}: {"; ".join(mistakes) or "the right song"}')
        wrong += len(mistakes)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
