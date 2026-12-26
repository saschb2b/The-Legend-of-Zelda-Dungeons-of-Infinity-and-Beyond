#!/usr/bin/env python3
"""Lets the game play itself for a long time on a clock that is never even, and looks for what hangs, crashes or fails.

  engine/tools/soak.py                                        a game of two minutes on every floor, some of them at once
  engine/tools/soak.py --floors 1,6 --seeds 1,2,3 --minutes 10
  engine/tools/soak.py --floors 1 --seeds 3 --minutes 2       one of them again, with the same buttons

Link walks through whole rooms and through doors, fights, uses, throws and drops things, gets items and enemies, opens the map, the
status, the pause and whatever is in them, dies in one game out of four, and is somewhere else on the floor every ten seconds. Each game
has another hero, another quality and another size of the picture.

The other tests count steps, so the camera is at the same few places in all of them, and what goes wrong between these places stays unseen.
Here time is real, and the program is held again and again for a moment, as on a device that has something else to do. Some games are played
on a phone that turns, or lose their OpenGL context. If nothing is heard of the program for a while, gdb says where it is. Build it first
(scene.py --build). BUILD/soak/FLOOR-SEED has the log, the commands and what the staging object was told."""
import argparse
import ctypes
import os
import random
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from zipfile import ZipFile

from gamefile import GameFile
from scene import ROOT, options

SCREENS = ('320x240', '480x320', '640x480', '400x240', '240x320')
UP, DOWN, LEFT, RIGHT = 12, 13, 14, 15
WAYS = ((UP,), (DOWN,), (LEFT,), (RIGHT,), (UP, LEFT), (UP, RIGHT), (DOWN, LEFT), (DOWN, RIGHT))
FIGHTS, PAGES = (0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 4, 5, 6, 7), (3, 8, 9)  # sword, action, item, L, R, ZL and ZR, then map, status and pause
NEED_THE_BUILDER = re.compile('MovingSpikeBlock|Guru_Bar|Soldier|RollingSpike')  # they fail without numbers that the game's floor builder gives them
FIRST, SILENT = 260, 30  # the first step with a random button, and the seconds after which a program without a word hangs


def names_of(data):
    """The names of all kinds of things in the original game, which is in the file game.droid or inside of zeldadoi.port."""
    if (data / 'game.droid').exists():
        return [entry['name'] for entry in GameFile(data / 'game.droid').objects()]
    with ZipFile(data / 'zeldadoi.port') as package, tempfile.TemporaryDirectory() as folder:
        return [entry['name'] for entry in GameFile(package.extract('assets/game.droid', folder)).objects()]


def buttons(dice, steps):
    found, at, page = [], FIRST, FIRST + dice.randint(0, 900)
    while at < steps:
        if at > page:  # opens one, presses anything in it, and closes it unless that has led somewhere else
            found.append((at, dice.choice(PAGES), at + 4))
            presses = [dice.choice((UP, DOWN, DOWN, LEFT, RIGHT, 0, 1, 1, 2, 4, 5)) for _ in range(dice.randint(0, 9))] + [0] * 5
            found += [(at + 20 + 12 * i, button, at + 23 + 12 * i) for i, button in enumerate(presses)]
            at += 30 + 12 * len(presses)
            page = at + dice.randint(300, 1500)
        length = dice.choice((dice.randint(6, 40), dice.randint(40, 150)))
        found += [(at, button, at + length) for button in dice.choice(WAYS)]
        for _ in range(dice.randint(0, 3)):
            down = at + dice.randint(0, length)
            found.append((down, dice.choice(FIGHTS), down + dice.choice((2, 3, 4, 12, 40))))
        at += length + dice.randint(1, 12)
    return ','.join(f'{down}:{button}:{up}' for down, button, up in sorted(found))


def commands(dice, floor, steps, items, enemies, is_safe):
    lines = [(17, 'safe' if is_safe else 'state')] + [(at, 'here') for at in range(60, steps, 60)]  # its sign of life
    for at in range(2, steps, 3600):  # who has left the adventure, or died in it, begins another one, and the others get a new floor
        lines += [(at, f'play {dice.randint(0, 8)}')] + ([(at + 14, f'{"free " if at > 2 else ""}floor {floor}'), (at + 240, f'free floor {floor}')] if floor else [])
    # `free` leaves out what comes while a page is open or a door takes him along. On the last floor a gate is closed.
    if floor != 13:
        lines += [(at, 'free leave') for at in range(FIRST + dice.randint(0, 90), steps, dice.randint(90, 160))]
    for at in range(FIRST + 60, steps, 500):
        lines += [(at + dice.randint(0, 500), f'free {what}') for what in (
            f'give {dice.choice(items)} 0 {dice.choice((1, 1, 5, 20))}', f'give {dice.choice(items)}', f'use {dice.choice(items)}', f'use {dice.choice(items)}',
            f'spawn {dice.choice(enemies)} {dice.randint(-70, 70)} {dice.randint(-60, 60)}', *([f'room {dice.randint(0, 31)}'] if dice.random() < 0.3 else []))]
    return '\n'.join(f'{step} {command}' for step, command in sorted(lines, key=lambda line: line[0])) + '\n'


def let_gdb_in():
    """In the program before it starts: every process of the same user may look into it, not only its ancestors."""
    ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1), 0, 0, 0)  # PR_SET_PTRACER, PR_SET_PTRACER_ANY


