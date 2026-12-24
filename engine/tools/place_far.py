#!/usr/bin/env python3
"""Paints what the castle without an end behind the title's place is made of (view/endless_castle.h).

  engine/tools/place_far.py [GAME_FOLDER]

All of it is seen from far away, so two pixels are one of the game here, and the parts of a wall are as large as a floor of the castle: 48
high, 96 wide, and they fit together on all sides. What shines has a halo around it that has colours, but no alpha: it adds light. What
lies where is written down in engine/view/far_parts.h, which this makes, too. It takes some seconds. Whoever wants to draw something by hand
can change the picture instead."""
import math
import sys
from pathlib import Path

from painting import Sheet, blend, chance, colour, colours, layers, noise, smooth, tone_of
from place_masonry import BLACK, FIRE, STONE, Courses, Wall, lit_edge, rounded

HERE = Path(__file__).resolve().parents[1]
FINE = 2
FLOOR, AROUND = 48, 96
AGAIN = 40  # after so many pixels the slates of a roof begin anew
SLATE = colours('1a2430', '203848', '284860', '406888', '7191bc')

# Where windows are in the pictures of walls: which picture, the corner of the panes, and how large they are
windows = []


def paint_walls(sheet):
    def moulded(wall):
        wall.moulding(1, 3.4, repeats=True)

    def at(wall, name, places, wide=7.0, high=12.0, arch=5.0):
        for x, y in places:
            wall.window(x, y, wide, high, arch)
            windows.append((name, x, y, wide, high))

    def arcade(wall):
        """A passage behind columns, open to the front"""
        moulded(wall)
        for row, column, x, y in wall.around(0, 8, AROUND, 42):
            aside, spring = (x % 16) - 8, 18.0
            hole = 5.2 - math.hypot(aside, y - spring) if y < spring else min(5.2 - abs(aside), 38 - y)
            if hole > -0.1:
                deep = blend(BLACK, STONE[1], 0.55 * smooth(3.5, -4.5, aside) * smooth(30, 38, y))
                wall.others[row][column] = (deep, smooth(-0.1, 0.25, hole))
            elif hole > -1.5:
                wall.tones[row][column] = 3.9 + 0.7 * (1 if y < spring else -0.4 * (1 if aside > 0 else -1)) * smooth(-1.5, -0.3, hole) + 0.5 * (noise(x, y, 77) - 0.5)
            elif 38 < y < 40.4:
                wall.tones[row][column] = 4.4 - 0.9 * (y - 38)

    kinds = (('Plain', None), ('Worn', None),
             ('One', lambda wall: at(wall, 'One', ((19, 18),))),
             ('Two', lambda wall: at(wall, 'Two', ((14, 18), (60, 18)))),
             ('Slits', lambda wall: [wall.slit(x, 19) for x in (22, 70)]),
             ('Band', lambda wall: (moulded(wall), wall.slit(46, 22))),
             ('Arcade', arcade),
             ('Hall', lambda wall: (moulded(wall), at(wall, 'Hall', ((11, 11), (43, 11), (75, 11)), 10.0, 29.0, 7.4))),
             ('BandOne', lambda wall: (moulded(wall), at(wall, 'BandOne', ((66, 20),)))))
    for number, (name, look) in enumerate(kinds):
        x, y = 8 + number % 3 * (AROUND + 16), 4 + number // 3 * (FLOOR + 8)
        wall = Wall(sheet.part(name, x, y, AROUND, FLOOR), 500 + number * 40)
        wall.lay(Courses(AROUND, FLOOR, 500 + number * 40, dark=0.25 if name == 'Worn' else 0.0, around=True))
        if look:
            look(wall)
        wall.weather(FLOOR + 40, repeats=True)
        sheet.go_on(name, 1, 1, 4)


def paint_battlements(part):
    """Six merlons on a low wall, with the air between them"""
    def look(x, y):
        aside, there = x % 16, 1
        grain = 0.9 * (layers(x / 4, y / 3, 712, 3, 24) - 0.5)
        if y < 9:
            inside, across, down = rounded(aside, y, 0.2, 0.1, 9.6, 14, 0.7)
            there = smooth(0, 0.45, inside)
            cap = 1 - smooth(2.4, 2.8, y)
            tone = 3.3 + 1.0 * cap + lit_edge(inside, across, down, 1.1) - 0.9 * (1 - smooth(2.6, 4.2, y)) * (1 - cap)
        else:
            joint = abs((x + 6) % 12 - 6)
            tone = 3.2 + 1.2 * (1 - smooth(9, 9.9, y)) * (aside > 9.6) - 1.1 * (1 - smooth(0.1, 0.4, joint)) - 0.7 * (1 - smooth(0.0, 0.5, abs(y - 12.2)))
        return tone_of(STONE, tone + grain), there
    part.fill(look)


