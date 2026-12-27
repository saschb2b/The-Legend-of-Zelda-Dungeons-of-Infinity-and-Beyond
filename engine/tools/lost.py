#!/usr/bin/env python3
"""Does everything come back after the OpenGL context was lost? Phones and browsers take it away, mostly while the game lies in the background.

lost.py [PLACE …] [--quality 0,1,2,3,4]   plays each place twice, once with --lose (docs/SYSTEM.md), and compares the pictures after the loss

It has to say `same` everywhere: no colour is more than 3 of 255 apart. That much is rounding, because what stays on a canvas for several pictures
is drawn anew with the camera somewhere else. Behind a page it may be 8, because the still picture there is one of a later moment. In the two best
qualities the first picture has no walls in water and in polished floors yet, because they are taken from the picture before it. Then it says so.
Pictures and logs lie in BUILD/scenes/lost_PLACE_QUALITY and …_again. A place is one of those below, or FLOOR:ROOM."""
import argparse
import subprocess
import sys
from pathlib import Path

from scene import fill_memory

ROOT = Path(__file__).resolve().parents[2]
NEW_GAME = '700:9:704,790:1:794,880:1:884'
# The steps of the loss, those to look at, and options for scene.py
PLACES = {
    'title': ('640', '640,641,700', ['--raw']),
    'menu': ('760', '760,761,800', ['--raw', '--input', '700:9:704']),
    'flight': ('930', '930,931,960,1100', ['--raw', '--input', NEW_GAME]),
    'storm': ('300', '300,301,360', ['--at', '0']),
    'room': ('270,271', '270,271,330', ['--at', '1:4']),  # again before all of it is back
    'door': ('275', '275,276,300,360', ['--at', '1:4', '--do', '250 leave 10']),
    'floor': ('276', '276,300,360,420', ['--at', '9:3', '--do', '260 floor 10']),
    'village': ('270', '270,271,330', ['--at', '6:0']),
    'talk': ('300', '300,301,340', ['--at', '6:0', '--do', '240 beside oNPC 0 16', '--do', '242 face up', '--input', '270:1:274']),
    'arcade': ('270', '270,271,330', ['--at', '6:7']),
    'round': ('420', '420,421,480', ['--at', '6:7', '--do', '215 give Rupee 0 9', '--do', '240 beside oArcade_Zerberk 0 6', '--do', '242 face up',
                                     '--input', '290:0:294,320:9:324']),
    'lava': ('270', '270,271,330', ['--at', '10:0']),
    'bag': ('320', '320,321,350,420', ['--at', '3:4', '--input', '270:9:274,360:9:364']),
    'map': ('320', '320,321,350,420', ['--at', '3:4', '--input', '270:3:274,360:3:364']),
    'pause': ('320', '320,321,350,420', ['--at', '3:4', '--input', '270:8:274,360:8:364']),
}
PAGES = ('bag', 'map', 'pause')
WALLS = 0.3  # so much is missing without them, of 255 and on average


def play(name, options, more):
    call = [sys.executable, '-B', str(ROOT / 'engine/tools/scene.py'), name, *options, '--', *more]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if done.returncode:
        sys.exit(f'{name}:\n{done.stdout}')
    folder = ROOT / 'build/scenes' / name
    return folder, [line for line in (folder / 'log.txt').read_text().splitlines() if not line.startswith('Input:')]


def difference(one, other, allowed):
    """On average, and in words. Nothing if no colour is further apart than that"""
    from PIL import Image, ImageChops, ImageStat
    apart = ImageChops.difference(*[Image.open(path).convert('RGB') for path in (one, other)])
    most = max(high for _, high in apart.getextrema())
    if most <= allowed:
        return 0, ''
    many = sum(apart.convert('L').histogram()[4:])
    mean = sum(ImageStat.Stat(apart).mean) / 3
    return mean, f'mean {mean:.2f}, most {most}, {many} pixels in {apart.getbbox()}'


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('places', nargs='*', default=list(PLACES))
    parser.add_argument('--quality', default='0,1,2,3,4')
    parser.add_argument('--size', default='640x480')
    parser.add_argument('--more', default='', help='options for the program')
    parser.add_argument('--program', default=str(ROOT / 'build/beyond'))
    given = parser.parse_args()
    wrong = 0
    for place in given.places:
        steps, shots, options = PLACES.get(place) or ('270', '270,271,330', ['--at', place])
        allowed = 8 if place in PAGES else 3
        for quality in given.quality.split(','):
            name = f'lost_{place.replace(":", "-")}_{quality}'
            options_here = [*options, '--shots', shots, '--quality', quality, '--size', given.size, '--program', given.program]
            before, log = play(name, options_here, given.more.split())
            after, log_after = play(name + '_again', options_here, [*given.more.split(), '--lose', steps])
            new = [line for line in log_after if line not in log and 'There is a new OpenGL context' not in line]
            found, first = [], []
            for shot in shots.split(','):
                mean, apart = difference(before / f'shot_{shot}.png', after / f'shot_{shot}.png', allowed)
                if apart:
                    (first if quality in '34' and shot in steps.split(',') and mean <= WALLS else found).append(f'{shot}: {apart}')
            wrong += bool(found or new)
            told = '; '.join(found) or 'same' + (f', but no walls in the floor yet ({"; ".join(first)})' if first else '')
            print(f'{place} in quality {quality}: {told}' + ''.join(f'\n    {line[:200]}' for line in new[:5]), flush=True)
    print(f'{wrong} wrong')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
