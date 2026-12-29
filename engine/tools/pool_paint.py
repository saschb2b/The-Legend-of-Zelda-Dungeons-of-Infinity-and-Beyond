#!/usr/bin/env python3
"""Paints the pool table of the flat view (game/scripts/NovaPoolLook.gml): pool_paint.py [FOLDER]

It is the author's table from the pub, five times as large and seen from straight above, with the balls, the cue and all that lights up while somebody plays. In the HD-2D view the
table, the balls and the cue have bodies (engine/view/pool_game.cpp)."""
import math
import sys
from pathlib import Path

from arcade_paint import BRASS, LINE, WOOD, Picture, colour, mixed

ROOT = Path(__file__).resolve().parents[2]
LARGE = 5  # pixels for one of the game, as NovaPoolLarge
CLOTH = ['16342a', '1c4032', '234c3b', '2a5945', '316650', '3a745b']
STEEL = ['2e2c38', '4a4854', '68666f', '8a8890', 'aeacb4', 'd4d2d8']
WALNUT = ['261d18', '40332a', '604d3f', '826853', 'a2866c', 'c2a586']  # the wood of his table, in the light of a lamp
RIM, WIDE, LONG = 20, 19 * LARGE, 29 * LARGE  # the wood around the cloth, and the cloth
CUSHION = 5
CORNER, MIDDLE = 13, 9.75  # so far from a corner, and from the middle of the long sides, the cushions end
APRON = 11
COLOURS = [  # the white ball, the golden one, and those of the four places (NovaPartyLook_Colour): from dark to light
    ['8d88a6', 'b9b4cc', 'dcd9e8', 'f2f0f8', 'ffffff'], ['7a4808', 'b07414', 'e0a024', 'ffc84c', 'fff0b0'], ['1c5a1c', '2f8a2a', '4fb83c', '78dc58', 'c4f8a0'],
    ['7a1420', 'b42430', 'e8443c', 'ff7660', 'ffc0a8'], ['16407c', '2464b4', '3a8ce8', '6cb4ff', 'c0e4ff'], ['4c2478', '7440ac', 'a064dc', 'c896ff', 'ecd4ff']]
CREAM = 'fff4dc'


def noise(x, y):
    """A number from 0 to 1 that is always the same for a pixel."""
    value = math.sin(x * 12.9898 + y * 78.233) * 43758.5453
    return value - math.floor(value)


