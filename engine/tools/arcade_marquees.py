#!/usr/bin/env python3
"""Paints the signs of the author's machines once more, as fine as the HD-2D view needs them: arcade_marquees.py [FOLDER]

Each of his five machines has an ornament over its screen and another one below its buttons, 16 by 4 and 16 by 3 pixels large. By them one knows
which is which, so these are the same ornaments in the same colours and at the same places, only drawn with a pen that is six times as fine:
glass that somebody has painted. All numbers here are his pixels. The sixth is that of the moth in the pub, whose own is 13 by 2 large."""
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw

from arcade_paint import GREEN, PINK, PURPLE, RED, TURQUOISE, colour, mixed

ROOT = Path(__file__).resolve().parents[2]
WIDE, FINE, PEN = 16, 6, 8       # his pixels in a row, ours in each of them, and how much finer than those we draw
SIGN, STRIP = 4, 3
RUST, EMBER, FLAME, CREAM = 'a02409', 'c7440b', 'e06d19', 'f0d0b0'
GOLD, HONEY = 'dd9a19', 'ffbc3a'


class Glass:
    """A pane with paint on it."""

    def __init__(self, high, ramp):
        self.high = high
        self.image = Image.new('RGBA', (WIDE * FINE * PEN, high * FINE * PEN))
        self.pen = ImageDraw.Draw(self.image)
        for row in range(self.image.height):                                        # darker at its edges
            far = abs(2 * (row + 0.5) / self.image.height - 1)
            self.pen.line([(0, row), (self.image.width, row)], fill=colour(mixed(ramp[2], ramp[1], far ** 2)))

    def at(self, points):
        return [(x * FINE * PEN, y * FINE * PEN) for x, y in points]

    def shape(self, own, points):
        self.pen.polygon(self.at(points), fill=colour(own))

    def disc(self, own, x, y, wide, high=None):
        (left, top), (right, foot) = self.at([(x - wide, y - (high or wide)), (x + wide, y + (high or wide))])
        self.pen.ellipse([left, top, right, foot], fill=colour(own))

    def line(self, own, points, thick):
        """With round ends and corners."""
        self.pen.line(self.at(points), fill=colour(own), width=round(thick * FINE * PEN))
        for x, y in points:
            self.disc(own, x, y, thick / 2)

    def lit_line(self, dark, own, light, points, thick):
        """A stroke with a dark edge, and the light on its upper side."""
        self.line(dark, points, thick + 0.36)
        self.line(own, points, thick)
        self.line(light, [(x - 0.06, y - thick * 0.20) for x, y in points], thick * 0.24)

    def sun(self, x, y, size):
        self.disc(RUST, x, y, size + 0.16)
        self.disc(EMBER, x, y, size)
        self.disc(FLAME, x, y, size * 0.80)
        self.disc(CREAM, x, y, size * 0.52)
        self.disc('fff2dc', x - size * 0.12, y - size * 0.14, size * 0.26)

    def flame(self, dark, own, light, x, foot, high, wide):
        """It leans a little, and there is a lighter one in it."""
        def tongue(size, up):
            points = []
            for i in range(25):
                turn = i / 24 * 2 - 1
                bulge = math.cos(turn * math.pi / 2) ** 0.8
                points.append((x + turn * wide * size * (1 - 0.15 * bulge) + 0.25 * bulge * wide, foot - up * high * bulge ** 1.7))
            return points
        self.shape(dark, tongue(1.18, 1.12))
        self.shape(own, tongue(1, 1))
        self.shape(light, tongue(0.55, 0.58))

    def done(self):
        return self.image.resize((WIDE * FINE, self.high * FINE), Image.LANCZOS)


# --- The signs over the screens --------------------------------------------------------------------------------------


def runes(glass):
    """The turquoise one: a red line that nobody can read. It is the same from both sides."""
    dark, own, light = '4a0606', 'b01410', 'ff5a40'
    for side in (1, -1):
        def there(points):
            return [(8 + side * (x - 8), y) for x, y in points]
        glass.lit_line(dark, own, light, there([(2.5, 3.6), (2.5, 0.55), (5.3, 0.55), (6.5, 2.4), (8, 3.45)]), 0.72)
        glass.lit_line(dark, own, light, there([(2.7, 2.35), (4.6, 2.35)]), 0.62)
    glass.shape(dark, [(8, -0.1), (9.1, 0.7), (8, 1.65), (6.9, 0.7)])
    glass.shape(own, [(8, 0.1), (8.8, 0.7), (8, 1.4), (7.2, 0.7)])


