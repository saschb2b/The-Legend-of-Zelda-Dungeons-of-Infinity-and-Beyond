#!/usr/bin/env python3
"""Lets the game play itself for a long time on a clock that is never even, and looks for what hangs, crashes or fails.

  engine/tools/soak.py                                        a game of two minutes on every floor, some of them at once
  engine/tools/soak.py --floors 1,6 --seeds 1,2,3 --minutes 10
  engine/tools/soak.py --floors 1 --seeds 3 --minutes 2       one of them again, with the same buttons
  engine/tools/soak.py --quality 1,3 --screens 1280x720,1080x2400,1024x1024    in windows of other shapes

Link walks through whole rooms and through doors, fights, uses, lifts, throws and drops things, gets items and enemies, opens the map,
the status, the pause and whatever is in them, dies in one game out of four, and is somewhere else on the floor every ten seconds. Each game
has another hero, another quality and another size of the picture, and in some of them no lantern hangs at his belt. The day is another one, too: one in
May, one with snow, Christmas, the last minute of the year and the first morning of the next (NovaSeasons.gml). One game of three has the camera behind Link.

The other tests count steps, so the camera is at the same few places in all of them, and what goes wrong between these places stays unseen.
Here time is real, and the program is held again and again for a moment, as on a device that has something else to do. Some games are played
on a phone that turns, or lose their OpenGL context. On most of these phones there is no controller: fingers press the buttons on the glass, and
now and then they touch or stroke anything else, two at once as well. If nothing is heard of the program for a while, or if it takes too much memory, gdb says
where it is. Build it first
(scene.py --build). BUILD/soak/FLOOR-SEED has the log, the commands and what the staging object was told."""
import argparse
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
from scene import LETS_GDB_IN, ROOT, fill_memory, last_words, memory_of, options, where

SCREENS = ('320x240', '480x320', '640x480', '400x240', '240x320', '480x480')
UP, DOWN, LEFT, RIGHT = 12, 13, 14, 15
WAYS = ((UP,), (DOWN,), (LEFT,), (RIGHT,), (UP, LEFT), (UP, RIGHT), (DOWN, LEFT), (DOWN, RIGHT))
FIGHTS, PAGES = (0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 4, 5, 6, 7), (3, 8, 9)  # sword, action, item, L, R, ZL and ZR, then map, status and pause
NEED_THE_BUILDER = re.compile('MovingSpikeBlock|Guru_Bar|Soldier|RollingSpike')  # they fail without numbers that the game's floor builder gives them
LIFTS = ('oPot', 'oPot', 'oPot', 'oBush', 'oBomb')
DAYS = ('5-10', '12-28', '12-25', '12-31-23-59.7', '1-1-0-9.7')  # month, day, hour and minute. On the last two something changes a moment later
ON_GLASS = {0: 'B', 1: 'A', 2: 'X', 3: 'Y', 4: 'L', 5: 'R', 8: 'SELECT', 9: 'START', UP: 'up', DOWN: 'down', LEFT: 'left', RIGHT: 'right'}
FIRST = 260  # the first step with a random button


def names_of(data):
    """The names of all kinds of things in the original game, which is in the file game.droid or inside of zeldadoi.port."""
    if (data / 'game.droid').exists():
        return [entry['name'] for entry in GameFile(data / 'game.droid').objects()]
    with ZipFile(data / 'zeldadoi.port') as package, tempfile.TemporaryDirectory() as folder:
        return [entry['name'] for entry in GameFile(package.extract('assets/game.droid', folder)).objects()]


def grips(dice, steps):
    """When something stands before him and he lifts it. Whatever comes after that, a door, a blow or a page, finds it in his hands."""
    return range(FIRST + dice.randint(60, 200), steps, dice.randint(170, 290))


def buttons(dice, steps, lifts):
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
    for lift in lifts:  # He stands still for it.
        found = [(down, button, min(up, lift - 1) if down < lift else up) for down, button, up in found if not lift - 1 <= down < lift + 8] + [(lift + 3, 1, lift + 7)]
    return ','.join(f'{down}:{button}:{up}' for down, button, up in sorted(found))


def sticks(dice, steps):
    """Both sticks, for the eye behind him: he walks every way there and looks around, and with ZL held he does not turn from an enemy."""
    found, at = [], FIRST
    while at < steps:
        found.append(f'{at}:{dice.randrange(4)}:{dice.choice((-1, -0.6, 0.3, 1))}:{at + dice.choice((5, 30, 90, 200))}')
        at += dice.choice((3, 15, 40, 120))
    return ','.join(found)


def glass(dice, screen):
    """The display of a phone: how fine it is, and in some games what a notch covers at two of its edges."""
    least = min(map(int, screen.split('x')))
    notch = least // 12
    return f'{max(1, least / 400):.2f}' + dice.choice(('', '', f':{notch}:0:{notch}:0', f':0:{notch}:0:{notch}'))


