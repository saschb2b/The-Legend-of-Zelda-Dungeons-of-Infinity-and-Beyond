#!/usr/bin/env python3
"""Paints the pictures of the place that the title shows: its ground, the walls and roofs of its castle, its sky, and the hero's lamp.

  engine/tools/place_pictures.py [GAME_FOLDER]

They are our own drawings in colours that the game's tiles have, and as fine as the leaves around them: three pixels for one of the
game, across and down. What the hero carries has pixels of the game. What lies where is written down in engine/view/place_parts.h, which
this makes, too. It takes a minute or two. Whoever wants to draw something by hand can change the pictures instead.
"""
import sys
from pathlib import Path

from PIL import Image

from painting import Sheet, byte, colours
from place_castle import AGAIN, CURB, paint_castle
from place_ground import NORTH, WEST, paint_ground
from place_sky import paint_sky

HERE = Path(__file__).resolve().parents[1]
FINE = 3

# A letter for each pixel, a blank one for nothing
LANTERN = ('...kkk...',
           '..k...k..',
           '...kkk...',
           '..kwiik..',
           '.kwiiiik.',
           'kkkkkkkkk',
           '.koycyok.',
           '.kyccyok.',
           '.kyccyok.',
           '.koycyok.',
           '.krooork.',
           'kkkkkkkkk',
           '.kwiiiik.',
           '..kkkkk..')
LANTERN_COLOURS = dict(zip('kiwyocr', colours('292829', '636163', '9c9a9c', 'ffd639', 'f8a828', 'fbff86', 'd8571f')))


def paint_lantern():
    image = Image.new('RGBA', (len(LANTERN[0]), len(LANTERN)), (0, 0, 0, 0))
    for row, line in enumerate(LANTERN):
        for column, letter in enumerate(line):
            if letter != '.':
                image.putpixel((column, row), tuple(byte(value) for value in LANTERN_COLOURS[letter]) + (255,))
    return image


def write_parts(path, sheets):
    lines = ['// Where the pictures of the title\'s place have what, in pixels of the game (made by tools/place_pictures.py).', '#pragma once', '',
             '#include "draw/graphics.h"', '', 'namespace beyond::place_parts {', '']
    for name, sheet in sheets:
        lines.append(f'constexpr int k{name}Width = {sheet.width}, k{name}Height = {sheet.height}, k{name}Fine = {sheet.fine};  // so many pixels are one of the game')
        for part, (x, y, width, height) in sheet.parts.items():
            lines.append(f'constexpr Area k{part}{{{x}, {y}, {width}, {height}}};')
        lines.append('')
    lines += [f'constexpr int kWest = {WEST}, kNorth = {NORTH};  // the corner of the path\'s picture in the place',
              f'constexpr int kSlatesAgain = {AGAIN};          // after so many pixels the slates begin anew',
              f'constexpr int kCurbCell = {CURB};              // from one stone of the bank to the next', '',
              '}  // namespace beyond::place_parts', '']
    path.write_text('\n'.join(lines), encoding='utf-8')


def main():
    pictures = (Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / 'game') / 'pictures'
    place = Sheet(704, 304, FINE)
    paint_ground(place)
    paint_castle(place)
    place.spread()
    sky = Sheet(512, 512, FINE)
    paint_sky(sky)
    place.image.save(pictures / 'sNovaPlace.png', optimize=True)
    sky.image.save(pictures / 'sNovaPlace_Sky.png', optimize=True)
    paint_lantern().save(pictures / 'sNovaLantern.png', optimize=True)
    write_parts(HERE / 'view/place_parts.h', [('Place', place), ('Sky', sky)])


if __name__ == '__main__':
    main()
