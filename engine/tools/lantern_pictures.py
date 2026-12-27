#!/usr/bin/env python3
"""Draws the two lanterns at Link's belt: lantern_pictures.py [FOLDER]

They are drawn by hand, in pixels of the game, with the colours of the two items and a dark line around them like the one around him. Each hangs from
its ring in five ways, from two pixels to the left to two to the right: only whole rows move, so nothing is ever turned. Its flame is a picture of
its own, NAME_Light, in four sizes, which the game draws without the light of the room. scripts/NovaLantern.gml says which one is seen."""
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
WIDE, HIGH, RING = 12, 6, 6      # of one picture, and the column in it by which it hangs. Between his belt and the ground there is no room for more
WINDOW = 2                       # the first of the two rows of glass

COLOURS = {
    'K': '282828',                                                              # the line
    'i': '7a3410', 'h': 'c86828', 'g': 'e89820',                                # brass, the dish of the candle
    'v': 'c8c0b0',                                                              # wax
    'd': '3c5ab0', 'e': '6c90f0', 'm': 'b0b8d0', 't': '98a8c8',                 # the blue lantern and its pale glass. In warm light it is as blue as the item
    'b': 'f88810', 'c': 'f8b848', 'y': 'f8e038', 'o': 'f8d880', 'w': 'f8f8f8',  # fire, from its edge to its heart
}

CANDLE = ['.KgK.',
          'KghhK',
          'KiiiK',
          'KiviK',
          'KghhK',
          '.KKK.']
OIL = ['.KmmK.',
       'KddeeK',
       'KmttmK',
       'KmttmK',
       'KddeeK',
       '.KKKK.']

# What is in the glass: turned down where it is light, small, fresh from a gust, and as it burns in the dark. From the front only its outer side is seen, so
# that has some of the light in each of them.
FLAMES = [(CANDLE, [['byb', 'b.b'], ['byb', 'byb'], ['byb', 'cwc'], ['cyc', 'cwc']]),
          (OIL, [['.bb.', 'byyb'], ['.cc.', 'byyb'], ['byyb', 'cwwc'], ['oyyo', 'ywwy']])]

# How far each row goes aside when the lower end hangs one pixel away, and two.
AWAY = [[0] * 6, [0, 0, 1, 1, 1, 1], [0, 1, 1, 2, 2, 2]]
SWINGS = range(-2, 3)


def strip(count):
    return Image.new('RGBA', (WIDE * count, HIGH))


def draw(image, number, rows, left, top, swing):
    """Rows of letters into one picture of a strip."""
    for down, row in enumerate(rows, top):
        aside = AWAY[abs(swing)][down] * (1 if swing > 0 else -1)
        for across, letter in enumerate(row):
            if letter != '.':
                image.putpixel((number * WIDE + left + across + aside, down), (*bytes.fromhex(COLOURS[letter]), 255))


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    sizes = len(FLAMES[0][1])
    bodies, lights = strip(len(FLAMES) * len(SWINGS)), strip(len(FLAMES) * sizes * len(SWINGS))
    for kind, (body, flames) in enumerate(FLAMES):
        left = RING - len(body[0]) // 2
        for number, swing in enumerate(SWINGS):
            draw(bodies, kind * len(SWINGS) + number, body, left, 0, swing)
            for size, flame in enumerate(flames):
                draw(lights, (kind * sizes + size) * len(SWINGS) + number, flame, left + 1, WINDOW, swing)
    bodies.save(folder / 'sNovaLantern.png', optimize=True)
    lights.save(folder / 'sNovaLantern_Light.png', optimize=True)


main()
