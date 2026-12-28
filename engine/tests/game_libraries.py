#!/usr/bin/env python3
"""The game runs without interpreting a single instruction. Both generations of the game can read each other's players.

game_libraries.py PROGRAM PACK ORIGINAL [--old REFERENCE/game] [--players FILE ...]
PACK is the pack with the staging commands. --old runs the 2.2.4 game by the interpreter in two more scratch folders.
"""
import argparse
import base64
import json
import re
import subprocess
import tempfile
import zlib
from pathlib import Path

from broken_players import join, split
from scene import fill_memory

EMPTY = "how often each instruction ran\ninstructions and calls of the game's functions\ncalls of the library's functions"
WALK = '1 day 5 10\n2 play 0\n16 floor 1\n205 safe\n210 state\n260 state\n270 call User_Save\n415 state\n'
TITLE = ('--steps', '850', '--input', '430:1:435,610:1:616')


def play(args, folder, *buttons, stage='', old=False):
    folder.mkdir(exist_ok=True)
    if stage:
        (folder / 'nova-stage.txt').write_text(stage)
    if old:
        (folder / 'patch-version.txt').write_text('2.2.4\n')
    game = ['--interpret', args.old] if old else ['--additions', args.pack, args.original]
    command = [args.program, '--hidden', '--fast', '--strict', '--count', '--saves', folder, '--seed', '6', *buttons, *game]
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=120)
    if done.returncode or not old and EMPTY not in done.stdout:
        raise SystemExit(f'{folder.name}: exit {done.returncode}\n{done.stdout[-2400:]}')
    assert not list(folder.glob('Users_Unreadable*')), folder.name
    print(folder.name, 'legacy' if old else '0 interpreted instructions', flush=True)
    return done.stdout


def contents(file):
    _, body, _ = split(file)
    scores = re.search(rb'\[AHS\].*?data="([^"]+)"', file, re.S)[1]
    return json.loads(body.rstrip(b'\0')), json.loads(zlib.decompress(base64.b64decode(scores)).rstrip(b'\0'))


def exchange(args, folder, source, old=False):
    players, scores = contents(source)
    folder.mkdir()
    path = folder / 'Users'
    path.write_bytes(source)
    if old:
        log = play(args, folder, *TITLE, old=True)
        for name in ('xzip_read', 'xzip_write'):
            assert re.search(r'\d+ +\d+  ' + name + r'$', log, re.M), name
    else:
        log = play(args, folder, '--steps', '110', stage='1 day 5 10\n2 menu\n80 state\n95 call User_Save\n')
        assert '[stage] 95 called User_Save' in log, log[-500:]
    saved = path.read_bytes()
    again, kept = contents(saved)
    assert kept == scores, folder.name
    assert [user['Name'] for user in again] == [user['Name'] for user in players], folder.name
    assert [isinstance(user['SaveData'], dict) for user in again] == [isinstance(user['SaveData'], dict) for user in players], folder.name
    return saved


def run(args, work):
    play(args, work / 'start', *TITLE)
    new = (work / 'start/Users').read_bytes()
    for name, buttons in [('pad', ['--input', '215:15:245']), ('keys', ['--keys', '215:68:245']),
                          ('touch', ['--touch', '2', '--fingers', '215:right:245'])]:
        log = play(args, work / name, '--steps', '285', *buttons, stage=WALK)
        x = re.findall(r'\[state\] (?:210|260) playing; .*?Link at (\d+),', log)
        assert len(x) == 2 and int(x[1]) > int(x[0]), log[-640:]
        assert '[stage] 270 called User_Save' in log and contents((work / name / 'Users').read_bytes())[0]
    log = play(args, work / 'together', '--steps', '430', '--input', '215:12:220', '--second', '235:1:241', stage=WALK + '415 as 1 state\n')
    assert '[stage] 415 hero 1: playing' in log, log[-640:]
    if args.old:
        play(args, work / 'old', *TITLE, old=True)
        exchange(args, work / 'from-2.2.4', (work / 'old/Users').read_bytes())
        # Pass a distinctive name through both writers and both readers.
        before, _, after = split(new)
        players, _ = contents(new)
        players[0]['Name'] = 'Ada'
        marked = join(before, json.dumps(players).encode() + b'\0', after)
        written = exchange(args, work / 'marked', marked)
        assert marked != written
        older = exchange(args, work / 'to-2.2.4', written, old=True)
        exchange(args, work / 'back', older)
    players = Path(__file__).parent / 'players'
    files = sorted(players.glob('3.0.0-beta.[3-7]/*')) + args.players
    for i, file in enumerate(files):
        exchange(args, work / f'{i}-{file.parent.name}-{file.name}', file.read_bytes())


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path)
    parser.add_argument('pack', type=Path)
    parser.add_argument('original', type=Path)
    parser.add_argument('--old', type=Path)
    parser.add_argument('--players', type=Path, nargs='+', default=[])
    with tempfile.TemporaryDirectory() as tmp:
        run(parser.parse_args(), Path(tmp))