def run(given, call, log, clock):
    """Runs the program until it ends, but holds it again and again for a moment. Gives its exit code and what went wrong."""
    wrong, size, heard = [], 0, time.monotonic()
    lets = let_gdb_in if sys.platform == 'linux' else None
    with log.open('ab') as text, subprocess.Popen(['nice', *call], stdin=subprocess.DEVNULL, stdout=text, stderr=text, preexec_fn=lets) as process:
        while process.poll() is None:
            time.sleep(clock.uniform(0.01, 0.2))
            if clock.random() < 0.5:
                process.send_signal(signal.SIGSTOP)
                time.sleep(clock.choice((0.005, 0.02, 0.03, 0.05, 0.08, 0.3)) * clock.uniform(0.5, 1.5))
                process.send_signal(signal.SIGCONT)
            now, before = time.monotonic(), size
            size = log.stat().st_size
            heard = now if size > before else heard
            if now - heard > SILENT:
                told = subprocess.run(['gdb', '-batch', '-p', str(process.pid), '-ex', 'bt'], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                      text=True, errors='replace').stdout.splitlines() if shutil.which('gdb') else []
                wrong += [f'nothing heard for {SILENT} s, it is in', *([line[:200] for line in told if line.startswith('#')][:12] or ['? (gdb could not tell)'])]
            if wrong or given.stop.is_set():
                process.kill()
                break
    return process.returncode, wrong


def play(given, game, items, enemies):
    """Plays one game. Gives what it was, what went wrong, and how often each script error came."""
    floor, seed = game
    dice = random.Random(floor * 1000 + seed)
    folder = given.build / 'soak' / f'{floor}-{seed}'
    shutil.rmtree(folder, ignore_errors=True)
    (folder / 'saves').mkdir(parents=True)
    steps, quality, screen = round(given.minutes * 3600), given.quality or dice.choice((1, 1, 2, 3, 4)), dice.choice(SCREENS)
    some = lambda: ','.join(map(str, sorted(dice.sample(range(FIRST, max(steps, FIRST + 9)), 4))))
    device = dice.choice(([], [], ['--lose', some()], ['--touch', '1', '--turn', some()], ['--touch', '1', '--lose', some()]))
    (folder / 'saves/options.ini').write_text(options(quality, dice.choice((0, 5, 10))))
    log, clock = folder / 'log.txt', random.Random()  # not the dice of the game: every time the pictures come at other moments
    began, played, starts, wrong = time.monotonic(), 0, 0, []
    while played < steps - FIRST and not wrong and not given.stop.is_set():  # "Quit to desktop" ends the program, and the player comes back
        (folder / 'saves/nova-stage.txt').write_text(commands(dice, floor, steps - played, items, enemies, seed % 4 != 0))
        call = [str(given.program), '--additions', str(given.build / 'stage/beyond.pack'), '--saves', str(folder / 'saves'), '--hidden', '--every-picture',
                '--seed', str(seed + starts), '--screen', screen, *device, '--steps', str(steps - played), '--input', buttons(dice, steps - played), str(given.data)]
        with (folder / 'commands.txt').open('a') as text:
            text.write(' '.join(call) + '\n')
        shutil.copy(folder / 'saves/nova-stage.txt', folder / f'stage-{starts}.txt')
        before = log.stat().st_size if log.exists() else 0
        code, wrong = run(given, call, log, clock)
        lines = log.read_bytes()[before:].decode(errors='replace').splitlines()
        alive = [int(line.split()[1]) for line in lines if line.startswith('[stage] ')]
        if code and not wrong and not given.stop.is_set():
            wrong = [f'it ended with {code} after step {alive[-1] if alive else 0}', *(line[:200] for line in lines[-8:])]
        elif not alive:
            wrong = wrong or ['it did not get to the first step']
        played, starts = played + (alive[-1] if alive else 0), starts + 1
    errors = Counter(line[:200] for line in log.read_text(errors='replace').splitlines() if line.startswith('error in '))
    how = ' '.join([f'quality {quality}', screen, *device])
    return f'floor {floor}, seed {seed}, {how}: {played} steps, {starts} starts, {time.monotonic() - began:.0f} s', wrong, errors


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--floors', default=','.join(map(str, range(14))))
    parser.add_argument('--seeds', default='1')
    parser.add_argument('--minutes', type=float, default=2)
    parser.add_argument('--quality', type=int, default=0, help='1 smallest to 4 best, otherwise another one in every game')
    parser.add_argument('--jobs', type=int, default=max(2, (os.cpu_count() or 4) // 2), help='games at once')
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    given = parser.parse_args()
    if not given.data:
        parser.error('--data or BEYOND_ORIGINAL has to name the folder with the original game')
    given.build = given.build.resolve()
    given.program = (given.program or given.build / 'beyond').resolve()
    given.stop = threading.Event()
    names = names_of(Path(given.data))
    items = [name for name in names if name.startswith('oItem_')]
    enemies = [name for name in names if name.startswith('oEnemy_') and not NEED_THE_BUILDER.search(name)]
    games = [(floor, seed) for seed in map(int, given.seeds.split(',')) for floor in map(int, given.floors.split(','))]
    bad, errors = 0, Counter()
    with ThreadPoolExecutor(given.jobs) as pool:
        try:
            for title, wrong, its_errors in pool.map(lambda game: play(given, game, items, enemies), games):
                bad += bool(wrong)
                errors += its_errors
                print('\n     '.join([title, *wrong]), flush=True)
        except KeyboardInterrupt:
            given.stop.set()
            raise
    for error, count in errors.most_common(20):
        print(f'{count:6} x {error}')
    print(f'{len(games)} games, {bad} wrong')
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
