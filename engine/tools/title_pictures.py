#!/usr/bin/env python3
"""Takes the pictures of the title's place that are needed outside of the game, with the program of build/ (tools/scene.py --build).

  engine/tools/title_pictures.py setup             game/setup/scene.png and title.png, for the page while the original is loading, and
                                                   engine/app/scene_fires.h, which says where the torches burn in the first of them
  engine/tools/title_pictures.py wide FOLDER       the place in 2560 x 1440, with our logo and without it, for the home page and stores
  engine/tools/title_pictures.py cover             platforms/handheld/cover.jpg, which handhelds show in their list of games

They are what the best quality of the view shows, see tools/stage/scripts/NovaStill.gml. After the place has changed they have to be taken again.
"""
import math
import random
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]

# The camera of the title, as in NovaStill.gml. The words are members of global.NovaStill.
PLACE = {'x': 908, 'y': 2212, 'z': 330, 'tilt': 75.17, 'lens': 1.69}
# The one of scene.png is nearly that, but it sees a little more, so that the hero stands above the text of the page. The rain is drawn by that.
CAMERA = {'x': 905, 'y': 2212, 'z': 322, 'tilt': 74.6, 'lens': 1.73, 'storm': 0}
# A list of games shows cover.jpg hardly larger than a stamp. So the name is larger there than on the title, and the camera looks up a little more: the
# sky is behind the name, where no window of the castle is lit, and the wall with its fires below it.
COVER = {'tilt': 81, 'lens': 1.9, 'name_x': 0.5, 'name_y': 0.25, 'name_wide': 0.35, 'name_high': 0.21}
# Where the two flames beside the cracked place in the castle's wall are, in the room of the game (view/torches.cpp)
FIRES = ((911, 585, 47), (961, 585, 47))
# Each of them rises and ducks for itself, and a picture stays as it is. So it is taken in that one of these steps in which the smaller one is largest.
STEPS = range(720, 961, 12)


def still(name, page, size, **camera):
    """The place as the camera sees it. The words are members of global.NovaStill."""
    # On an ordinary day: in winter the hero has another cap
    commands = ['1 day 5 10'] + [f'690 set global NovaStill.{key} {value}' for key, value in camera.items()] + [f'690 page NovaStill_{page}']
    call = [sys.executable, str(ROOT / 'engine/tools/scene.py'), name, '--raw', '--shots', ','.join(map(str, STEPS)), '--size', size, '--quality', '4']
    subprocess.run(call + [word for command in commands for word in ('--do', command)], check=True, stdout=subprocess.DEVNULL)
    most, best = -1, None
    for step in STEPS:
        shot = ROOT / f'build/scenes/{name}/shot_{step}.png'
        picture = Image.open(shot).convert('RGB')
        shot.unlink()
        smaller = min(flame(picture, fire, PLACE | camera) for fire in FIRES)
        if smaller > most:
            most, best = smaller, picture
    return best


def flame(picture, fire, camera):
    """How many pixels of a flame such a picture shows there."""
    x, y, z = fire
    corners = [seen(corner, camera, picture.width / picture.height) for corner in ((x - 14, y, z + 34), (x + 14, y, z - 8))]
    red, green, _ = picture.crop([round(part * size) for corner in corners for part, size in zip(corner, picture.size)]).split()
    return ImageChops.darker(red.point(lambda part: 255 * (part > 235)), green.point(lambda part: 255 * (part > 170))).histogram()[255]


def seen(place, camera, form):
    """Where such a picture shows a place of the room, in parts of its width and height (TiltedCamera). `form` is its width by its height."""
    away, high = 792, 300 * camera['lens']  # as in NovaVista_Look
    south, up = math.sin(math.radians(camera['tilt'])), math.cos(math.radians(camera['tilt']))
    # From the point in the middle of the picture
    x, y, z = place[0] - camera['x'], place[1] - camera['y'] + away * south, place[2] - camera['z'] + away * up
    size = away / (away - y * south - z * up)
    return 0.5 + size * x / (high * form), 0.5 + size * (y * up - z * south) / high


def our_logo(wide):
    logo = Image.open(ROOT / 'game/pictures/sNovaLogo.png')
    # Weighted with its opacity, so its edges get no dark or bright lines
    return logo.convert('RGBa').resize((wide, round(wide * logo.height / logo.width)), Image.LANCZOS).convert('RGBA')


def in_steps(picture):
    """Colours in steps of four, which nobody sees and which take half of the room."""
    return picture.point(lambda part: part & 252)


def with_palette(picture):
    """256 colours are half as much to read as all of them, which counts at the start. Most of the picture is the forest in the night, so the
    light at the wall and the one around the hero are shown to the choice of the colours many times, and a little noise hides the steps between them."""
    width, height = picture.size
    lights = [picture.crop(tuple(round(part * size) for part, size in zip(box, picture.size * 2))) for box in ((0.44, 0.30, 0.54, 0.38), (0.40, 0.72, 0.53, 1.0))]
    rows = 4
    shown = Image.new('RGB', (width, height + rows * sum(light.height for light in lights)))
    shown.paste(picture, (0, 0))
    top = height
    for light in lights * rows:
        for left in range(0, width, light.width):
            shown.paste(light, (left, top))
        top += light.height
    dice, most = random.Random(5), 2
    noise = Image.frombytes('L', picture.size, bytes(dice.randrange(0, 2 * most + 1) for _ in range(width * height)))
    noisy = ImageChops.subtract(ImageChops.add(picture, Image.merge('RGB', (noise,) * 3)), Image.new('RGB', picture.size, (most,) * 3))
    return noisy.quantize(palette=shown.quantize(256, Image.MEDIANCUT, kmeans=20), dither=Image.NONE)


def setup():
    """The page covers every window with scene.png and has its middle there."""
    folder, fires = ROOT / 'game/setup', ROOT / 'engine/app/scene_fires.h'
    width, height = 1440, 654
    whole = still('setup_scene', 'Place', f'{width * 4 // 3}x{height * 4 // 3}', **CAMERA)
    with_palette(whole.resize((width, height), Image.LANCZOS)).save(folder / 'scene.png', optimize=True)
    places = ', '.join('{%.4ff, %.4ff}' % seen(fire, CAMERA, width / height) for fire in FIRES)
    fires.write_text(f'''// Where torches burn in game/setup/scene.png, in parts of its width and height. Written by tools/title_pictures.py together with it.
#pragma once

namespace beyond {{

constexpr float kSceneFires[][2] = {{{places}}};

}}  // namespace beyond
''')
    small = our_logo(1200)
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


def on_a_list():
    """640 x 480 in at most 100,000 bytes, which is what PortMaster takes."""
    picture, logo = still('cover', 'Place', '2560x1920', **COVER).resize((640, 480), Image.LANCZOS), our_logo(446)
    picture.paste(logo, ((picture.width - logo.width) // 2, 20), logo)
    path = ROOT / 'platforms/handheld/cover.jpg'
    for quality in range(95, 0, -1):
        picture.save(path, quality=quality, optimize=True)
        if path.stat().st_size <= 100_000:
            return [path]


if __name__ == '__main__':
    if sys.argv[1:] == ['setup']:
        made = setup()
    elif sys.argv[1:] == ['cover']:
        made = on_a_list()
    elif len(sys.argv) == 3 and sys.argv[1] == 'wide':
        made = wide(Path(sys.argv[2]))
    else:
        sys.exit(__doc__)
    for picture in made:
        print(picture, Image.open(picture).size, picture.stat().st_size, 'bytes')