def fingers(dice, steps, presses, screen, turns):
    """The same presses on the buttons of the glass, and a hand that touches, holds or strokes whatever is there."""
    found = [f'{down}:{ON_GLASS[int(button)]}:{up}' for down, button, up in (press.split(':') for press in presses.split(',')) if int(button) in ON_GLASS]
    wide, high = map(int, screen.split('x'))
    if turns:  # no finger lies beside the display after that
        wide = high = min(wide, high)
    at = FIRST
    while at < steps:
        finger = [at, dice.randrange(wide), dice.randrange(high), at + dice.choice((1, 2, 4, 12, 40))]
        found.append(':'.join(map(str, finger + dice.choice(([], [dice.randrange(wide), dice.randrange(high)])))))
        at += dice.choice((1, 8, 30, 90, 200, 400))
    return ','.join(found)


def commands(dice, floor, steps, items, enemies, is_safe, lifts, day):
    lines = [(1, f'day {day.replace("-", " ")}'), (17, 'safe' if is_safe else 'state')] + [(at, 'here') for at in range(60, steps, 60)]  # its sign of life
    for at in range(2, steps, 3600):  # who has left the adventure, or died in it, begins another one, and the others get a new floor
        lines += [(at, f'play {dice.randint(0, 8)}')] + ([(at + 14, f'{"free " if at > 2 else ""}floor {floor}'), (at + 240, f'free floor {floor}')] if floor else [])
    # `free` leaves out what comes while a page is open or a door takes him along. On the last floor a gate is closed.
    if floor != 13:
        doors = range(FIRST + dice.randint(0, 90), steps, dice.randint(90, 160))
        lines += [(at, f'free leave{" 0 blocked" if dice.random() < 0.1 else ""}') for at in doors]  # something solid stands in some of these doorways
    for at in lifts:
        lines += [(at, f'free spawn {dice.choice(LIFTS)} 0 -18'), (at + 1, 'free face up')]
    for at in range(FIRST + 60, steps, 500):
        lines += [(at + dice.randint(0, 500), f'free {what}') for what in (
            f'give {dice.choice(items)} 0 {dice.choice((1, 1, 5, 20))}', f'give {dice.choice(items)}', f'use {dice.choice(items)}', f'use {dice.choice(items)}',
            f'spawn {dice.choice(enemies)} {dice.randint(-70, 70)} {dice.randint(-60, 60)}', *([f'room {dice.randint(0, 31)}'] if dice.random() < 0.3 else []))]
    return '\n'.join(f'{step} {command}' for step, command in sorted(lines, key=lambda line: line[0])) + '\n'


def run(given, call, log, clock, ends):
    """Runs the program until it ends or its time is up, but holds it again and again for a moment. Gives its exit code and what went wrong."""
    wrong, size, heard = [], 0, time.monotonic()
    with log.open('ab') as text, subprocess.Popen(['nice', *call], stdin=subprocess.DEVNULL, stdout=text, stderr=text, **LETS_GDB_IN) as process:
        while process.poll() is None:
            time.sleep(clock.uniform(0.01, 0.2))
            if clock.random() < 0.5:
                process.send_signal(signal.SIGSTOP)
                time.sleep(clock.choice((0.005, 0.02, 0.03, 0.05, 0.08, 0.3)) * clock.uniform(0.5, 1.5))
                process.send_signal(signal.SIGCONT)
            now, before = time.monotonic(), size
            size = log.stat().st_size
            heard = now if size > before else heard
            if now - heard > given.patience:
                wrong += [f'nothing heard for {given.patience} s, it is in', *where(process)]
            taken = memory_of(process)
            if taken > given.most:  # before the whole computer suffers from it
                process.send_signal(signal.SIGSTOP)
                wrong += [f'it took {taken} MB, it is in', *where(process)]
            if wrong or given.stop.is_set() or now > ends:
                process.kill()
                break
    return process.returncode, wrong


def script_errors(lines):
    """What scripts failed at, each with the lines after it that say where. The program tells every one of them only once."""
    found, is_open = [], False
    for line in lines:
        if line.startswith('error in '):
            found.append([line[:200]])
        elif is_open and line.startswith('    in '):
            found[-1].append(line[:200])
        is_open = line.startswith(('error in ', '    in ') if is_open else 'error in ')
    return found


