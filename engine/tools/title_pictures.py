#!/usr/bin/env python3
"""Takes the pictures of the title's place that are needed outside of the game, with the program of build/ (tools/scene.py --build).

  engine/tools/title_pictures.py setup             game/setup/scene.png and title.png, for the page while the original is loading
  engine/tools/title_pictures.py wide FOLDER       the place in 2560 x 1440, with our logo and without it, for the home page and stores

They are what the best quality of the view shows, see tools/stage/scripts/NovaStill.gml. After the place has changed they have to be taken again.
The page lets the torches of scene.png burn and keeps the gate in sight, so look up where they are in a new one: kTorches in app/first_page.cpp
and kGate in app/page_layout.cpp.
"""
import random
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]


def still(name, page, size, **camera):
    """The place as the camera sees it. The words are members of global.NovaStill."""
    commands = [f'690 set global NovaStill.{key} {value}' for key, value in camera.items()] + [f'690 page NovaStill_{page}']
    call = [sys.executable, str(ROOT / 'engine/tools/scene.py'), name, '--raw', '--shots', '700', '--size', size, '--quality', '4']
    subprocess.run(call + [word for command in commands for word in ('--do', command)], check=True, stdout=subprocess.DEVNULL)
    return Image.open(ROOT / f'build/scenes/{name}/shot_700.png').convert('RGB')


def in_steps(picture):
    """Colours in steps of four, which nobody sees and which take half of the room."""
    return picture.point(lambda part: part & 252)


def with_palette(picture):
    """256 colours are half as much to read as all of them, which counts at the start. Most of the picture is dark, so the moon and the light at the
    gate are shown to the choice of the colours once more, and a little noise hides the steps between them."""
    width, height = picture.size
    moon = picture.crop((round(width * 0.82), 0, width, round(height * 0.285)))
    gate = picture.crop((round(width * 0.556), round(height * 0.41), width, round(height * 0.94)))
    shown = Image.new('RGB', (width, height + 6 * moon.height + gate.height))
    shown.paste(picture, (0, 0))
    for row in range(6):
        for left in range(0, width, moon.width):
            shown.paste(moon, (left, height + row * moon.height))
    for left in range(0, width, gate.width):
        shown.paste(gate, (left, height + 6 * moon.height))
    dice, most = random.Random(5), 2
    noise = Image.frombytes('L', picture.size, bytes(dice.randrange(0, 2 * most + 1) for _ in range(width * height)))
    noisy = ImageChops.subtract(ImageChops.add(picture, Image.merge('RGB', (noise,) * 3)), Image.new('RGB', picture.size, (most,) * 3))
    return noisy.quantize(palette=shown.quantize(256, Image.MEDIANCUT, kmeans=20), dither=Image.NONE)


def setup():
    """The page covers every window with scene.png, keeps its lower edge and has the gate in sight. On wide windows the title is at the left."""
    folder = ROOT / 'game/setup'
    whole = still('setup_scene', 'Place', '1942x808', x=170, y=50, z=44, tilt=62, height=278, moon=399, storm=0)
    with_palette(whole.resize((1456, 606), Image.LANCZOS)).save(folder / 'scene.png', optimize=True)
    logo = Image.open(ROOT / 'game/pictures/sNovaLogo.png')
    wide = 1200
    # Weighted with its opacity, so its edges get no dark or bright lines
    small = logo.convert('RGBa').resize((wide, round(wide * logo.height / logo.width)), Image.LANCZOS).convert('RGBA')
    cover = small.getchannel('A').point(lambda part: part if part >= 200 else part & 252)
    colours = Image.composite(in_steps(small.convert('RGB')), Image.new('RGB', small.size), cover.point(lambda part: 255 * (part > 0)))
    colours.putalpha(cover)
    colours.save(folder / 'title.png', optimize=True)
    return [folder / 'scene.png', folder / 'title.png']


def wide(folder):
    folder.mkdir(parents=True, exist_ok=True)
    pictures = []
    for name, page in (('title-place', 'Place'), ('title-with-logo', 'Title')):
        pictures.append(folder / f'{name}.png')
        still(name, page, '2560x1440').save(pictures[-1], optimize=True)
    return pictures


if __name__ == '__main__':
    if sys.argv[1:] == ['setup']:
        made = setup()
    elif len(sys.argv) == 3 and sys.argv[1] == 'wide':
        made = wide(Path(sys.argv[2]))
    else:
        sys.exit(__doc__)
    for picture in made:
        print(picture, Image.open(picture).size, picture.stat().st_size, 'bytes')
