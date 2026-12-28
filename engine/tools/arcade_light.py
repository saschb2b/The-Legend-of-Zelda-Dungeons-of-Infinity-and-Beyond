#!/usr/bin/env python3
"""Paints all light in the arcade's hall that stands still: arcade_light.py [FOLDER [SCRIPT]]

It is one picture for the whole room, a pixel of it for four of the room. The game lays it over the floor and over the walls and multiplies what
lies there with it (NovaArcade_DrawStillLight). So the light of thirty machines and signs costs no more than that of one, in every quality.

Where things stand is read from game/scripts/NovaArcadeHall.gml, and from NovaArcadeFair.gml beside that: run this again whenever something there has
moved."""
import math
import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ROOM, SCALE = 512, 4                                   # pixels of the room, and how many of them lie under one here
NEAR, FAR = 40, 472                                    # where the walls end and begin
DUSK = (0.44, 0.38, 0.64)                              # the floor where nothing shines,
WALL = (0.34, 0.29, 0.50)                              # and the walls


def rgb(text):
    return tuple(int(text[i:i + 2], 16) / 255 for i in (0, 2, 4))


MAGENTA, CYAN, AMBER, EVENING = rgb('ff3cc0'), rgb('30d8e0'), rgb('ffa848'), rgb('ffa850')
# What a thing throws before its feet: its colours, one for each look, how far, how far before it the middle lies, and how strong
KINDS = {
    'pinball': (('c898ff', 'ffa050', 'a0e8ff', 'c898ff', 'ffa050'), 30, 12, 0.75), 'racer': (('ff5038', '70f050', '4090ff', 'b060ff'), 36, 22, 0.85),
    'rain': (('40d8ff', 'ff80e0', '60a0ff'), 22, 10, 0.60), 'small_table': (('40c0e0',), 26, -4, 0.55), 'table': (('38a8ff',), 54, -8, 0.95),
    'post': (('ff3cc0', '30d8e0'), 40, -2, 0.95), 'Tower': (('ffb868',), 50, 10, 0.80), 'Cucco': (('ffb068',), 46, 0, 0.70),
}
# The signs: what they throw on the wall and on the floor below it, how far and how strong
SIGNS = {
    'Gates': (((-22, MAGENTA), (22, CYAN)), 58, 1.0), 'Cucco': (((0, rgb('ff70b0')),), 46, 0.8), 'Sword': (((-14, rgb('4c90ff')), (18, rgb('8070ff'))), 48, 0.9),
    'Heart': (((0, rgb('ff3890')),), 62, 1.15), 'Rupee': (((0, rgb('70e048')),), 52, 0.75), 'Boomerang': (((0, CYAN),), 60, 0.95), 'Arrow': (((0, AMBER),), 56, 0.95),
}


def smooth(low, high, at):
    part = min(max((at - low) / (high - low), 0), 1)
    return part * part * (3 - 2 * part)


def plan(script):
    text = Path(script).read_text()
    things = [(name, int(look), int(x), int(y)) for name, look, x, y in re.findall(r'\["(\w+)", (\d+), (\d+), (\d+)', text)]
    fair = Path(script).with_name('NovaArcadeFair.gml').read_text()
    things += [(name, 0, int(x), int(y)) for name, x, y in re.findall(r'oNovaFair(\w+), (\d+), (\d+)', fair)]
    # Without the line along the foot of the walls, which tube() has
    signs = [(name, int(x), int(y)) for name, x, y in re.findall(r'sNovaArcade_Neon_(\w+), (\d+), (\d+)', text) if name in SIGNS]
    if len(things) < 30 or len(signs) < 5:
        raise SystemExit(f'{script}: there are too few things in it')
    return things, signs


class Light:
    """A round or long spot: its middle, half its size, its colour and how strong it is there."""

    def __init__(self, x, y, wide, high, own, strong):
        self.x, self.y, self.wide, self.high, self.own, self.strong = x, y, wide, high, own, strong

    def at(self, x, y):
        far = ((x - self.x) / self.wide) ** 2 + ((y - self.y) / self.high) ** 2
        return self.strong * (1 - far) ** 2 if far < 1 else 0


