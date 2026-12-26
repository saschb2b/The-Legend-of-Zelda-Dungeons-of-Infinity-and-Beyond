#!/usr/bin/env python3
"""The signs of glass tubes on the walls of the arcade's hall: arcade_neon.py [FOLDER]

A sign is a list of tubes, and a tube is a line through some points, in pixels of the picture as one sees it from the front. This paints the
flat pictures, turned as the game turns everything on walls at the side, and writes the same lines down in engine/view/arcade_signs.h. There
the HD-2D view bends real glass along them. Tubes that are out stay to be seen, so a sign moves as such signs do: another tube is lit."""
import math
import sys
from pathlib import Path

from PIL import Image

from arcade_paint import AMBER, CYAN, GLASS, LIME, MAGENTA, SCARLET, SKY, VIOLET, WHITE, Picture, mixed

ROOT = Path(__file__).resolve().parents[2]
HIGH, FLOOR = 24, 8            # pixels: a wall is drawn three tiles deep. What is further down lies on the floor before it
CORE = 0.42                    # how white a tube is in its middle
NORTH, SOUTH, WEST, EAST = 'kNorth', 'kSouth', 'kWest', 'kEast'


class Tube:
    """`lit` says for each picture of the sign how bright it is, from 0 to 1. The ends of a tube are bent back into the wall, unless it is closed or
    another one goes on there."""

    def __init__(self, own, points, lit=(1,), thick=1.0, closed=False, goes_on=False):
        self.own, self.points, self.lit, self.thick, self.closed, self.goes_on = own, points, lit, thick, closed, goes_on


def curve(points, closed=False, steps=3):
    """A soft line through them."""
    count = len(points)
    at = (lambda i: points[i % count]) if closed else (lambda i: points[min(max(i, 0), count - 1)])
    line = []
    for i in range(count if closed else count - 1):
        a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
        for step in range(steps):
            t = step / steps
            line.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t
                                     + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    return line if closed else line + [points[-1]]


def ring(x, y, wide, high, dots=12):
    return [(x + math.cos(2 * math.pi * i / dots) * wide, y + math.sin(2 * math.pi * i / dots) * high) for i in range(dots)]


def travels(place, count):
    """How bright a tube is at this place of so many, through which a light travels."""
    return tuple(max(0.68, 1 - 0.16 * min((step - place) % count, (place - step) % count)) for step in range(count))


def pieces(own, points, count, thick=1.0):
    """A line in so many tubes, through which a light travels."""
    tubes, last = [], len(points) - 1
    for i in range(count):
        first, end = round(i * last / count), round((i + 1) * last / count)
        tubes.append(Tube(own, points[first:end + 1], travels(i, count), thick, goes_on=True))
    return tubes


def gates():
    """The sign of our own logo: the low wall of a castle with its gatehouse, and in that a gate behind a gate behind a gate. The light comes from the
    last of them and runs along the wall to both sides."""
    middle, wide, foot = 56, 12.5, 18.7  # What hangs lower is behind the machines
    tubes = []
    for place, (own, half, top, low, thick) in enumerate(((WHITE, 1.2, 12.7, 14.6, 1.1), (MAGENTA, 4.5, 9.9, 16.5, 0.8), (CYAN, 7.6, 7.2, foot, 0.8))):
        arch = [(middle - half * math.cos(math.pi * i / 8), top + half - half * math.sin(math.pi * i / 8)) for i in range(9)]
        tubes.append(Tube(own, [(middle - half, low), *arch, (middle + half, low)], travels(place, 7), thick, closed=True))
    battlements = [(middle - wide + 2 * wide * (i + side) / 7, 4.3 if i % 2 else 1.3) for i in range(7) for side in (0, 1)]
    tubes.append(Tube(AMBER, [(middle - wide, foot), *battlements, (middle + wide, foot)], thick=0.8, goes_on=True))
    # The upper edge of the wall in four pieces, each further from the gatehouse and lower
    wall = (((1.1, 14.4), (3.2, 14.4), (3.2, 11.3), (6.8, 11.3), (6.8, 14.4), (8.5, 14.4)), ((8.5, 14.4), (10.2, 14.4), (10.2, 11.3), (13.8, 11.3), (13.8, 15.4), (15.5, 15.4)),
            ((15.5, 15.4), (17.2, 15.4), (17.2, 12.9), (20.8, 12.9), (20.8, 16.4), (22.5, 16.4)), ((22.5, 16.4), (24.2, 16.4), (24.2, 14.5), (27.8, 14.5), (27.8, 17.2), (38, foot)))
    for side, own in ((-1, MAGENTA), (1, CYAN)):
        for place, points in enumerate((*wall, ((1.1, foot), (38, foot)))):
            tubes.append(Tube(own, [(middle + side * (wide + x), y) for x, y in points], travels(3 + place % 4, 7), 0.8, goes_on=True))
    return 112, tubes


