#!/usr/bin/env python3
"""Ends the game hard each time that it is about to change a file of the player, and looks what is left of the players.

  python3 tests/platforms/hard_end.py PROGRAM ORIGINAL SAVES OUT

PROGRAM is the one for Linux, ORIGINAL PortMaster's zeldadoi.port, SAVES a folder savedata whose player has an adventure. The game begins a new
one in place of it. strace counts the calls that change a file in savedata/, and in one start after the other it kills the game at the first of
them, at the second and so on, like a handheld that is switched off. Then the players have to be those from before or those from after, and the
next start has to go well.
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from saves import facts
from start import FILLED

CHANGES = 'openat,write,writev,ftruncate,rename,renameat,renameat2,unlink,unlinkat'
FILES = 'Users', 'Users_Temp', 'options.ini', 'nova-menu.ini'
# "New adventure" > "Begin adventure" > "Replace your saved adventure?" > "Begin adventure"
BEGINS = '40:1:44,100:13:104,130:1:134,220:1:224,270:13:274,300:1:304'


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    program, original, saves, out = (Path(place).resolve() for place in sys.argv[1:])
    data, savedata = out / 'data', out / 'data/savedata'
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    # strace knows a file by its whole path. A new one is written beside it first
    paths = [word for name in FILES for file in (savedata / name, savedata / (name + '.new')) for word in ('-P', file)]

    def play(steps, presses, *strace):
        return subprocess.run([*strace, program, '--data', data, '--hidden', '--mute', '--fast', '--screen', '320x240', '--steps', steps, '--input', presses],
                              env={**os.environ, **FILLED, 'HOME': str(out)}, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors='replace', timeout=300)

    def begin(*inject):
        """The saves from before, and the adventure that takes the place of theirs."""
        shutil.rmtree(data, ignore_errors=True)
        shutil.copytree(saves, savedata)
        shutil.copy(original, data)
        return play('420', BEGINS, 'strace', '-f', '-qq', '-o', out / 'trace.txt', '-e', 'trace=' + CHANGES, *inject, *paths)

    before, whole = facts(saves), begin()
    after = facts(savedata)
    if whole.returncode or after == before:
        raise SystemExit(f'No new adventure has begun: {whole.returncode}\n{whole.stderr[-2000:]}')
    calls = [line.split(' ', 1)[1].strip() for line in (out / 'trace.txt').read_text(errors='replace').splitlines()]
    counts, mistakes = {}, 0
    for call in calls:
        kind = call.partition('(')[0]
        counts[kind] = counts.get(kind, 0) + 1  # strace counts each kind of call for itself
        if 'O_RDONLY' in call:
            continue
        killed = begin('-e', f'inject={kind}:signal=SIGKILL:when={counts[kind]}').returncode != 0
        left = sorted(file.name for file in savedata.iterdir())
        again = play('200', '40:1:44').returncode
        try:
            players = {name: value for name, value in facts(savedata).items() if name.startswith('UserData')}
        except (OSError, ValueError) as problem:
            players = repr(problem)
        right = killed and again == 0 and any(players == {name: value for name, value in state.items() if name.startswith('UserData')} for state in (before, after))
        mistakes += not right
        print('ok  ' if right else 'BAD ', re.sub(r'"[^"]*/', '"', call)[:100], '' if right else f'{killed=} {again=} {left=} {players=}', flush=True)
    print(f'{mistakes} mistakes' if mistakes else 'The players are always there.')
    return bool(mistakes)


if __name__ == '__main__':
    raise SystemExit(main())
