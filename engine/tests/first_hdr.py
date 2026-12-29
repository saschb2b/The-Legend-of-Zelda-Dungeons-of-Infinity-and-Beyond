#!/usr/bin/env python3
"""HDR switched on for the first time, by the clock: with a driver that has never seen the shaders for it, and once more when it knows them.

first_hdr.py PROGRAM GAME PACK [WxH]    `beyond`, zeldadoi.port and the pack of tools/additions.py that fits the program. No window appears. Two minutes.

The program begins with an OpenGL ES and takes an ordinary OpenGL when the player wants HDR, as on Windows (BEYOND_OPENGL=hdr, app/new_context.cpp). While all of it is
made again the window has to answer: after five seconds without an answer Windows says that a program does not respond.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

FIRST = 900  # The step at which the menu is opened. The driver may still be making shaders for the title before that.
UP, DOWN, CONFIRM, START, RIGHT_SHOULDER = 12, 13, 1, 9, 5
# To `Options > Display > HDR`. It is the third row from below, and how many are above it depends on the display.
WAY = [START, DOWN, DOWN, DOWN, CONFIRM, RIGHT_SHOULDER, UP, UP, UP, CONFIRM]
SILENT, KNOWN = 5000, 3000  # milliseconds at most without an answer, and until the first picture when the driver knows the shaders
SAID = re.compile(r'There is a new OpenGL context, (.*)\. The first picture in it came after (\d+) ms, and until then the window answered at least every (\d+) ms')
mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


def play(program, pack, folder, size, name):
    """Gives how long the first picture in the new context took and how long the window did not answer, in milliseconds."""
    presses = [(FIRST + 14 * number + (60 if number > 3 else 0), button) for number, button in enumerate(WAY)]
    end = presses[-1][0] + 500
    (folder / 'savedata').mkdir(exist_ok=True)
    (folder / 'savedata/options.ini').write_text('[Display]\nHD2D="1"\nHDR="0"\n')
    settings = dict(os.environ, BEYOND_OPENGL='hdr', DO_NOT_TRACK='1', HOME=str(folder), XDG_CACHE_HOME=str(folder / 'cache'), XDG_DATA_HOME=str(folder / 'share'))
    subprocess.run([str(program), '--data', str(folder), '--additions', str(pack), '--hidden', '--mute', '--hdr', '260:410', '--screen', size, '--close', str(end),
                    '--input', ','.join(f'{step}:{button}:{step + 4}' for step, button in presses)],
                   env=settings, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT, timeout=300, check=False)
    said = (folder / 'log.txt').read_text(errors='replace')
    found = SAID.search(said)
    check(found, f'{name}: HDR was never switched on. Is it still the third row from below? It said:\n{said}')
    if not found:
        return 0, 0
    print(f'{name}: {found[0]}', flush=True)
    check(re.search('^Graphics: .*OpenGL ES', said, re.M) and 'OpenGL ES' not in found[1], f'{name}: it does not go from an OpenGL ES to an ordinary one')
    check(re.search('now drawn in quality .*, for HDR', said), f'{name}: HDR is not on after that')
    check('nobody can see that HDR is on its way' not in said, f'{name}: the light that waits is missing')
    check('cannot be used' not in said, f'{name}: something could not be made again')
    return int(found[2]), int(found[3])


def main():
    fill_memory()
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__.strip())
    program, game, pack = (Path(word).resolve() for word in sys.argv[1:4])
    size = sys.argv[4] if len(sys.argv) > 4 else '1280x720'
    with tempfile.TemporaryDirectory() as place:
        folder = Path(place)
        (folder / 'zeldadoi.port').symlink_to(game)
        new, silent = play(program, pack, folder, size, 'new to the driver')
        check(silent <= SILENT, f'the window did not answer for {silent} ms')
        known, _ = play(program, pack, folder, size, 'known to the driver')
        check(known <= KNOWN, f'with shaders that the driver knows it took {known} ms')
        if new < 2 * known:
            print('This driver needs no longer for new shaders, so the first run says little')
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