def cucco():
    body = curve([(33.5, 9.4), (35, 13), (32.4, 17.4), (26, 19.6), (18, 19.4), (11.4, 16.4), (7.6, 10.6), (5.4, 4.4)])
    back = curve([(5.4, 4.4), (9.6, 6.2), (13.4, 9.6), (18.6, 10.6), (23.4, 8.6), (26, 4.8), (29.6, 3.6), (32.8, 5.4), (33.5, 9.4)])
    up = curve([(14.6, 12.6), (12, 5.6), (17.2, 8), (20.4, 5.8), (23, 11.6)], steps=2)
    down = curve([(14.6, 12.6), (15.8, 16.6), (20.6, 16.2), (24.6, 13.4), (23, 11.6)], steps=2)
    turn, still = (1, 1, 0.08, 0.08), (0.08, 0.08, 1, 1)
    return 44, [Tube(WHITE, body), Tube(WHITE, back), Tube(MAGENTA, down, turn), Tube(MAGENTA, up, still),
                Tube(SCARLET, curve([(26.6, 3.2), (26.4, 1.2), (28.4, 2), (29.6, 0.8), (31, 2), (33, 1.6), (32.6, 3.8)], steps=2), thick=0.9),
                Tube(AMBER, [(34.6, 7), (39, 8.6), (34.8, 10.2)], thick=0.9), Tube(SCARLET, [(35.6, 12), (36.2, 13.8)], thick=0.8),
                Tube(CYAN, [(30.4, 7), (30.6, 7.6)], thick=0.8),
                Tube(AMBER, [(20.4, 20.4), (20.4, 22.8), (23, 22.8)], thick=0.8), Tube(AMBER, [(26.4, 20.4), (26.4, 22.8), (29, 22.8)], thick=0.8)]


def sword():
    y = 11.5
    blade = [(27, y - 4), (70, y - 4), (79, y), (70, y + 4), (27, y + 4)]
    guard = curve([(23.4, y - 9), (25.6, y - 6.6), (24.4, y - 2), (24.4, y + 2), (25.6, y + 6.6), (23.4, y + 9)])
    grip = [(21.4, y - 2), (11.6, y - 2)], [(21.4, y + 2), (11.6, y + 2)]
    glint = pieces(WHITE, [(31 + 4 * i, y) for i in range(9)], 4, 0.8)
    for i, tube in enumerate(glint):
        tube.lit = tuple(1 if step == i else 0.25 for step in range(4))
    return 84, [Tube(SKY, blade), Tube(AMBER, guard, thick=1.1), Tube(VIOLET, grip[0], thick=0.9), Tube(VIOLET, grip[1], thick=0.9),
                Tube(SCARLET, ring(7.6, y, 3, 3, 8), closed=True)] + glint


def heart():
    def shape(size):
        return curve([(16 + x * size, 11.6 + y * size) for x, y in ((0, -0.42), (0.3, -0.86), (0.72, -0.84), (0.98, -0.4), (0.8, 0.12), (0, 0.98), (-0.8, 0.12), (-0.98, -0.4),
                                                                    (-0.72, -0.84), (-0.3, -0.86))], True, 2)
    return 32, [Tube(MAGENTA, shape(10.6), (0.8, 1, 0.9, 0.8), closed=True), Tube(SCARLET, shape(5.6), (0.55, 1, 0.8, 0.55), closed=True)]


def rupee():
    left, middle, right, top, low = 5.5, 11, 16.5, 1.6, 21.4
    outer = [(middle, top), (right, top + 5), (right, low - 5), (middle, low), (left, low - 5), (left, top + 5)]
    inner = [(middle, top + 4.6), (right - 3, top + 6.6), (right - 3, low - 6.6), (middle, low - 4.6), (left + 3, low - 6.6), (left + 3, top + 6.6)]
    return 22, [Tube(LIME, outer, closed=True), Tube(CYAN, inner, (0.7, 1, 0.7, 0.5), thick=0.8, closed=True)]


def arrow():
    """To the counter. One tip after the other is lit."""
    y = 11.5
    tubes = [Tube(AMBER, [(5 + 11 * i, y - 6.6), (13 + 11 * i, y), (5 + 11 * i, y + 6.6)], tuple(1 if step == i else 0.62 if (step - i) % 4 == 1 else 0.16 for step in range(4)), 1.1)
             for i in range(3)]
    tip = [(39, y - 4), (47, y - 4), (47, y - 9), (57, y), (47, y + 9), (47, y + 4), (39, y + 4)]
    return 62, tubes + [Tube(SCARLET, tip, (0.7, 0.7, 0.85, 1), closed=True)]


