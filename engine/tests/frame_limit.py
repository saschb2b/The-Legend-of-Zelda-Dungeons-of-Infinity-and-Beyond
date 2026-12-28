#!/usr/bin/env python3
"""No more pictures a second than the player wants, and motion that stays even: frame_limit.py PROGRAM PACK ORIGINAL [--display 165] [--limits 0,120,90,60,30]

The game plays by the clock, in front of a display that is not there (--display), with each limit after the other as options.ini has it. Link walks around in a
room of the HD-2D view. The game says at its end how many pictures there were in a second and how far they were from an even distance. While it plays, the time
of the processor and, where the system tells it, of the graphics chip is counted: that is what a limit is for. One line for each limit, and code 1 if there was
another number of pictures, uneven motion, or a game that did not keep its speed. PACK has to have the staging commands: `tools/scene.py --build` makes one in
its folder `stage`. Nothing else should keep the computer busy.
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

FIRST, LAST = 300, 960     # steps: from the first one on it is counted, and with the last one the game ends
WALK = ','.join(f'{at}:{15 if at // 60 % 2 else 14}:{at + 60}' for at in range(FIRST - 60, LAST, 60))  # to the right and to the left
UNEVEN = 0.0012            # seconds that a picture may stay too long or too short, in the middle


def spent(game):
    """Seconds of the processor and of the graphics chip that this program has had. None for a chip that does not tell"""
    fields = Path(f'/proc/{game.pid}/stat').read_text().rsplit(')', 1)[1].split()
    chip = {}
    for file in Path(f'/proc/{game.pid}/fdinfo').iterdir():
        try:
            text = file.read_text()
        except OSError:
            continue
        if client := re.search(r'drm-client-id:\s*(\d+)', text):
            chip[client[1]] = sum(int(engine) for engine in re.findall(r'drm-engine-(?!capacity)[\w-]+:\s*(\d+) ns', text)) / 1e9
    return (int(fields[11]) + int(fields[12])) / os.sysconf('SC_CLK_TCK'), sum(chip.values()) if chip else None


def play(given, folder, limit):
    folder.mkdir()
    (folder / 'nova-stage.txt').write_text(f'1 day 12 25\n2 play 0\n16 floor 1\n199 safe\n206 bare\n{FIRST} here\n{LAST - 20} here\n{LAST} quit\n')
    (folder / 'options.ini').write_text(options(given.quality, 0) + f'SmoothMotion="1"\r\nFrameLimit="{limit}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--time', '--seed', '6', '--screen', given.screen, '--display', str(given.display),
            '--input', WALK, given.original]
    said, times = folder / 'said.txt', []
    with said.open('w') as out, subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=out, stderr=out, env=dict(os.environ, DO_NOT_TRACK='1')) as game:
        for step in (FIRST, LAST - 20):
            while f'[stage] {step} ' not in said.read_text(errors='replace'):
                if game.poll() is not None:
                    sys.exit(f'The game ended with {game.returncode}: {said.read_text(errors="replace")[-600:]}')
                time.sleep(0.01)
            times.append((time.monotonic(), *spent(game)))
        code = game.wait(timeout=60)
    text = said.read_text(errors='replace')
    if code or not (told := re.search(r'The pretended display: ([\d.]+) new pictures a second and ([\d.]+) shown again.*? They stay ([\d.]+) ms too', text)):
        sys.exit(f'The game ended with {code} and did not tell enough: {text[-600:]}')
    (begin, busy, drawn), (end, busy_then, drawn_then) = times
    took = end - begin
    return {'new': float(told[1]), 'again': float(told[2]), 'uneven': float(told[3]) / 1000, 'speed': (LAST - 20 - FIRST) / took, 'processor': (busy_then - busy) / took,
            'chip': None if drawn is None else (drawn_then - drawn) / took, 'says': [line for line in text.splitlines() if 'at most' in line or 'smooth motion:' in line]}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('--display', type=int, default=165)
    parser.add_argument('--limits', default='0,120,90,60,30')
    parser.add_argument('--quality', type=int, default=3)
    parser.add_argument('--screen', default='1280x960')
    given = parser.parse_args()
    fill_memory()
    wrong = 0
    with tempfile.TemporaryDirectory() as folder:
        for limit in map(int, given.limits.split(',')):
            seen = play(given, Path(folder) / str(limit), limit)
            wanted = min(limit or given.display, given.display)
            problems = [text for text, is_wrong in (('another number of pictures', abs(seen['new'] - wanted) > 0.03 * wanted), ('uneven', seen['uneven'] > UNEVEN),
                                                    ('another speed', abs(seen['speed'] - 60) > 0.6)) if is_wrong]
            wrong += bool(problems)
            chip = 'unknown' if seen['chip'] is None else f'{seen["chip"] * 100:.0f} %'
            print(f'{given.display} Hz, limit {limit or "none"}: {seen["new"]:.1f} new pictures a second, {seen["again"]:.1f} shown again, {seen["uneven"] * 1000:.2f} ms uneven, '
                  f'{seen["speed"]:.1f} steps a second. Processor {seen["processor"] * 100:.0f} %, chip {chip}. {", ".join(problems) or "right"}', flush=True)
            for line in seen['says'][:4] if problems else []:
                print('   ', line)
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