def paint_table():
    picture = Picture(2 * RIM + WIDE, 2 * RIM + LONG + APRON)
    wide, high = picture.wide, 2 * RIM + LONG
    # The front below the frame, and what one sees of two legs
    picture.panel(3, high - 2, wide - 6, APRON + 2, [WALNUT[0], WALNUT[0], WALNUT[1], WALNUT[1], WALNUT[2], WALNUT[3]])
    for x in (7, wide - 21):
        picture.panel(x, high + 1, 14, APRON - 1, WALNUT)
    # The frame: boards that run along each side
    for y in range(high):
        for x in range(wide):
            left, top, right, low = x, y, wide - 1 - x, high - 1 - y
            across = min(top, low) < min(left, right)
            along, deep = (x, min(top, low)) if across else (y, min(left, right))
            grain = noise(along // 7, deep) * 0.6 + noise(along // 23, deep // 2) * 0.4
            shade = WALNUT[3] if grain > 0.42 else WALNUT[2]
            if deep in (1, 2) and (top <= 2 or left <= 2):
                shade = WALNUT[5] if deep == 1 else WALNUT[4]
            elif deep == 13:
                shade = WALNUT[1]
            picture.dot(x, y, shade)
    picture.edge(0, 0, wide, high, LINE)
    # The cloth, with a lamp over its middle, and the cushions around it
    for y in range(RIM - CUSHION, RIM + LONG + CUSHION):
        for x in range(RIM - CUSHION, RIM + WIDE + CUSHION):
            on_x, on_y = x - RIM + 0.5, y - RIM + 0.5
            if 0 <= on_x < WIDE and 0 <= on_y < LONG:
                away = math.hypot((on_x - WIDE / 2) / WIDE, (on_y - LONG / 2) / LONG * 0.92)
                light = 4.35 - 4.6 * away + (((x + 2 * y) % 4) / 4 - 0.4) * 0.8 + (noise(x, y) - 0.5) * 0.35
                if on_x < 3 or on_y < 3:
                    light -= 1.6  # the cushions throw a shadow
                picture.dot(x, y, CLOTH[max(0, min(5, int(light)))])
                continue
            out = max(-on_x, on_x - WIDE, -on_y, on_y - LONG)
            picture.dot(x, y, CLOTH[5] if out < 1.2 else CLOTH[4] if out < 3.4 else CLOTH[2])
    picture.dot(RIM + WIDE // 2, RIM + round(9.6 * LARGE), CREAM)
    picture.dot(RIM + WIDE // 2, RIM + round(20.5 * LARGE), CREAM)
    # Steel around the pockets, as on the author's
    for x, y, of_wide, of_high in ((1, 1, 1, 1), (wide - 23, 1, -1, 1), (1, high - 23, 1, -1), (wide - 23, high - 23, -1, -1)):
        for row in range(22):
            for column in range(22):
                a, b = column if of_wide > 0 else 21 - column, row if of_high > 0 else 21 - row
                if a > 14 and b > 14 or a + b > 33:
                    continue
                shade = STEEL[4] if a + b < 6 else STEEL[3] if (a + 2 * b) % 9 < 7 else STEEL[2]
                if a in (0, 21) or b in (0, 21):
                    shade = STEEL[1]
                picture.dot(x + column, y + row, shade)
        for a, b in ((3, 17), (17, 3)):
            dot = (x + (a if of_wide > 0 else 21 - a), y + (b if of_high > 0 else 21 - b))
            picture.dot(*dot, STEEL[5])
            picture.dot(dot[0] + 1, dot[1] + 1, STEEL[0])
    for x in (1, wide - 15):
        picture.panel(x, RIM + LONG // 2 - 12, 14, 25, STEEL, STEEL[1])
    # The holes, with a ring of brass
    for hole_x, hole_y, size in [(x, y, 8.4) for x in (-2, WIDE + 1) for y in (-2, LONG + 1)] + [(x, LONG / 2 - 0.5, 7.2) for x in (-5, WIDE + 4)]:
        for y in range(-12, 13):
            for x in range(-12, 13):
                far = math.hypot(x, y)
                on = round(RIM + hole_x + x), round(RIM + hole_y + y)
                if far < size - 0.4:
                    deep = (y + x * 0.4) / size
                    picture.dot(*on, '000000' if deep < 0.15 else '0c0a10' if deep < 0.6 else '1c1820')
                elif far < size + 1.3:
                    picture.dot(*on, BRASS[5] if x + y < -8 else BRASS[4] if x + y < 0 else BRASS[2] if x + y < 9 else BRASS[1])
    # Small stones in the short sides
    for part in (0.25, 0.5, 0.75):
        for y in (7, high - 8):
            x = RIM + round(WIDE * part)
            for dx, dy in ((0, -1), (-1, 0), (0, 0), (1, 0), (0, 1)):
                picture.dot(x + dx, y + dy, CREAM if dx + dy <= 0 else mixed(CREAM, WALNUT[2], 0.4))
    return picture


def paint_cloth():
    """What lies over the rack, the ball and the cue of the author's own table in the room as long as somebody plays."""
    picture = Picture(30, 43)
    for y in range(30):
        for x in range(20):
            shade = '203c2d' if y < 2 or x < 1 else '2b503c'
            if y in (4, 5) and 4 < x < 19 or y == 19 and x > 11:
                shade = '305843'
            picture.dot(4 + x, 4 + y, shade)
    return picture


def paint_balls():
    size, middle, half = 11, 5, 5.35
    picture = Picture(size, size, len(COLOURS))
    for frame, ramp in enumerate(COLOURS):
        picture.frame = frame
        for y in range(size):
            for x in range(size):
                dx, dy = (x - middle) / half, (y - middle) / half
                far = dx * dx + dy * dy
                if far > 1:
                    continue
                up = math.sqrt(1 - far)
                light = -0.5 * dx - 0.62 * dy + 0.62 * up
                shade = ramp[0] if light < 0.08 else ramp[1] if light < 0.36 else ramp[2] if light < 0.7 else ramp[3]
                if far > 0.80 and light < 0.5:
                    shade = mixed(ramp[0], LINE, 0.55)
                picture.dot(x, y, shade)
    return picture


def paint_stones():
    """What goes around with a ball: a red dot on the white one, one to four stones on a pale field for whose it is, that field seen from the side, and a star on the golden one."""
    picture = Picture(5, 5, 8)
    field = [' www ', 'wwwww', 'wwwww', 'wwwww', ' www ']
    stones = {1: [(2, 2)], 2: [(2, 1), (2, 3)], 3: [(2, 1), (1, 3), (3, 3)], 4: [(1, 1), (3, 1), (1, 3), (3, 3)]}
    picture.rows(0, 0, ['     ', '  r  ', ' rrr ', '  r  ', '     '], {'r': 'd83844'})
    for count, places in stones.items():
        picture.frame = count
        picture.rows(0, 0, field, {'w': CREAM})
        for x, y in places:
            picture.dot(x, y, '3a2430')
    picture.frame = 5
    picture.rows(0, 0, ['     ', ' www ', ' www ', ' www ', '     '], {'w': mixed(CREAM, '8a7a88', 0.25)})
    picture.frame = 6
    picture.rows(0, 0, ['     ', '     ', '  ww ', '  w  ', '     '], {'w': mixed(CREAM, '8a7a88', 0.5)})
    picture.frame = 7
    picture.rows(0, 0, ['  w  ', '  w  ', 'wwwww', '  w  ', '  w  '], {'w': 'fffbe8'})
    return picture


def paint_round(size, look):
    """`look(far)` answers colour and alpha for how far a pixel is from the middle."""
    picture = Picture(size, size)
    for y in range(size):
        for x in range(size):
            shade = look(math.hypot(x - size // 2, y - size // 2), x - size // 2, y - size // 2)
            if shade:
                picture.dot(x, y, *shade)
    return picture


def paint_cue():
    picture = Picture(150, 5)
    for x in range(150):
        part = x / 150
        thick = 1 if part < 0.4 else 2
        if x < 2:
            ramp = ['2c4a78', '3e6cac', '5c90d4']
        elif x < 5:
            ramp = ['a89c94', 'e8e0d4', 'fffaf0']
        elif part < 0.62:
            ramp = [WOOD[3], 'd8a868', 'f4d49c']
        elif part < 0.645 or 0.95 < part < 0.97:
            ramp = [BRASS[1], BRASS[3], BRASS[5]]
        else:
            ramp = [WOOD[0], WOOD[1] if (x // 3) % 2 else WOOD[2], WOOD[4]]
        for y in range(5):
            dy = y - 2
            if abs(dy) > thick:
                continue
            picture.dot(x, y, ramp[0] if dy == thick else ramp[2] if dy == -thick or dy == 0 and thick == 1 else ramp[1])
    return picture


def paint_dots():
    picture = Picture(3, 3, 7)
    for frame, ramp in enumerate(COLOURS):
        picture.frame = frame
        picture.box(0, 0, 3, 3, ramp[2])
        picture.dot(0, 0, ramp[4])
        picture.dot(1, 0, ramp[3])
        picture.dot(0, 1, ramp[3])
        picture.dot(2, 2, ramp[0])
        for x, y in ((2, 1), (1, 2)):
            picture.dot(x, y, ramp[1])
    picture.frame = 6
    picture.box(1, 1, 2, 2, 'ffffff')
    return picture


def hollow(far, dx, dy):
    if far > 6.4:
        return None
    if far > 5.3:
        return ('ffffff', 255) if dx + dy > 2 else ('9a90a0', 255)
    return ('2c2430', 255) if dx + dy > -5 else ('140e18', 255)


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    pictures = {
        'Table': paint_table(), 'Cloth': paint_cloth(), 'Ball': paint_balls(), 'Stones': paint_stones(), 'Cue': paint_cue(), 'Dot': paint_dots(),
        'Shade': paint_round(13, lambda far, dx, dy: ('06120c', 110 if far < 4.6 else 60) if far < 5.9 else None),
        'Gleam': paint_round(11, lambda far, dx, dy: ('ffffff', 255) if (dx, dy) in ((-2, -3), (-3, -2), (-2, -2)) else ('ffffff', 120) if (dx, dy) in ((-1, -3), (-3, -1)) else None),
        'Mark': paint_round(21, lambda far, dx, dy: ('ffffff', 230 if far < 7.2 else 140 if far < 8.6 else 60) if far < 10 else None),
        'Ring': paint_round(11, lambda far, dx, dy: ('ffffff', 255) if 4.5 < far < 5.5 else None),
        'Hollow': paint_round(13, hollow),
    }
    for name, picture in pictures.items():
        picture.image.save(folder / f'sNovaPool_{name}.png')
        print(f'sNovaPool_{name}', picture.wide, picture.high, picture.frames)


if __name__ == '__main__':
    main()