def suns(glass):
    """The rose one: a sun, and one that rises on each side of it. Clouds hang above."""
    for x in (4, 12):
        glass.line(RUST, [(x - 1.0, 0.45), (x + 1.0, 0.45)], 0.55)
        glass.line(EMBER, [(x - 0.8, 0.36), (x + 0.6, 0.36)], 0.24)
    for x in (3, 14):
        glass.sun(x, 4.1, 1.95)
    glass.sun(8, 2, 1.75)


def wedges(glass):
    """The red one: two blue heads of spears that point at a blue eye."""
    deep, own, light, edge = '144b64', '1f86bc', '5cbce4', 'e0bca0'
    for side in (1, -1):
        def there(points):
            return [(8 + side * (x - 8), y) for x, y in points]
        glass.shape(edge, there([(-1, -0.6), (2.6, -0.6), (5.2, 2.2), (3.4, 4.6), (-1, 4.6)]))
        glass.shape(deep, there([(-1, -0.6), (1.8, -0.6), (4.4, 2.2), (2.7, 4.6), (-1, 4.6)]))
        glass.shape(own, there([(-1, 0.3), (1.9, 0.3), (3.7, 2.2), (2.5, 3.7), (-1, 3.7)]))
        glass.shape(light, there([(-1, 0.6), (1.7, 0.6), (2.5, 1.4), (-1, 1.2)]))
    glass.disc(deep, 8, 2, 2.05, 1.95)
    glass.disc(own, 8, 2, 1.75, 1.65)
    glass.disc(light, 8, 1.7, 1.35, 1.1)
    glass.disc(edge, 8, 2, 1.0)
    glass.disc('fff0e0', 7.8, 1.8, 0.5)


def flames(glass):
    """The green one: it burns, from below and from above."""
    for row in range(FINE * PEN * 4):
        y = row / FINE / PEN
        much = max(1 - abs(y - 2.1) / 1.35, 0) ** 0.6
        if much > 0:
            glass.pen.line([(0, row), (WIDE * FINE * PEN, row)], fill=colour(mixed(GREEN[2], 'e08a14', much)))
    for x in (0.4, 4.5, 8.5, 12.5, 16.2):
        glass.flame('8a3a08', HONEY, 'ffe48c', x - 0.4, 3.5, 2.3, 1.15)
    for x in (2.6, 6.8, 10.8, 14.6):
        glass.flame('510d0d', 'b8200c', 'f0581c', x, 4.3, 4.2, 1.35)


def letters(glass):
    """The purple one: golden signs of an old script."""
    dark, light = '7a3a06', 'ffe08a'
    for points in ([(2.5, 3.5), (2.5, 1.4), (4.6, 1.4), (5.5, 2.1), (5.5, 3.5)], [(5.6, 2.5), (7.2, 2.5)], [(9.6, 1.4), (7.9, 1.4), (7.4, 2.5), (7.9, 3.5), (9.6, 3.5)],
                   [(13.5, 1.4), (11.6, 1.4), (10.6, 2.45), (11.6, 3.5), (13.5, 3.5)]):
        glass.lit_line(dark, GOLD, light, points, 0.66)


# --- And below the buttons -------------------------------------------------------------------------------------------


def awning(glass):
    for i in range(5):
        x = -0.6 + 4 * i
        for left, dark, own, light in ((x, '0b5954', '2c9e92', '6cd8cc'), (x + 2, '6a0a0a', 'b8261a', 'f06a50')):
            glass.shape(dark, [(left, 0), (left + 2, 0), (left + 2, 2.4), (left + 1, 3.0), (left, 2.4)])
            glass.shape(own, [(left + 0.12, 0), (left + 1.88, 0), (left + 1.88, 2.1), (left + 1, 2.7), (left + 0.12, 2.1)])
            glass.shape(light, [(left + 0.12, 0), (left + 1.88, 0), (left + 1.88, 0.55), (left + 0.12, 0.55)])


def low_suns(glass):
    for x in (3, 13):
        glass.sun(x, 3.2, 1.9)
    glass.sun(8, 0.9, 1.7)