def boomerang():
    outer = curve([(6, 20.4), (4.6, 17.4), (8, 7), (14.4, 3), (24, 2.4), (30.6, 4.2), (30.4, 7.6), (22, 8.6), (15.6, 11), (12, 17.6), (9.4, 20.8)], True, 2)
    swing = [curve([(36, 3.4), (40.4, 8), (41, 13.6)]), curve([(17, 21), (24, 22), (31, 20)])]
    return 46, [Tube(CYAN, outer, closed=True), Tube(VIOLET, swing[0], (1, 0.5, 0.15, 0.5), thick=0.8), Tube(VIOLET, swing[1], (0.15, 0.5, 1, 0.5), thick=0.8),
                Tube(AMBER, [(8.6, 14.4), (12.6, 16)], thick=0.8), Tube(AMBER, [(23.4, 3.6), (24.6, 7)], thick=0.8)]


def line(long, count, first, last):
    """Tubes one after the other on the floor along the foot of a wall. Their colours go from one end to the other: 0 is that at the door. What they
    throw on the floor is another picture (arcade_house.py)."""
    y, each = HIGH + 4.5, long / count
    return long, [Tube(mixed(MAGENTA, CYAN, first + (last - first) * (i + 0.5) / count), [(each * i + 1.5, y), (each * (i + 1) - 1.5, y)], thick=1.1) for i in range(count)]


def rows_of(sign):
    """How high its picture is."""
    return HIGH if max(y for tube in sign[1] for _, y in tube.points) < HIGH else HIGH + FLOOR


# Its name, the wall it hangs on, and what draws it
SIGNS = [('Gates', NORTH, gates), ('Cucco', NORTH, cucco), ('Sword', NORTH, sword), ('Heart', WEST, heart), ('Rupee', WEST, rupee), ('Boomerang', EAST, boomerang),
         ('Arrow', EAST, arrow), ('LineWest', WEST, lambda: line(432, 9, 0.25, 1)), ('LineEast', EAST, lambda: line(432, 9, 1, 0.25)),
         ('LineLeft', SOUTH, lambda: line(190, 4, 0, 0.25)), ('LineRight', SOUTH, lambda: line(190, 4, 0.25, 0))]


def away(x, y, points):
    """How far a place is from a line."""
    best = 1e9
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        wide, down = bx - ax, by - ay
        size = wide * wide + down * down
        part = min(max(((x - ax) * wide + (y - ay) * down) / size, 0), 1) if size else 0
        best = min(best, math.hypot(ax + wide * part - x, ay + down * part - y))
    return best


def paint(sign):
    """The picture as seen from the front: around each tube the light that it throws on the wall, then the glass and what glows in it."""
    wide, tubes = sign
    frames, high = max(len(tube.lit) for tube in tubes), rows_of(sign)
    picture = Picture(wide, high, frames)
    lines = [tube.points + tube.points[:1] if tube.closed else tube.points for tube in tubes]
    far = [[[away(x + 0.5, y + 0.5, line) for x in range(wide)] for y in range(high)] for line in lines]
    for frame in range(frames):
        picture.frame = frame
        lit = [tube.lit[frame % len(tube.lit)] for tube in tubes]
        for y in range(HIGH if high == HIGH else 0):
            for x in range(wide):
                halo = [(lit[i] * math.exp(-max(far[i][y][x] - 1, 0) / 2.6), tube) for i, tube in enumerate(tubes)]
                much = max(part for part, _ in halo)
                all_of = sum(part for part, _ in halo)
                if much > 0.06:
                    shade = [sum(part * int(mixed(tube.own, tube.own, 0)[k:k + 2], 16) for part, tube in halo) / all_of for k in (0, 2, 4)]
                    edge = min(1, x / 5, (wide - 1 - x) / 5) if wide < 200 else 1
                    picture.dot(x, y, '%02x%02x%02x' % tuple(round(part) for part in shade), round(120 * much * max(edge, 0)))
        for part in ('glass', 'light'):
            for i, tube in enumerate(tubes):
                reach = 0.55 + 0.42 * tube.thick if part == 'glass' else 0.18 + 0.36 * tube.thick
                text = mixed(GLASS, tube.own, 0.22 + 0.78 * lit[i]) if part == 'glass' else mixed(mixed(GLASS, tube.own, 0.3 + 0.7 * lit[i]), WHITE, CORE * lit[i])
                for y in range(high):
                    for x in range(wide):
                        if far[i][y][x] <= reach:
                            picture.dot(x, y, text)
    return picture