def play(given, game, items, enemies):
    """Plays one game. Gives what it was, what went wrong, and the script errors."""
    floor, seed = game
    dice = random.Random(floor * 1000 + seed)
    folder = given.build / 'soak' / f'{floor}-{seed}'
    shutil.rmtree(folder, ignore_errors=True)
    (folder / 'saves').mkdir(parents=True)
    steps = round(given.minutes * 3600)
    by_turns = lambda some, usual: some.split(',')[(floor + seed) % len(some.split(','))] if some else dice.choice(usual)
    quality, screen = int(by_turns(given.quality, '11234')), by_turns(given.screens, SCREENS)
    day = by_turns(given.days or ','.join(DAYS), DAYS)
    some = lambda: ','.join(map(str, sorted(dice.sample(range(FIRST, max(steps, FIRST + 9)), 4))))
    pulled = lambda: ','.join(f'{step}:{dice.choice(given.screens.split(",") if given.screens else SCREENS)}' for step in some().split(','))
    device = dice.choice(([], ['--lose', some()], ['--pull', pulled()], ['--turn', some()], ['--lose', some()], ['--pull', pulled()]))
    device = device if dice.random() < 0.5 and '--turn' not in device else ['--touch', glass(dice, screen), *device]
    has_controller = '--touch' not in device or dice.random() < 0.2  # it takes the buttons off the glass
    lantern = dice.choice(('', '', '', '[Preferences]\r\nLantern="0"\r\n'))
    behind = 'Camera="1"\r\n' if given.behind or (floor + seed) % 3 == 0 else ''  # it follows [Display]
    (folder / 'saves/options.ini').write_text(options(quality, dice.choice((0, 5, 10))) + behind + lantern)
    log, clock = folder / 'log.txt', random.Random()  # not the dice of the game: every time the pictures come at other moments
    began, played, starts, wrong = time.monotonic(), 0, 0, []
    ends = began + given.longest * 60
    while played < steps - FIRST and not wrong and not given.stop.is_set() and time.monotonic() < ends:  # "Quit to desktop" ends the program, and the player comes back
        lifts = grips(dice, steps - played)
        (folder / 'saves/nova-stage.txt').write_text(commands(dice, floor, steps - played, items, enemies, seed % 4 != 0, lifts, day))
        presses = buttons(dice, steps - played, lifts)
        how = ['--input', presses] if has_controller else ['--fingers', fingers(dice, steps - played, presses, screen, '--turn' in device)]
        how += ['--sticks', sticks(dice, steps - played)] if has_controller and behind else []
        call = [str(given.program), '--additions', str(given.build / 'stage/beyond.pack'), '--saves', str(folder / 'saves'), '--hidden', '--every-picture',
                '--seed', str(seed + starts), '--screen', screen, *device, '--steps', str(steps - played), *how, str(given.data)]
        with (folder / 'commands.txt').open('a') as text:
            text.write(' '.join(call) + '\n')
        shutil.copy(folder / 'saves/nova-stage.txt', folder / f'stage-{starts}.txt')
        before = log.stat().st_size if log.exists() else 0
        code, wrong = run(given, call, log, clock, ends)
        is_over = code == -signal.SIGKILL and time.monotonic() > ends  # as far as it came it was right
        lines = log.read_bytes()[before:].decode(errors='replace').splitlines()
        alive = [int(line.split()[1]) for line in lines if line.startswith('[stage] ')]
        if code and not wrong and not given.stop.is_set() and not is_over:
            wrong = [f'it ended with {code} after step {alive[-1] if alive else 0}', *last_words(lines)]
        elif max(alive, default=0) < 2:  # in the first one it hears which day it is
            wrong = wrong or ['it did not get to the first step']
        played, starts = played + (alive[-1] if alive else 0), starts + 1
    # Some of them do no harm that anybody would see. But behind a harmless one he stood outside the walls, so none may stay
    errors = script_errors(log.read_text(errors='replace').splitlines())
    wrong = [*wrong, *(line for error in errors[:4] for line in error[:6])]
    how = ' '.join([f'quality {quality}', screen, f'day {day}', *device, *([] if has_controller else ['fingers']), *(['no lantern'] if lantern else []), *(['behind him'] if behind else [])])
    far = f'{played} steps' if played >= steps - FIRST or wrong or time.monotonic() < ends else f'its time was up after {played} of {steps} steps'
    return f'floor {floor}, seed {seed}, {how}: {far}, {starts} starts, {time.monotonic() - began:.0f} s', wrong, [error[0] for error in errors]


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--floors', default=','.join(map(str, range(14))))
    parser.add_argument('--seeds', default='1')
    parser.add_argument('--minutes', type=float, default=2)
    parser.add_argument('--quality', default='', help='1 smallest to 4 best, or some of them by turns, such as 1,4. Otherwise another one in every game')
    parser.add_argument('--screens', default='', help=f'sizes of the window by turns, such as 2400x1080,1024x1024. Otherwise one of {", ".join(SCREENS)}')
    parser.add_argument('--days', default='', metavar='MONTH-DAY-HOUR-MINUTE', help=f'by turns, such as 12-31-23-59.7,1-1. Otherwise {", ".join(DAYS)}')
    parser.add_argument('--behind', action='store_true', help='all games with the camera behind Link, and not only one of three')
    parser.add_argument('--patience', type=int, default=30, metavar='SECONDS', help='after which a program without a word hangs. One with the sanitizers needs more')
    parser.add_argument('--most', type=int, default=3000, metavar='MB', help='of memory. A game that takes more is ended. One with the sanitizers needs more')
    parser.add_argument('--longest', type=float, default=float('inf'), metavar='MINUTES', help='of real time for each game. Then it ends, and counts as far as it came')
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
                errors.update(its_errors)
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