def pennants(glass):
    deep, own, light, edge = '144b64', '1f86bc', '5cbce4', 'e8c8b0'
    for x in (3.4, 12.0):
        glass.shape(edge, [(x - 4.4, 0), (x + 4.4, 0), (x + 1.8, 3.2), (x - 1.8, 3.2)])
        glass.shape(deep, [(x - 3.3, 0), (x + 3.3, 0), (x + 1.2, 2.9), (x - 1.2, 2.9)])
        glass.shape(own, [(x - 2.7, 0.2), (x + 2.7, 0.2), (x + 0.9, 2.5), (x - 0.9, 2.5)])
        glass.shape(light, [(x - 2.4, 0.3), (x - 0.6, 0.3), (x - 0.9, 1.5), (x - 1.5, 1.5)])


def small_flames(glass):
    for x, wide in ((3.2, 1.3), (7.7, 1.9), (13.2, 1.3)):
        for aside, high in ((-0.7, 1.7), (0.7, 1.7), (0, 2.4)):
            glass.flame('510d0d', RUST if aside else 'c83410', FLAME, x + aside * wide, 3.3, high, wide * 0.55)


def rays(glass):
    """Gold runs together in the middle."""
    dark, light = '8a4c08', 'ffe08a'
    glass.shape(dark, [(3.9, -0.1), (12.1, -0.1), (8.9, 3.2), (7.1, 3.2)])
    glass.shape(HONEY, [(4.7, -0.1), (11.3, -0.1), (8.6, 2.9), (7.4, 2.9)])
    glass.shape(light, [(5.6, -0.1), (10.4, -0.1), (8.9, 0.9), (7.1, 0.9)])
    for side in (1, -1):
        for x in (2.7, 0.4):
            points = [(8 + side * (x + a - 8), y) for a, y in ((-0.6, -0.2), (2.6, 3.2))]
            glass.lit_line(dark, GOLD, light, points, 0.8)


LILAC = ['32327a', '4c4cb8', '7068e0', '7870e8', '9292d6', 'a8a8f8']


def squares(glass, is_sign):
    """The lilac one: chequers in the middle, and at both sides a wedge of gold and a white stone. Below the buttons it is upside down."""
    wide, high = 1.1, glass.high / 2
    for i in range(5):
        for row in range(2):
            x, y = 8 + (i - 2.5) * wide, row * high
            is_dark = ((i + row) % 2 == 0) != is_sign
            glass.shape('7a2c0c' if is_dark else 'b86a10', [(x, y), (x + wide, y), (x + wide, y + high), (x, y + high)])
            glass.shape('d85820' if is_dark else 'f8a840', [(x + 0.07, y + 0.07), (x + wide - 0.07, y + 0.07), (x + wide - 0.07, y + high - 0.07), (x + 0.07, y + high - 0.07)])
            glass.shape('f08048' if is_dark else 'ffd078', [(x + 0.07, y + 0.07), (x + wide - 0.07, y + 0.07), (x + wide - 0.19, y + 0.34), (x + 0.19, y + 0.34)])
    for side in (1, -1):
        def there(points):
            """From its broad side on, in parts of the height"""
            return [(8 + side * (x - 8), glass.high * (1 - y if is_sign else y)) for x, y in points]
        glass.shape('7a4c0c', there([(2.35, 0), (4.6, 0), (4.6, 0.96), (3.9, 0.96)]))
        glass.shape('f8a840', there([(2.65, 0.04), (4.42, 0.04), (4.42, 0.86), (3.97, 0.86)]))
        glass.shape('ffd890', there([(3.3, 0.12), (4.1, 0.12), (4.1, 0.6), (3.9, 0.6)]))
        x, y = there([(1.75, 0.70)])[0]
        glass.disc('32327a', x, y, 0.64)
        glass.disc('f8f8f8', x, y, 0.48)


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    # In the order of sArcadeFront
    looks = ((TURQUOISE, runes, awning), (PINK, suns, low_suns), (RED, wedges, pennants), (GREEN, flames, small_flames), (PURPLE, letters, rays),
             (LILAC, lambda glass: squares(glass, True), lambda glass: squares(glass, False)))
    for name, high, which in (('sNovaArcade_Marquee', SIGN, 1), ('sNovaArcade_Strip', STRIP, 2)):
        row = Image.new('RGBA', (WIDE * FINE * len(looks), high * FINE))
        for i, look in enumerate(looks):
            glass = Glass(high, look[0])
            look[which](glass)
            row.paste(glass.done(), (i * WIDE * FINE, 0))
        row.save(folder / f'{name}.png', optimize=True)


if __name__ == '__main__':
    main()