def paint_ring(part):
    """A band of stone under the battlements, on small arches."""
    def look(x, y):
        aside = (x % 8) - 4  # from the middle of an arch
        tone = 4.9 + 0.6 * smooth(0, 0.5, y) - 1.1 * smooth(0.9, 2.0, y) + 0.7 * (layers(x / 4, y / 2.5, 301, 3, 24) - 0.5)
        joint = min(abs((x + 5) % 16 - 8), 9)
        if y > 2.2:
            tone = 3.7 - 0.5 * smooth(2.2, 6.0, y) + 0.9 * (layers(x / 4, y / 2.5, 301, 3, 24) - 0.5) - 1.2 * (1 - smooth(0.1, 0.35, joint))
            tone -= 1.3 * (1 - smooth(0.0, 0.6, y - 2.2))
        there = 1
        if y > 6.2:
            # The stones between the arches get narrower, and round at their ends.
            arch = 2.75 - math.hypot(aside, y - 10.2) if y < 10.2 else 2.75 - abs(aside)
            stone = -arch
            ends = 13.4 - y - 0.5 * max(abs(abs(aside) - 4) - 0.6, 0)
            tone -= 0.5 * smooth(6.2, 6.8, y)
            if stone > 0:
                tone += 0.7 * (1 - smooth(0.0, 0.5, stone)) * (1 if y < 10 or aside > 0 else -1) - 0.8 * smooth(11, 13.4, y)
                there = smooth(0, 0.4, ends)
            else:
                # Dark below, and open at the end
                tone, there = 0.15 + 0.5 * smooth(9, 12, y) * smooth(0.5, 3, abs(aside)), smooth(12.6, 11.4, y)
                if arch < 0.35:
                    tone += 1.2 * (1 - arch / 0.35)
        return tone_of(STONE, tone), there
    part.fill(look)


