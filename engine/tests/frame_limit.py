#!/usr/bin/env python3
"""No more pictures a second than the player wants, and motion that stays even: frame_limit.py PROGRAM PACK ORIGINAL [--display 165] [--limits 0,120,90,60,30]

The game plays by the clock, in front of a display that is not there (--display), with each limit after the other as options.ini has it. Link walks around in a
room of the HD-2D view. The game says at its end how many pictures there were in a second and how far they were from an even distance. While it plays, the time
of the processor and, where the system tells it, of the graphics chip is counted: that is what a limit is for. One line for each limit.

Then a player opens the program with the lowest of them and goes from the first page through the title, the menus and the way into a new adventure: nowhere may
there be more pictures. And somebody chooses one limit after the other in Options > Display. The row has to stay under the cursor, and each one counts at once.

It ends with code 1 if there was another number of pictures, uneven motion, a game that did not keep its speed, or another row. PACK has to have the staging
commands: `tools/scene.py --build` makes one in its folder `stage`. Nothing else should keep the computer busy.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, options  # noqa: E402

FIRST, LAST = 300, 900     # steps: between them it is counted what the machine has to do
WALK = ','.join(f'{at}:{15 if at // 60 % 2 else 14}:{at + 60}' for at in range(FIRST - 60, LAST, 60))  # to the right and to the left
UNEVEN = 0.0012            # seconds that a picture may stay too long or too short, in the middle
A, R, UP, LEFT, RIGHT = 1, 5, 12, 14, 15  # buttons of --input
SHOWN = r'([\d.]+) new pictures a second, (\d+) in the fullest one, and ([\d.]+) shown again. They stay ([\d.]+) ms too long'
STATE, TAKEN = r'^\[state\] \d+ ([^;\n]*)', r'^Step (\d+), at most (\d+) pictures a second'


def spent(game):
    """Seconds of the processor that this program has had, and for each part of the graphics chip how long it was busy, out of how much. Nothing if it does not
    tell (Linux: Documentation/gpu/drm-usage-stats.rst)"""
    fields = Path(f'/proc/{game.pid}/stat').read_text().rsplit(')', 1)[1].split()
    chip = {}
    for file in Path(f'/proc/{game.pid}/fdinfo').iterdir():
        try:
            text = file.read_text()
        except OSError:
            continue
        for part, busy in re.findall(r'^drm-(?:engine|cycles)-(?!capacity)([\w-]+):\s*(\d+)', text, re.M):
            whole = re.search(rf'^drm-total-cycles-{part}:\s*(\d+)', text, re.M)
            chip[re.search(r'drm-client-id:\s*(\d+)', text)[1], part] = int(busy), int(whole[1]) if whole else time.monotonic_ns()
    return (int(fields[11]) + int(fields[12])) / os.sysconf('SC_CLK_TCK'), chip


def play(given, saves, limit, commands, presses, start=None, last=None, look_at=()):
    """One game. Its window is closed before the step `last`, and once more if it asks, or else the program is ended after the last step of `look_at`. Gives
    what it said, and at each of these steps the time and what `spent` says"""
    saves.mkdir(parents=True)
    (saves / 'nova-stage.txt').write_text(commands)
    (saves / 'options.ini').write_text(options(given.quality, 0) + f'SmoothMotion="1"\r\nFrameLimit="{limit}"\r\n')
    call = [given.program, '--additions', given.pack, *(start or ['--saves', str(saves), given.original]), '--hidden', '--time', '--seed', '6',
            '--screen', given.screen, '--display', str(given.display), '--input', presses, *(['--close', f'{last},{last + 80}'] if last else [])]
    said, seen = saves / 'said.txt', []
    with said.open('w') as out, subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=out, stderr=out, env=dict(os.environ, DO_NOT_TRACK='1')) as game:
        for step in look_at:
            while f'[stage] {step} ' not in said.read_text(errors='replace') and game.poll() is None:
                time.sleep(0.01)
            if game.poll() is None:
                seen.append((time.monotonic(), *spent(game)))
        if not last:
            game.terminate()
        code = game.wait(timeout=120)
    text = said.read_text(errors='replace')
    told = re.search(rf'The pretended display: {SHOWN}.* In the last ten seconds {SHOWN}', text)
    if code or not told or len(seen) < len(look_at):
        sys.exit(f'The game ended with {code} and did not tell enough: {text[-600:]}')
    drawn_by = next(iter(re.findall(r'^Graphics: .*$', text, re.M)), 'Nobody knows what draws')
    if drawn_by != given.drawn_by:
        given.drawn_by = drawn_by
        print(drawn_by, flush=True)
    return text, [float(number) for number in told.groups()], seen


def walk(given, folder, limit):
    """What is wrong in a room with this limit"""
    commands = f'1 day 12 25\n2 play 0\n16 floor 1\n199 safe\n206 bare\n{FIRST} here\n{LAST} here\n'
    text, (*_, new, most, again, uneven), seen = play(given, folder, limit, commands, WALK, look_at=(FIRST, LAST))
    (begin, worked, drawn), (end, worked_then, drawn_then) = seen
    wanted, speed = min(limit or given.display, given.display), (LAST - FIRST) / (end - begin)
    wrong = [what for what, is_wrong in (('another number of pictures', not 0.98 * wanted < new < 1.01 * wanted or most > wanted + 1),
                                         ('uneven', uneven > 1000 * UNEVEN), ('another speed', abs(speed - 60) > 0.6)) if is_wrong]
    parts = [(busy - drawn[part][0]) / (whole - drawn[part][1]) for part, (busy, whole) in drawn_then.items() if whole > drawn.get(part, (0, whole))[1]]
    chip = f'{sum(parts) * 100:.0f} %' if parts else 'unknown'
    print(f'{given.display} Hz, limit {limit or "none"}: {new:.1f} new pictures a second, {again:.1f} shown again, {uneven:.2f} ms uneven, '
          f'{speed:.1f} steps a second. Processor {(worked_then - worked) / (end - begin) * 100:.0f} %, chip {chip}. {", ".join(wrong) or "right"}', flush=True)
    for line in [line for line in text.splitlines() if 'at most' in line or 'smooth motion:' in line][:4] if wrong else []:
        print('   ', line)
    return wrong


def open_as_player(given, folder, limit):
    """What is wrong on the way from the first page into a new adventure. A goes on everywhere, and how long the first page takes nobody knows"""
    folder.mkdir()
    (folder / 'zeldadoi.port').symlink_to((Path(given.original) / 'zeldadoi.port').resolve())
    presses = ','.join(f'{at}:{A}:{at + 4}' for at in range(100, 1500, 70))
    start = ['--data', str(folder), '--from', 'http://127.0.0.1:9']
    text, (new, most, again, *_), _ = play(given, folder / 'savedata', limit, '1 state\n1100 state\n', presses, start, 1600)
    taken, states = re.findall(TAKEN, text, re.M), re.findall(STATE, text, re.M)
    wrong = [what for what, is_wrong in ((f'{states} instead of a game', not states or 'playing' not in states[-1]), ('more pictures', most > limit + 1),
                                         (f'the limits {taken}', taken != [('0', str(limit))])) if is_wrong]
    print(f'From the first page into a game with {limit}: {new:.1f} new pictures a second, {most:.0f} in the fullest one, {again:.1f} shown again. '
          f'{", ".join(wrong) or "right"}', flush=True)
    return wrong


def choose(given, folder):
    """What is wrong when somebody goes through all limits in the options, and comes back from the last one to the one before it"""
    limits = [limit for limit in (120, 90, 60, 30) if limit < given.display]
    way = [*[RIGHT] * len(limits), LEFT]
    buttons = [UP, UP, A, R, UP, UP, UP, *way]
    # The program counts its steps from its own beginning, the stage from that of the game: a look comes long after a press, and long before the next one.
    presses = ','.join(f'{60 * at}:{button}:{60 * at + 4}' for at, button in enumerate(buttons, 1))
    looks = [60 * at + 15 for at in range(len(buttons) - len(way), len(buttons) + 1)]
    text, _, _ = play(given, folder, 0, '2 menu\n' + ''.join(f'{at} state\n' for at in looks), presses, last=looks[-1] + 60)
    states, taken = re.findall(STATE, text, re.M), [int(taken) for _, taken in re.findall(TAKEN, text, re.M)]
    row = states[0].rsplit(' at ', 1)[0] if states else ''
    expected = [f'{row} at {place}' for place in (*range(len(limits) + 1), len(limits) - 1)]
    last = [*limits, *(limits[-2:-1] or [0])]
    kept = re.search(r'FrameLimit="(\d+)', (folder / 'options.ini').read_text())
    wrong = [what for what, is_wrong in ((f'the rows {states}', states != expected or 'Display' not in row),
                                         (f'the limits {taken}', taken != [limit for limit in last if limit]),
                                         ('another one is kept', not kept or int(kept[1]) != last[-1])) if is_wrong]
    print(f'{given.display} Hz, one after the other in the options: {taken}, {row}. {", ".join(wrong) or "right"}', flush=True)
    return wrong


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('--display', type=int, default=165)
    parser.add_argument('--limits', default='0,120,90,60,30')
    parser.add_argument('--quality', type=int, default=3)
    parser.add_argument('--screen', default='1280x960')
    given = parser.parse_args()
    given.drawn_by = ''
    fill_memory()
    limits = [int(limit) for limit in given.limits.split(',')]
    with tempfile.TemporaryDirectory() as folder:
        wrong = [walk(given, Path(folder) / str(limit), limit) for limit in limits]
        wrong += [open_as_player(given, Path(folder) / 'player', min(filter(None, limits), default=30)), choose(given, Path(folder) / 'options')]
    return any(wrong)


if __name__ == '__main__':
    sys.exit(main())