def lights(things, signs):
    floor, wall = [], []
    for name, look, x, y in things:
        if name in KINDS:
            colours, far, before, strong = KINDS[name]
            floor.append(Light(x, y + before, far, far * 0.8, rgb(colours[look]), strong))
    for name, x, y in signs:
        parts, far, strong = SIGNS[name]
        for along, own in parts:
            # On the wall it is brightest around the tubes, on the floor before it wide and soft.
            if y == 16:
                wall.append(Light(x + along, 26, far * 0.72, 24, own, 0.85 * strong))
                floor.append(Light(x + along * 1.6, 96, far * 1.25, 62, own, 0.55 * strong))
            else:
                side = 1 if x == 16 else -1
                wall.append(Light(x + 10 * side, y + along, 24, far * 0.72, own, 0.85 * strong))
                floor.append(Light(x + 34 * side, y + along, 64, far * 1.15, own, 0.80 * strong))
    # The stage: its screen before it, and what its plates throw to all sides
    floor += [Light(256, 396, 92, 66, MAGENTA, 0.75), Light(256, 372, 60, 40, CYAN, 0.35)]
    # The bulbs over the counter are the warmest and the brightest light. Claw and pop glow into their corner
    floor += [Light(380, 432, 104, 66, AMBER, 1.25), Light(380, 420, 60, 30, rgb('ffc880'), 0.45), Light(60, 384, 56, 40, CYAN, 0.75)]
    wall += [Light(380, 480, 90, 26, AMBER, 0.6), Light(52, 480, 60, 26, CYAN, 0.4)]
    return floor, wall


def evening(x, y):
    """The last sun of the village through the open door: as wide as that at its foot, and wider and softer the further it reaches."""
    far = (486 - y) / 92
    if not 0 <= far < 1:
        return 0
    half, soft = 8 + 26 * far, 2 + 20 * far
    return 1.5 * (1 - smooth(half - soft * 0.5, half + soft, abs(x - 256))) * (1 - far) ** 1.4


def tube(along):
    """The colour of the line along the walls: magenta at the door, turquoise at the far end."""
    part = min(max(along, 0), 1)
    return tuple(MAGENTA[k] + (CYAN[k] - MAGENTA[k]) * part for k in range(3))


def paint(script):
    floor, wall = lights(*plan(script))
    wide = ROOM // SCALE
    picture = Image.new('RGB', (wide, wide))
    for row in range(wide):
        for column in range(wide):
            x, y = (column + 0.5) * SCALE, (row + 0.5) * SCALE
            inside = min(x - NEAR, FAR - x, y - NEAR, FAR - y)  # how far from the next wall, less than 0 on it
            if inside >= 0:
                # It is darkest in the corners between floor and wall, but for the line of glass there
                light = [part * (0.72 + 0.28 * smooth(0, 26, inside)) for part in DUSK]
                every = floor
            else:
                light = [part * (0.80 + 0.35 * smooth(0, 24, -inside)) for part in WALL]
                every = wall
            for one in every:
                much = one.at(x, y)
                if much:
                    light = [light[k] + much * one.own[k] for k in range(3)]
            line = math.exp(-abs(inside - 3) / 9) * 0.42
            if y < FAR or abs(x - 256) > 26:
                light = [light[k] + line * tube(1 - (y - NEAR) / (FAR - NEAR))[k] for k in range(3)]
            much = evening(x, y)
            light = [light[k] + much * EVENING[k] for k in range(3)]
            picture.putpixel((column, row), tuple(round(127.5 * min(part, 2)) for part in light))
    return picture


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    script = sys.argv[2] if len(sys.argv) > 2 else ROOT / 'game/scripts/NovaArcadeHall.gml'
    paint(script).save(folder / 'sNovaArcade_Light.png', optimize=True)


if __name__ == '__main__':
    main()
