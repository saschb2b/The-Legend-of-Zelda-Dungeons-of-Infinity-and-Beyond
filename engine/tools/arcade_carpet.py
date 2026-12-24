#!/usr/bin/env python3
"""The carpet of the arcade's hall and the polished stones around it, as tiles: arcade_carpet.py [FOLDER]

It is woven like the author's: a grey cord that runs aslant over a dark blue ground, with chips of turquoise, rose and blue between. Over that
lie threads that glow. Each is a line through some points, in pixels of a square of 16 tiles that fits to itself on all sides. This paints the
tiles, where a thread has the dark colour that it has without its light, and that light, which the game lays over them. Where they lie on the
game's sheet say game/additions.txt and NovaArcade_CarpetTile. And it writes the same lines down in engine/view/arcade_threads.h, where the HD-2D
view weaves them as round cords (arcade_carpet.h)."""
import math
import random
import sys
from pathlib import Path

from PIL import Image

from arcade_neon import curve, ring
from arcade_paint import AMBER, CYAN, LIME, LINE, MAGENTA, SCARLET, SKY, VIOLET, WHITE, colour, mixed

ROOT = Path(__file__).resolve().parents[2]
WIDE, TILE = 128, 8
REACH = 3.2                     # pixels: so far from its middle a thread changes the cloth
# As they are by daylight. In the hall lies the dusk over them, and the light that arcade_light.py paints
CLOTH, DEEP, HIGH = '4a4a60', '404055', '5a5a74'
SLAB, JOINT, EDGE = '3a3a50', '1c1b28', '62627e'
# The ground, all over again every 16 pixels: the cord, a piece of it that somebody has mended, and the chips with their middle, half of their size
# and their colour. They hardly leave the colour of the cloth, so that one sees the threads first
MOTIF = 16
CORD, SHADE, MENDED = '686884', '393950', '9a6a3e'
WAVE = [(0, 15.8), (3.2, 14.6), (4.9, 12.6), (5.8, 9.6), (8, 7.8), (11.2, 6.6), (12.9, 4.6), (13.8, 1.6), (16, -0.2)]
PIECE = (2, 3)                  # from this point of it to that one
CHIPS = [(13.4, 9.4, 1.6, 1.0, '37807e'), (4.4, 9.6, 1.2, 0.6, '94708a'), (3.0, 4.6, 1.4, 1.4, '5f629c'), (10.4, 13.4, 1.2, 0.6, '94708a'),
         (8.6, 2.6, 0.6, 0.6, '7272a6'), (9.4, 9.6, 0.6, 0.6, '37807e'), (14.6, 14.6, 0.6, 0.6, '7272a6')]


class Thread:
    """`strong` is how much it shines at its first point and at its last. `bends`: as a cord it has no corners where these points are."""

    def __init__(self, own, points, strong=(0.85, 0.85), thick=0.6, closed=False, bends=False):
        self.own, self.points, self.strong, self.thick, self.bends = own, points + points[:1] if closed else points, strong, thick, bends

    def as_cord(self):
        points = self.points
        for _ in range(2 if self.bends else 0):
            cut = [((3 * ax + bx) / 4, (3 * ay + by) / 4) if side == 0 else ((ax + 3 * bx) / 4, (ay + 3 * by) / 4) for (ax, ay), (bx, by) in zip(points, points[1:]) for side in (0, 1)]
            points = cut + cut[:1] if points[0] == points[-1] else points[:1] + cut[1:-1] + points[-1:]
        return points


def moved(points, x, y, turn=0.0, size=1.0):
    across, down = math.cos(turn) * size, math.sin(turn) * size
    return [(x + a * across - b * down, y + a * down + b * across) for a, b in points]


