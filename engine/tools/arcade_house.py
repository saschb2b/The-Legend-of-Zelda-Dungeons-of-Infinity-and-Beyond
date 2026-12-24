#!/usr/bin/env python3
"""Paints what is light at the arcade and no machine: arcade_house.py [FOLDER]

Outside the tubes on the front of the house and what they throw on its door, so that one sees from the village what is behind that. Inside what one
sees of the village through the door, the last sun that falls in, and what the line along the walls throws on the floor. Pools of light are grey
and have no alpha: they only make brighter what lies there, in the colour that the game draws them in (NovaArcade_DrawGlows)."""
import math
import sys
from pathlib import Path

from PIL import Image

from arcade_paint import AMBER, CYAN, GLASS, LIME, MAGENTA, SCARLET, WHITE, Picture, colour, mixed

ROOT = Path(__file__).resolve().parents[2]


def grey(much):
    return f'{round(255 * min(max(much, 0), 1)):02x}' * 3


def smooth(low, high, at):
    part = min(max((at - low) / (high - low), 0), 1)
    return part * part * (3 - 2 * part)


def pool(folder):
    """The light that a machine throws before its feet."""
    wide, high = 48, 32
    picture = Picture(wide, high)
    for row in range(high):
        for column in range(wide):
            far = math.hypot((column + 0.5) * 2 / wide - 1, (row + 0.5) * 2 / high - 1)
            part = max(0.0, 1 - far)
            picture.dot(column, row, grey(part * part * (3 - 2 * part)))
    picture.save(folder, 'sNovaArcade_Pool')


def evening(folder):
    """The last sun through the open door: as wide as that at its foot, and wider and softer the further it reaches."""
    wide, high = 88, 116
    picture = Picture(wide, high)
    for row in range(high):
        far = (high - row - 0.5) / high
        half, soft = 8 + 24 * far, 1.5 + 12 * far
        for column in range(wide):
            across = abs(column + 0.5 - wide / 2)
            picture.dot(column, row, grey(0.95 * (1 - smooth(half - soft * 0.4, half + soft, across)) * (1 - far) ** 0.9))
    picture.save(folder, 'sNovaArcade_Evening')


def way(folder):
    """What one sees through the open door from inside: the way before the house in the last sun, with its stones."""
    picture = Picture(16, 14)
    for row in range(14):
        for column in range(16):
            stone = 2 <= column < 14 and row % 7 > 0 and not (column in (2, 13) and row % 7 in (1, 6))
            text = mixed('6a4630', 'e8b070', 0.25 + 0.6 * row / 13) if stone else mixed('3a2420', 'a06a48', row / 13)
            picture.dot(column, row, mixed(text, 'fff0d0', 0.25) if stone and row % 7 == 1 else text)
    picture.save(folder, 'sNovaArcade_Way')


# The front of the house as the author has built it, from 40 pixels west of its middle and from 94 below the upper end of the room
FRONT_WIDE, FRONT_HIGH = 80, 60
DOOR = [(27.5, 59), (27.5, 43.5), (28.9, 41.4), (31, 40.5), (49, 40.5), (51.1, 41.4), (52.5, 43.5), (52.5, 59)]
FEATHERS = [(11, 25.5, 31.5), (15, 25.5, 31.5), (18, 27.5, 32)]  # row, and from where to where. The other wing is a mirror of it


def away(x, y, points):
    best = 1e9
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        wide, down = bx - ax, by - ay
        part = min(max(((x - ax) * wide + (y - ay) * down) / (wide * wide + down * down), 0), 1)
        best = min(best, math.hypot(ax + wide * part - x, ay + down * part - y))
    return best


def front(folder):
    """Glass tubes along the wings of the author's sign and around the door, and a game on the sign's own screen."""
    wide, high = FRONT_WIDE, FRONT_HIGH
    picture = Picture(wide, high, 4)
    for step in range(4):
        picture.frame = step
        tubes = [(MAGENTA, DOOR[:4] + [(39, 40.5)], 1.0), (CYAN, [(41, 40.5)] + DOOR[4:], 1.0)]
        for i, (row, left, right) in enumerate(FEATHERS):
            lit = (1.0, 0.62, 0.42, 0.62)[(step - i) % 4]
            tubes.append((MAGENTA, [(left, row + 0.5), (right, row + 0.5)], lit))
            tubes.append((CYAN, [(wide - right, row + 0.5), (wide - left, row + 0.5)], lit))
        for y in range(high):
            for x in range(wide):
                near = [(lit * math.exp(-max(away(x + 0.5, y + 0.5, line) - 0.5, 0) / 1.7), own) for own, line, lit in tubes]
                much, own = max(near)
                if much > 0.08:
                    picture.dot(x, y, own, round(150 * much))
        for own, line, lit in tubes:
            for y in range(high):
                for x in range(wide):
                    if away(x + 0.5, y + 0.5, line) < 0.62:
                        picture.dot(x, y, mixed(mixed(GLASS, own, 0.35 + 0.65 * lit), WHITE, 0.55 * lit))
        # The screen, on which a ball flies between two bats, and the buttons below it
        picture.box(35, 10, 8, 5, '0f5a68')
        picture.box(35, 10, 8, 1, '1c8c96')
        picture.box(35, 11 + step % 2, 1, 2, WHITE)
        picture.box(42, 12 - step % 2, 1, 2, WHITE)
        picture.dot((37, 39, 40, 38)[step], (11, 12, 13, 12)[step], AMBER)
        for i, (x, y, own) in enumerate(((41, 17, SCARLET), (44, 17, LIME), (41, 19, AMBER), (44, 19, CYAN))):
            picture.dot(x, y, mixed(own, WHITE, 0.5) if i == step else own)
    picture.save(folder, 'sNovaArcade_Front')


def porch(folder):
    """What those around the door throw on it and on its posts."""
    wide, high = 28, 22
    picture = Picture(wide, high)
    for row in range(high):
        for column in range(wide):
            side = abs(column + 0.5 - wide / 2) / (wide / 2)
            own = MAGENTA if column < wide / 2 else CYAN
            picture.dot(column, row, own, round(120 * side ** 1.6 + 40 * max(0, 1 - row / 6)))
    picture.save(folder, 'sNovaArcade_Porch')


def lines(folder):
    """What the tubes along the foot of the walls (arcade_neon.py) throw on the floor: magenta at the door, turquoise at the far end. The first
    picture lies at the left and the right, the second one below, where the door has a gap."""
    long, deep = 432, 12
    strength = (0.24, 0.34, 0.46, 0.54, 0.54, 0.46, 0.34, 0.24, 0.16, 0.10, 0.06, 0.03)
    side, end = Image.new('RGBA', (deep, long)), Image.new('RGBA', (long, deep))
    for along in range(long):
        door = abs(along - (long - 1) / 2) / (long / 2)
        for picture, part in ((side, 0.75 * (1 - along / long) + 0.25), (end, 0.25 * door)):
            own = mixed(MAGENTA, CYAN, part)
            for k in range(deep):
                at = (k, along) if picture is side else (along, deep - 1 - k)
                if picture is side or abs(along - (long - 1) / 2) > 26:
                    picture.putpixel(at, colour(own)[:3] + (round(255 * strength[k]),))
    side.save(folder / 'sNovaArcade_Line_Side.png')
    end.save(folder / 'sNovaArcade_Line_End.png')


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    for paint in (pool, evening, way, front, porch, lines):
        paint(folder)


if __name__ == '__main__':
    main()