def paint_slates(part):
    """Each row hangs over the one below it. Their ends are round and worn."""
    high, wide = 5.0, 5.0

    def look(x, y):
        # The slate whose end covers this place: one of the row above if it reaches down to here
        found = None
        for row in (int(y // high) - 1, int(y // high)):
            along = x + (wide / 2 if row % 2 else 0)
            number = math.floor(along / wide)
            own = chance(number % 8, row % 8, 342)
            aside = along - (number + 0.5) * wide - 0.3 * (chance(number % 8, row % 8, 343) - 0.5)
            half = wide / 2 - 0.16
            down = y - row * high
            end = high + 1.25 + 0.5 * (own - 0.5) - 1.5 * (abs(aside) / half) ** 2.6
            if down < end and abs(aside) < half + 0.16:
                found = (row, number, own, aside, half, down, end)
                break
        if not found:
            return tone_of(SLATE, 0.0), 1
        row, number, own, aside, half, down, end = found
        gap, rest = half - abs(aside), end - down
        tone = 1.35 + 1.15 * chance(number % 8, row % 8, 344) + 0.5 * (layers(aside / 1.2 + number % 8 * 5, y / 7, 345, 3, 0) - 0.5) + 0.35 * (noise(aside * 1.6 + number % 8 * 9, y * 0.9, 346) - 0.5)
        tone += 0.75 * smooth(2.6, 0.5, rest) * smooth(0, 0.3, rest) + 0.35 * smooth(0.9, 0.3, rest) - 0.25 * aside / half
        tone -= 1.5 * (1 - smooth(0.0, 0.35, gap)) * smooth(0, 1.5, down)
        # In the shade of those above
        tone *= 0.35 + 0.65 * smooth(1.0, 3.4, down)
        return tone_of(SLATE, tone), 1
    part.fill(look)


def paint_arch(part):
    """A bridge from its side: a pier, half of an arch on both sides of it. The next one goes on."""
    wall = Wall(part, 731)
    wall.lay(Courses(48, 40, 731, around=True))
    wall.moulding(0, 3.4, repeats=True)
    middle, spring, radius = 24, 27, 17.0
    for row, column, x, y in wall.around(0, 4, 48, 40):
        across, down = x - middle, y - spring
        far = math.hypot(across, down) if down < 0 else abs(across)
        ring = far - radius
        if 0 < ring < 4.4:
            turn = math.atan2(-min(down, 0), across) / math.pi * 13
            joint = abs(turn % 1 - 0.5) * 2 if down < 0 else abs((down / 5) % 1 - 0.5) * 2
            wall.tones[row][column] = 4.0 - 1.6 * smooth(0.82, 0.97, joint) + 0.5 * (1 - smooth(0.2, 1.0, 4.4 - ring)) - 0.9 * (1 - smooth(0, 1.2, ring))
        elif 4.4 <= ring < 5.6:
            wall.tones[row][column] -= 1.2 * (1 - (ring - 4.4) / 1.2)
    wall.weather(90, repeats=True)
    pixels, fine = part.sheet.pixels, part.sheet.fine
    for row in range(part.rows):
        for column in range(part.columns):
            across, down = part.at(column) - middle, part.at(row) - spring
            far = math.hypot(across, down) if down < 0 else abs(across)
            there = smooth(-0.25, 0.25, far - radius)
            if there < 1:
                at = part.x * fine + column, part.y * fine + row
                seen = pixels[at]
                pixels[at] = tuple(int(value * there + 0.5) for value in seen[:3]) + (int(255 * there + 0.5),)


def paint_lit_window(part, wide, high, arch, reach):
    """What lies over a window when somebody has a light on: its panes, and the glow around them, which has no alpha"""
    left, top = (part.width - wide) / 2, (part.height - high) / 2
    middle, half, spring = left + wide / 2, wide / 2, top + arch

    def look(x, y):
        aside = abs(x - middle)
        hole = min(half - aside, top + high - y) if y > spring else wide * 1.02 - math.hypot(aside + wide * 1.02 - half, y - spring)
        away = math.hypot(max(aside - half, 0), max(top + 1.5 - y, y - top - high, 0))
        glow = 0.55 * math.exp(-away / reach * 2.4) * smooth(reach * 1.9, reach * 0.6, away)
        shine = 0.95 + 1.6 * math.exp(-((x - middle) / (half * 0.75)) ** 2 - (((y - top) / high - 0.55) / 0.38) ** 2)
        pane = tone_of(FIRE, min(shine, 2.75))
        lead = min(abs((x - middle + y * 0.8) % 2.4 - 1.2), abs((x - middle - y * 0.8) % 2.4 - 1.2))
        pane = blend(pane, colour('8a3c12'), 0.42 * (1 - smooth(0.05, 0.28, lead)))
        bar = min(abs(x - middle) - 0.34, min(abs(y - top - high * cut) for cut in ((0.52,) if high < 20 else (0.36, 0.68))) - 0.34)
        pane = blend(colour('3a2212'), pane, smooth(-0.1, 0.30, bar))
        there = smooth(-0.15, 0.25, hole)
        return tuple(pane[i] * there + (1.0, 0.55, 0.18)[i] * glow * (1 - there) for i in range(3)), there
    for row in range(part.rows):
        for column in range(part.columns):
            seen, there = look(part.at(column), part.at(row))
            part.put(column, row, seen, there)


def paint_far():
    sheet = Sheet(512, 256, FINE)
    paint_walls(sheet)
    paint_battlements(sheet.part('Battlements', 352, 12, AROUND, 14))
    sheet.go_on('Battlements', 1, 0, 8)
    paint_ring(sheet.part('Ring', 352, 40, AROUND, 14))
    sheet.go_on('Ring', 1, 0, 8)
    paint_slates(sheet.part('Slates', 8, 180, AGAIN + 16, AGAIN + 16))
    paint_arch(sheet.part('Arch', 88, 180, 48, 40))
    sheet.go_on('Arch', 1, 0, 8)
    paint_lit_window(sheet.part('LitWindow', 160, 180, 25, 30), 7.0, 12.0, 5.0, 8.0)
    paint_lit_window(sheet.part('LitHall', 200, 180, 32, 50), 10.0, 29.0, 7.4, 9.0)
    # The game cuts empty edges off its pictures. These keep the whole of it, because its sides have to be powers of two.
    for column, row in ((0, 0), (sheet.image.width - 1, sheet.image.height - 1)):
        sheet.pixels[column, row] = (0, 0, 0, 255)
    return sheet


def write_parts(path, sheet):
    lines = ['// Where the picture of what is far away has what, in pixels of the game (made by tools/place_far.py).', '#pragma once', '',
             '#include "draw/graphics.h"', '', 'namespace beyond::far_parts {', '',
             f'constexpr int kWidth = {sheet.width}, kHeight = {sheet.height}, kFine = {sheet.fine};  // so many pixels are one of the game']
    for part, (x, y, width, height) in sheet.parts.items():
        lines.append(f'constexpr Area k{part}{{{x}, {y}, {width}, {height}}};')
    lines += ['', '// The windows that are painted into the walls: which wall, and where their panes are in it', 'struct Window {', '    const Area* wall;',
              '    float x, y, width, height;', '};', 'constexpr Window kWindows[] = {']
    lines += [f'    {{&k{name}, {x}, {y}, {width:g}, {height:g}}},' for name, x, y, width, height in windows]
    lines += ['};', '', '}  // namespace beyond::far_parts', '']
    path.write_text('\n'.join(lines), encoding='utf-8')


def main():
    pictures = (Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / 'game') / 'pictures'
    sheet = paint_far()
    sheet.image.save(pictures / 'sNovaPlace_Far.png', optimize=True)
    write_parts(HERE / 'view/far_parts.h', sheet)


if __name__ == '__main__':
    main()