def ribbons():
    """Long tails, two threads beside each other, that run on through the next squares."""
    threads = []
    for own, other, points in (
            (MAGENTA, VIOLET, [(20, 40), (42, 22), (70, 18), (96, 34), (122, 44), (146, 34)]),
            (CYAN, SKY, [(112, 92), (92, 108), (66, 104), (44, 86), (20, 82), (-4, 94), (-16, 98)]),
            (VIOLET, MAGENTA, [(74, 60), (92, 72), (112, 70), (134, 56), (150, 58)])):
        line = curve(points, steps=8)
        threads.append(Thread(own, line, (1.0, 0.12), 0.8))
        beside = []
        for i, (x, y) in enumerate(line[:len(line) * 3 // 5]):
            (ax, ay), (bx, by) = line[max(i - 1, 0)], line[i + 1]
            size = math.hypot(bx - ax, by - ay)
            beside.append((x - (by - ay) / size * 3.6, y + (bx - ax) / size * 3.6))
        threads.append(Thread(other, beside[4:], (0.7, 0.08), 0.5))
    return threads


def star(own, x, y, size, strong=0.9):
    points = []
    for i in range(8):
        far = size if i % 2 == 0 else size * 0.30
        points.append((x + math.sin(math.pi * i / 4) * far, y - math.cos(math.pi * i / 4) * far))
    return [Thread(own, points, (strong, strong), closed=True)]


def rupee(own, x, y):
    outer = [(0, -7), (4, -3), (4, 3), (0, 7), (-4, 3), (-4, -3)]
    return [Thread(own, moved(outer, x, y), closed=True), Thread(own, moved([(0, -3), (0, 3)], x, y), (0.5, 0.5))]


def key(own, x, y, side):
    return [Thread(own, ring(x, y - 5, 3, 3, 8), closed=True, bends=True), Thread(own, [(x, y - 2), (x, y + 7), (x + 3 * side, y + 7)]), Thread(own, [(x, y + 4), (x + 3 * side, y + 4)])]


def heart(own, x, y):
    shape = [(0, -3), (2, -5), (4, -5), (6, -3), (6, 0), (0, 6), (-6, 0), (-6, -3), (-4, -5), (-2, -5)]
    return [Thread(own, moved(shape, x, y), closed=True, bends=True)]


def boomerang(own, x, y, turn):
    shape = curve([(-5.5, 5.6), (-6.4, 3), (-5, -3), (-2.6, -5.4), (3, -6.4), (5.6, -5.5), (5.4, -3.4), (1, -2.4), (-1.6, -0.6), (-3, 4), (-3.8, 5.8)], True, 2)
    return [Thread(own, moved(shape, x, y, turn), closed=True, bends=True)]


def planet(own, other, x, y):
    around = [(-6, 3), (-8, 5), (-6, 5), (0, 3), (5, 0), (8, -3), (8, -5), (6, -4)]
    return [Thread(own, ring(x, y, 5, 5, 16), closed=True), Thread(other, moved(around, x, y), (0.8, 0.8), bends=True)]


def triangles(own, x, y):
    def one(across, down):
        return Thread(own, [(x + across, y + down - 6), (x + across + 3, y + down), (x + across - 3, y + down)], (0.75, 0.75), closed=True)
    return [one(0, 0), one(-3, 6), one(3, 6)]


def threads():
    every = ribbons()
    half = 0.5  # the middle of a pixel: so what has two equal sides also has them there
    every += star(WHITE, 20 + half, 40 + half, 6.4, 1.0) + star(AMBER, 60 + half, 40 + half, 4.6) + star(CYAN, 100 + half, 14 + half, 4.6) + star(MAGENTA, 34 + half, 118 + half, 4.6)
    every += rupee(CYAN, 112 + half, 92 + half) + rupee(LIME, 44 + half, 60 + half) + key(AMBER, 14 + half, 14 + half, 1) + key(MAGENTA, 88 + half, 90 + half, -1)
    every += heart(SCARLET, 74 + half, 60 + half) + heart(MAGENTA, 118 + half, 118 + half) + boomerang(SKY, 14, 64, 0) + boomerang(AMBER, 104, 54, math.pi)
    every += planet(VIOLET, AMBER, 66 + half, 122 + half) + planet(CYAN, MAGENTA, 42 + half, 8 + half) + triangles(AMBER, 24 + half, 100 + half)
    dice = random.Random(7)
    dots = 0
    while dots < 34:
        x, y = dice.uniform(0, WIDE), dice.uniform(0, WIDE)
        near = min(away(x + a, y + b, thread.points) for thread in every for a in (-WIDE, 0, WIDE) for b in (-WIDE, 0, WIDE))
        if near < 4.5:
            continue
        own = (MAGENTA, CYAN, AMBER, VIOLET, SKY, LIME)[dots % 6]
        turn = dice.uniform(0, math.pi)
        long = 0.01 if dots % 3 else 1.9
        every.append(Thread(own, [(x - math.cos(turn) * long, y - math.sin(turn) * long), (x + math.cos(turn) * long, y + math.sin(turn) * long)], (0.7, 0.7), 0.6))
        dots += 1
    return every


def away(x, y, points):
    best = 1e9
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        wide, down = bx - ax, by - ay
        size = wide * wide + down * down
        part = min(max(((x - ax) * wide + (y - ay) * down) / size, 0), 1) if size else 0
        best = min(best, math.hypot(ax + wide * part - x, ay + down * part - y))
    return best


def pixels_along(points):
    """The pixels of a line as somebody sets them by hand: one after the other, and none that only makes a corner."""
    found = []
    total = sum(math.hypot(bx - ax, by - ay) for (ax, ay), (bx, by) in zip(points, points[1:]))
    gone = 0.0
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        size = math.hypot(bx - ax, by - ay)
        steps = max(int(size * 8), 1)
        for step in range(steps + 1):
            at = (math.floor(ax + (bx - ax) * step / steps), math.floor(ay + (by - ay) * step / steps))
            if not found or found[-1][0] != at:
                found.append((at, (gone + size * step / steps) / max(total, 0.01)))
        gone += size
    i = 1
    while i < len(found) - 1:
        (ax, ay), (bx, by) = found[i - 1][0], found[i + 1][0]
        if abs(ax - bx) == 1 and abs(ay - by) == 1:
            del found[i]
        else:
            i += 1
    return found


def weave(cloth):
    """The ground below the threads, as somebody sets it pixel by pixel: everything has its shade below it."""
    def put(x, y, text):
        cloth.putpixel((x % WIDE, y % WIDE), colour(text))
    line = [at for at, _ in pixels_along(WAVE)][:-1]
    mended = {at for at, _ in pixels_along(WAVE[PIECE[0]:PIECE[1] + 1])}
    for top in range(0, WIDE, MOTIF):
        for left in range(0, WIDE, MOTIF):
            for x, y in line:
                put(left + x, top + y + 1, SHADE)
            for x, y, wide, high, own in CHIPS:
                box = [math.floor(x - wide + 0.5), math.floor(y - high + 0.5), math.floor(x + wide + 0.5), math.floor(y + high + 0.5)]
                for column in range(box[0], box[2]):
                    put(left + column, top + box[3], SHADE)
                    for row in range(box[1], box[3]):
                        if wide < 1.3 or (column, row) != (box[0], box[1]):
                            put(left + column, top + row, own)
            for at in line:
                put(left + at[0], top + at[1], MENDED if at in mended else CORD)


def square(every):
    """The cloth, and its light."""
    cloth, light = Image.new('RGBA', (WIDE, WIDE)), Image.new('RGBA', (WIDE, WIDE), (0, 0, 0, 0))
    for y in range(WIDE):
        for x in range(WIDE):
            # A pile that lies aslant: now and then a stroke of it catches the light
            stroke = (x * 7 + y * 13 + (x // 8) * 5 + (y // 8) * 11) % 41
            cloth.putpixel((x, y), colour(HIGH if stroke in (0, 7) else DEEP if stroke in (20, 27, 33) else CLOTH))
    weave(cloth)
    for thread in every:
        for (x, y), part in pixels_along(thread.points):
            strong = thread.strong[0] + (thread.strong[1] - thread.strong[0]) * part
            at = (x % WIDE, y % WIDE)
            cloth.putpixel(at, colour(mixed(CLOTH, thread.own, 0.22 + 0.10 * strong)))
            text = mixed(thread.own, WHITE, 0.25) if thread.thick > 0.7 and part < 0.4 else thread.own
            if light.getpixel(at)[3] < 255 * strong:
                light.putpixel(at, colour(text, round(255 * min(strong, 1))))
    return cloth, light


def hem():
    """A tile of the hem, twice for its ornament, as it lies along the upper edge of a carpet. It is drawn from outside to inside."""
    plum, dark, gold, dull = '62406e', '46304f', 'd29040', '94602c'
    rows = [LINE, dull, gold, plum, plum, plum, gold, dark]
    strip = Image.new('RGBA', (16, 8))
    for y, text in enumerate(rows):
        for x in range(16):
            strip.putpixel((x, y), colour(text))
            if text == gold and (x + y) % 2:
                strip.putpixel((x, y), colour(dull))
    pink, blue = 'b04e9c', '3c8c98'
    for x, y, text in ((3, 4, 'e468c8'), (2, 4, pink), (4, 4, pink), (3, 3, pink), (3, 5, pink), (11, 4, '5cd0d0'), (10, 4, blue), (12, 4, blue), (11, 3, blue), (11, 5, blue),
                       (7, 4, gold), (15, 4, gold)):
        strip.putpixel((x, y), colour(text))
    return strip


def corner(strip, inner):
    """The upper left corner of a carpet, or what is there where a hole in it has its lower right one."""
    tile = Image.new('RGBA', (8, 8))
    for y in range(8):
        for x in range(8):
            row = max(x, y) if inner else min(x, y)
            tile.putpixel((x, y), strip.getpixel((6, row)))
    if not inner:
        for x, y in ((4, 4), (3, 4), (5, 4), (4, 3), (4, 5)):
            tile.putpixel((x, y), colour('ffc868' if (x, y) == (4, 4) else 'd29040'))
    return tile


def stones():
    """Two by two dark slabs that somebody waxes every evening."""
    tiles = Image.new('RGBA', (16, 16))
    for y in range(16):
        for x in range(16):
            text = JOINT if x in (0,) or y in (0,) else EDGE if (x == 1 or y == 1) else SLAB
            if text == SLAB and (x + y) % 16 in (9, 10):
                text = '48485f'
            tiles.putpixel((x, y), colour(text))
    return tiles


def edges():
    """Behind the square: the hem along the upper, the right, the lower and the left edge of a carpet, two tiles each, its four corners from the upper
    left on, the four of a hole in it, the stones, and what lies below the plates of the stage: no joint may shine through them."""
    strip, tiles = hem(), []
    for turn in range(4):
        turned = strip.rotate(-90 * turn, expand=True)
        tiles += [turned.crop((0, 0, 8, 8)), turned.crop((8, 0, 16, 8))] if turn % 2 == 0 else [turned.crop((0, 0, 8, 8)), turned.crop((0, 8, 8, 16))]
    for inner in (False, True):
        tiles += [corner(strip, inner).rotate(-90 * turn) for turn in range(4)]
    four = stones()
    tiles += [four.crop((8 * (k % 2), 8 * (k // 2), 8 * (k % 2) + 8, 8 * (k // 2) + 8)) for k in range(4)]
    tiles.append(Image.new('RGBA', (8, 8), colour(JOINT)))
    row = Image.new('RGBA', (8 * len(tiles), 8))
    for i, tile in enumerate(tiles):
        row.paste(tile, (8 * i, 0))
    return row


def write_down(every, path):
    """All lines as short pieces, and for each of the 16 x 16 tiles which of them come near it."""
    owns = sorted({thread.own for thread in every})
    pieces = []
    for thread in every:
        points = thread.as_cord()
        total = sum(math.hypot(bx - ax, by - ay) for (ax, ay), (bx, by) in zip(points, points[1:]))
        gone = 0.0
        for a, b in zip(points, points[1:]):
            size = math.hypot(b[0] - a[0], b[1] - a[1])
            strong = [thread.strong[0] + (thread.strong[1] - thread.strong[0]) * part / max(total, 0.01) for part in (gone, gone + size)]
            pieces.append((*[round(16 * number) for number in (*a, *b)], round(16 * gone), *[round(255 * min(part, 1)) for part in strong], round(100 * thread.thick), owns.index(thread.own)))
            gone += size
    starts, near = [0], []
    for cell in range(256):
        x, y = cell % 16 * TILE + TILE / 2, cell // 16 * TILE + TILE / 2
        for number, (ax, ay, bx, by, *_) in enumerate(pieces):
            line = [(ax / 16, ay / 16), (bx / 16, by / 16)]
            if min(away(x + right, y + down, line) for right in (-WIDE, 0, WIDE) for down in (-WIDE, 0, WIDE)) < REACH + TILE * 0.7072:
                near.append(number)
        starts.append(len(near))

    def rows(numbers, each=28):
        return '\n'.join('    ' + ' '.join(f'{number},' for number in numbers[i:i + each]) for i in range(0, len(numbers), each))
    text = [
        '// The threads in the carpet of the arcade\'s hall, in a square of 128 pixels that fits to itself. Written by tools/arcade_carpet.py.', '#pragma once', '', '#include <cstdint>', '',
        'namespace beyond {', '',
        'struct ThreadPiece {', '    int16_t x1, y1, x2, y2;      // from where to where, in 16ths of a pixel',
        '    uint16_t begins;             // so much of the thread comes before it',
        '    uint8_t strong1, strong2;    // how much it shines there', '    uint8_t thick, colour;       // 100ths of a pixel, half of it. And which of kThreadColours', '};',
        f'constexpr uint32_t kThreadColours[] = {{{", ".join("0x" + own for own in owns)}}};',
        'constexpr ThreadPiece kThreadPieces[] = {']
    line = '   '
    for piece in pieces:
        one = ' {' + ', '.join(map(str, piece)) + '},'
        if len(line) + len(one) > 150:
            text.append(line)
            line = '   '
        line += one
    text += [line, '};', '// Which of them come near each tile: from one of these places in the list on up to the next',
             f'constexpr uint16_t kThreadStarts[257] = {{\n{rows(starts)}\n}};', f'constexpr uint16_t kThreadsNear[] = {{\n{rows(near)}\n}};', '',
             f'// The ground below them, all over again every {MOTIF} pixels: a cord through these points,',
             f'constexpr float kMotif = {MOTIF};', 'struct CordPoint { float x, y; };',
             f'constexpr CordPoint kCord[] = {{{", ".join(f"{{{x}f, {y}f}}" if isinstance(x, float) and isinstance(y, float) else f"{{{x}, {y}f}}" if isinstance(y, float) else f"{{{x}f, {y}}}" for x, y in WAVE)}}};',
             f'constexpr int kMendedFrom = {PIECE[0]}, kMendedTo = {PIECE[1]};  // another colour between these two of them', f'constexpr uint32_t kCordColours[] = {{0x{CORD}, 0x{MENDED}}};',
             '// and chips: the middle, half of the size, the colour', 'struct Chip { float x, y, wide, high; uint32_t colour; };', 'constexpr Chip kChips[] = {',
             *[f'    {{{x}f, {y}f, {wide}f, {high}f, 0x{own}}},' for x, y, wide, high, own in CHIPS], '};', '', '}  // namespace beyond', '']
    path.write_text('\n'.join(text), encoding='utf-8')


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    every = threads()
    cloth, light = square(every)
    border = edges()
    cloth.save(folder / 'Tiles_NovaArcade_Carpet.png', optimize=True)
    border.save(folder / 'Tiles_NovaArcade_Edges.png', optimize=True)
    light.save(folder / 'sNovaArcade_Carpet_Light.png', optimize=True)
    write_down(every, ROOT / 'engine/view/arcade_threads.h' if len(sys.argv) < 2 else folder / 'arcade_threads.h')


if __name__ == '__main__':
    main()