def find(picture, tube, part, wide):
    """A pixel that shows the glass or the light of a tube, in each of its pictures: what lies over it must not be another one. It is as close to
    the middle of the tube as can be, so that the view has its colour as long as one sees a part of it."""
    frames, best = picture.frames, None
    middle = sum(x for x, _ in tube.points) / len(tube.points), sum(y for _, y in tube.points) / len(tube.points)
    for y in range(picture.high):
        for x in range(wide):
            fits = 0
            for frame in range(frames):
                lit = tube.lit[frame % len(tube.lit)]
                text = mixed(GLASS, tube.own, 0.22 + 0.78 * lit) if part == 'glass' else mixed(mixed(GLASS, tube.own, 0.3 + 0.7 * lit), WHITE, CORE * lit)
                pixel = picture.image.getpixel((frame * wide + x, y))
                fits += '%02x%02x%02x' % pixel[:3] == text and pixel[3] == 255
            near = away(x + 0.5, y + 0.5, tube.points)
            if fits == frames and near < 2.2:
                best = min(best or (9, 0, 0, 0), (round(near, 1), math.hypot(x + 0.5 - middle[0], y + 0.5 - middle[1]), x, y))
    return best


def turned(picture, side):
    """As the game draws what hangs at the side: its upper end points away from the room."""
    if side == NORTH:
        return picture.image
    turn = {SOUTH: Image.ROTATE_180, WEST: Image.ROTATE_90, EAST: Image.ROTATE_270}[side]
    parts = [picture.image.crop((frame * picture.wide, 0, (frame + 1) * picture.wide, picture.high)).transpose(turn) for frame in range(picture.frames)]
    image = Image.new('RGBA', (sum(part.width for part in parts), parts[0].height))
    for frame, part in enumerate(parts):
        image.paste(part, (frame * part.width, 0))
    return image


def write_down(signs, path):
    dots, tubes, rows = [], [], []
    for name, side, (wide, all_of), picture in signs:
        rows.append(f'    {{"sNovaArcade_Neon_{name}", WallFrame::{side}, {wide}, {picture.high}, {len(tubes)}, {len(all_of)}}},')
        for tube in all_of:
            glass, light = find(picture, tube, 'glass', wide), find(picture, tube, 'light', wide)
            if light is None:
                raise SystemExit(f'{name}: nothing of a tube is to be seen')
            glass = glass or light
            points = tube.points + tube.points[:1] if tube.closed else tube.points
            tubes.append(f'    {{{len(dots)}, {len(points)}, {tube.thick:.1f}f, {'false' if tube.closed or tube.goes_on else 'true'}, {glass[2]}, {glass[3]}, {light[2]}, {light[3]}}},')
            dots += [f'{{{x:.1f}f, {y:.1f}f}}' for x, y in points]
    lines = ['// The signs of glass tubes on the walls of the arcade\'s hall, as one sees them from the front (made by tools/arcade_neon.py).', '#pragma once', '',
             '#include "view/wall_frame.h"', '', 'namespace beyond::arcade_signs {', '', '// All of these are pixels of the picture.', 'struct Point { float x, y; };',
             'struct Tube {', '    int first, points;              // in kPoints', '    float thick;                    // half of it', '    bool ends;                      // which go back into the wall',
             '    int glass_x, glass_y;           // a pixel with the colour of its glass,', '    int light_x, light_y;           // and one with that of the light in it', '};',
             'struct Sign {', '    const char* sprite;', '    WallFrame::Side side;', '    int wide, high;                 // what is below kHigh lies on the floor before the wall',
             '    int first, tubes;               // in kTubes', '};',
             f'constexpr int kHigh = {HIGH}, kSigns = {len(rows)};', '', 'constexpr Sign kSignTable[kSigns] = {', *rows, '};', 'constexpr Tube kTubes[] = {', *tubes, '};',
             'constexpr Point kPoints[] = {']
    line = '   '
    for dot in dots:
        if len(line) + len(dot) > 146:
            lines.append(line)
            line = '   '
        line += ' ' + dot + ','
    lines += [line, '};', '', '}  // namespace beyond::arcade_signs', '']
    path.write_text('\n'.join(lines))


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    signs = []
    for name, side, draw in SIGNS:
        sign = draw()
        picture = paint(sign)
        turned(picture, side).save(folder / f'sNovaArcade_Neon_{name}.png', optimize=True)
        signs.append((name, side, sign, picture))
    write_down(signs, ROOT / 'engine/view/arcade_signs.h' if len(sys.argv) < 2 else folder / 'arcade_signs.h')


if __name__ == '__main__':
    main()
