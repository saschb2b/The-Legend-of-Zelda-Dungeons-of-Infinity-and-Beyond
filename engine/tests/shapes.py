#!/usr/bin/env python3
"""Does a window of any shape show on its stage all that one of 4:3 shows? What lies around the stage must not take anything away from it (docs/VIEW.md,
Around the game's picture).

shapes.py [SCENE …] [--quality 1] [--sizes 854x480,640x720]   plays each scene in a window of 4:3 and in these, and compares the game's part of both

Sparks are never at the same places in two sizes, so it only counts what is as large as a small figure. It says where that is, in pixels of the stage. Under
the open sky petals and rain are as large, and the soft edge of the picture lies further out in a high window: there it finds more than is wrong. It also
says where the last column or row of a window is black beside one that is not. `veil` asks something else: whether the black that the game lays half
transparent over all of the stage takes as much light away beside it. The status display is left out, because its places follow from the window. The
pictures and logs lie in BUILD/scenes/shapes_SCENE_SIZE. A scene is one of those below, or FLOOR:ROOM."""
import argparse
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageFilter, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
STAGE = (640, 480)
# Pixels, how far the fine lines of such a cell may be from those in the other window, and how many cells side by side are somebody
CELL, OTHER, MANY = 8, 30, 3
LIT = 3  # of 255, in the mean of a column of pixels that is not black
NEAR, UNEVEN = 16, 0.05  # pixels on both sides of an edge of the stage, and how much more of the light a veil may leave on one of them


def round_of(game):
    return ['--at', '6:7', '--do', '215 give Rupee 0 90', '--do', f'240 beside oArcade_{game} 0 6', '--do', '242 face up', '--input', '270:1:274,310:1:314,440:13:470']


# The steps to look at, and options for scene.py. On floor 3 there is a room at 0, 0, where all things lie that have no place of their own.
SCENES = {
    'robots': ('400,460', round_of('Zerberk')),  # Whoever runs around on a machine's screen has his places there, among the other rooms
    'jumps': ('400,460', round_of('Pitfall')),
    'death': ('300,345,400,460', ['--at', '3:4', '--do', '205 clear', '--do', '230 call HealthAdd -30']),
    'dungeon': ('240,300', ['--at', '1:7']),
    'dark': ('262,300', ['--at', '10:7']),
    'hot': ('262,300', ['--at', '1:7', '--do', '210 set global Level.Rooms.7.Heat 1']),  # The game moves a picture that shimmers by one pixel
    'veil': ('300,306', ['--at', '0:0', '--do', '302 set oIntro DarkScreenAlpha 0.5']),  # The black before the first picture in the rain, half of it
}


def play(scene, size, given):
    shots, options = SCENES.get(scene) or ('262,300', ['--at', scene])
    name = f'shapes_{scene.replace(":", "-")}_{size}'
    call = [sys.executable, '-B', str(ROOT / 'engine/tools/scene.py'), name, '--shots', shots, '--size', size, '--quality', given.quality, '--program', given.program,
            '--bare', '--do', '1 day 5 10', *options]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if done.returncode:
        sys.exit(f'{name}:\n{done.stdout}')
    return {path.name: Image.open(path).convert('RGB') for path in sorted((ROOT / 'build/scenes' / name).glob('shot_*.png'))}


def fine(picture):
    """Without what is larger than a figure: soft places may be a little lighter or darker where there is more around them"""
    return ImageChops.subtract(picture, picture.filter(ImageFilter.GaussianBlur(CELL)), 1, 128)


def differences(one, other):
    """The places where somebody is seen in only one of the two"""
    left, top = (other.width - one.width) // 2, (other.height - one.height) // 2
    red, green, blue = ImageChops.difference(fine(one), fine(other.crop((left, top, left + one.width, top + one.height)))).split()
    cells = ImageChops.lighter(ImageChops.lighter(red, green), blue).reduce(CELL)
    rest = {(x, y) for y in range(cells.height) for x in range(cells.width) if cells.getpixel((x, y)) > OTHER}
    found = []
    while rest:
        group = [min(rest)]
        rest.remove(group[0])
        for x, y in group:  # it grows on the way
            near = {(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)} & rest
            rest -= near
            group += near
        if len(group) >= MANY:
            found.append(f'{min(x for x, _ in group) * CELL},{min(y for _, y in group) * CELL}')
    return found


def black_edges(picture):
    """The edges of a window where the last column or row is black beside one that is not"""
    width, height = picture.size
    pairs = {'left': ((0, 0, 1, height), (1, 0, 2, height)), 'right': ((width - 1, 0, width, height), (width - 2, 0, width - 1, height)),
             'top': ((0, 0, width, 1), (0, 1, width, 2)), 'bottom': ((0, height - 1, width, height), (0, height - 2, width, height - 1))}
    light = {edge: [sum(ImageStat.Stat(picture.crop(box)).mean) / 3 for box in pair] for edge, pair in pairs.items()}
    return [edge for edge, (last, beside) in light.items() if beside > LIT and last < beside / 2]


def seams(plain, veiled):
    """The edges of the stage where a veil over all of it leaves another part of the light on one side than on the other"""
    width, height = plain.size
    left, top = (width - STAGE[0]) // 2, (height - STAGE[1]) // 2
    edges = {'left': (left, 0), 'right': (width - left, 0)} if left else {'top': (0, top), 'bottom': (0, height - top)}
    found = []
    for edge, (x, y) in edges.items():
        boxes = ((x - NEAR, 0, x, height), (x, 0, x + NEAR, height)) if x else ((0, y - NEAR, width, y), (0, y, width, y + NEAR))
        one, other = (sum(ImageStat.Stat(veiled.crop(box)).mean) / max(sum(ImageStat.Stat(plain.crop(box)).mean), 1) for box in boxes)
        if abs(one - other) > UNEVEN:
            found.append(f'{edge}, {one:.2f} and {other:.2f} of the light')
    return found


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('scenes', nargs='*', default=list(SCENES))
    parser.add_argument('--quality', default='1')
    parser.add_argument('--sizes', default='854x480,640x720')
    parser.add_argument('--program', default=str(ROOT / 'build/beyond'))
    given = parser.parse_args()
    wrong = 0
    for scene in given.scenes:
        own_size = f'{STAGE[0]}x{STAGE[1]}'
        own = play(scene, own_size, given)
        shown = {own_size: own}
        for size in given.sizes.split(','):
            others = shown[size] = play(scene, size, given)
            if scene == 'veil':
                found = seams(*others.values())
                wrong += bool(found)
                print(f'{scene} in {size}:', f'an edge {"; ".join(found)}' if found else 'as dark beside the stage', flush=True)
                continue
            found = {name: differences(picture, others[name]) for name, picture in own.items()}
            odd = [f'{name} at {" and ".join(places)}' for name, places in found.items() if places]
            wrong += bool(odd) or not found
            print(f'{scene} in {size}:', f'not the same as in 4:3: {"; ".join(odd)}' if odd else 'same', flush=True)
        for size, pictures in shown.items():
            black = [f'{name} {" and ".join(edges)}' for name, edges in ((name, black_edges(picture)) for name, picture in pictures.items()) if edges]
            wrong += bool(black)
            if black:
                print(f'{scene} in {size}: a black edge in {"; ".join(black)}', flush=True)
    print(f'{wrong} wrong')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
