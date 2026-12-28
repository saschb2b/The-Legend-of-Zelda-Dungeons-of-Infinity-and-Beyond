#!/usr/bin/env python3
"""A window of a few pixels neither ends the game nor fills the memory: smallest_windows.py PROGRAM PACK ORIGINAL [PLACE …] [--quality 1,3] [--behind] [--most 1500]

While somebody pulls a window it may be a single pixel wide for a moment, and a system that lays windows side by side makes long and narrow ones that stay.
In each of PLACES the window takes every size of SIZES in turn, and is large again after each, without buttons on the glass and with them. No script and no
drawing may fail, and the program may never take more than so many MB. A game that does is ended at once, because the whole computer suffers from it, and
that is why there is only one at a time. OpenGL draws with the processor here, so pictures and meshes count as well. That needs Linux. Whether anything can
be read in such a window nobody asks. PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import every_picture, fill_memory, last_words, memory_of, options  # noqa: E402

SIZES = '1x1 2x3 3x1200 1600x1 200x1400 1400x200'.split()
LARGE = '640x480'
FLOOR = ['2 play 0', '16 floor 1']
# What the stage is told, the buttons with their steps (GameMaker's numbers), and the step in which somebody begins to pull
PLACES = {
    'title': ([], '', 320),
    'menu': (['2 menu'], '', 240),
    'village': (['2 play 0'], '', 240),
    'floor': (FLOOR, '', 240),
    'pages': ([*FLOOR, '200 set global NovaStatusOpen 1'], '230:8:234,300:9:304,340:3:344,370:8:374', 240),  # the map, the pause menu and the bag, beside the status
}
EACH, EVERY = 12, 6  # steps in one size, and after how many steps the game draws: two pictures of each are enough, and the processor is slow at them


def play(given, folder, place, quality, touch):
    """The most memory that it took, and what is wrong, or nothing"""
    lines, keys, first = PLACES[place]
    sizes = [size for small in SIZES for size in (small, LARGE)]
    steps = first + EACH * len(sizes) + 40
    folder.mkdir(parents=True)
    (folder / 'nova-stage.txt').write_text('\n'.join([*lines, f'{steps - 10} here']) + '\n')
    (folder / 'options.ini').write_text(options(quality, 0) + ('Camera="1"\r\n' if given.behind else ''))
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', *every_picture(given.program), '--every', str(EVERY),
            '--seed', '6', '--screen', LARGE, '--steps', str(steps), '--pull', ','.join(f'{first + EACH * i}:{size}' for i, size in enumerate(sizes)), *(['--touch', '2'] if touch else []),
            *(['--input', keys] if keys else []), given.original]
    with (folder / 'log.txt').open('wb') as log:
        process = subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=log, stderr=log, env=dict(os.environ, LIBGL_ALWAYS_SOFTWARE='1'))
    most = 0
    try:
        while process.poll() is None and most <= given.most:
            time.sleep(0.01)
            most = max(most, memory_of(process))
    finally:
        process.kill()
    told = (folder / 'log.txt').read_text(errors='replace')
    if most > given.most:
        return most, f'takes more than {given.most} MB'
    if process.wait():
        return most, f'ended with {process.returncode}:\n' + '\n'.join(last_words(told.splitlines(), 8))
    return most, '' if f'[stage] {steps - 10} ' in told else 'the stage was not reached any more'


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('places', nargs='*', default=[], help=' '.join(PLACES))
    parser.add_argument('--quality', default='1,3', help='of the HD-2D view, 0 is the flat one')
    parser.add_argument('--behind', action='store_true', help='from behind the player, whose picture is as wide as the window')
    parser.add_argument('--most', type=int, default=1500, help='MB. A program with the sanitizers needs several times as much')
    parser.add_argument('--keep', help='a folder that is not there yet, for what the games were told and what they said')
    given = parser.parse_args()
    fill_memory()
    wrong = 0
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(given.keep or temporary).resolve()
        for place in given.places or PLACES:
            for quality in given.quality.split(','):
                for touch in (False, True):
                    most, fault = play(given, folder / f'{place}-{quality}{"-glass" if touch else ""}', place, int(quality), touch)
                    wrong += bool(fault)
                    print(f'{place}, quality {quality}, {"buttons on the glass" if touch else "no buttons"}: {most} MB, {fault or "right"}', flush=True)
    print(f'{wrong} wrong')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
