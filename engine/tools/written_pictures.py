#!/usr/bin/env python3
"""Paints what a text is read from that somebody has written, instead of the glass for what is said.

  engine/tools/written_pictures.py

game/pictures/sNovaWritten.png: three pictures below each other, a board of wood, a slab of stone and parchment. Each is as wide as a message
and as high as the highest one, in units of the interface with FINE pixels each. game/shaders/shd_NovaWritten.fsh lays its upper part from above
and its lower part from below into a box of any height, cuts the corners and draws the line, so none of that is in here. Where the letters stand
all three are light and calm. The stone is grey, because the shader gives it the tone of the stone that is read.

game/pictures/sNovaMark.png: what stands below the last line on each of them, first where the text goes on, then at its end.
"""
import math
from pathlib import Path

from painting import Sheet, blend, chance, colour, colours, layers, mix, noise, smooth, tone_of

PICTURES = Path(__file__).resolve().parents[2] / 'game' / 'pictures'
WIDTH, HEIGHT, FINE = 194, 66, 4
CUT = 3.6  # of the corners

WOOD = colours('4f341d', '7b5530', 'a87c47', 'd0a56a', 'e6c794', 'f2dcb0', 'faecd0')
STONE = colours('3f4041', '6a6b6b', '939492', 'b7b7b4', 'cecdc9', 'e5e4df', 'f4f3ee')
PAPER = colours('7d5226', 'b28449', 'd8b67c', 'ebd6a8', 'f4e6c3', 'fbf2da')
IRON, MOSS = colours('241f1e', '4a4240', '8c827c'), colours('4d7034', '6f9444', '98b85e')
BRASS = colours('3d280c', '7c561b', 'b58a35', 'dcb65a', 'f7e3a0')
INK, MARK, MARK_FINE = colour('2b190e'), 8, 8  # a mark is so many units wide and high, with so many pixels each


def edge(x, y):
    """How far the edge of the whole picture is away, with its cut corners."""
    across, down = min(x, WIDTH - x), min(y, HEIGHT - y)
    return min(across, down, (across + down - CUT) * 0.7071)


def lit(x, y):
    """From -1 on an edge that looks down to 1 on one that looks up. The light falls from above and a little from the left."""
    step = 0.6
    slope_x, slope_y = edge(x + step, y) - edge(x - step, y), edge(x, y + step) - edge(x, y - step)
    return (slope_x * 0.45 + slope_y) / (2 * step)


def nail(x, y, tone):
    for at_x in (9, WIDTH - 9):
        for at_y in (9, HEIGHT - 9):
            far = math.hypot(x - at_x, y - at_y)
            under = math.hypot(x - at_x - 0.3, y - at_y - 1.1)
            tone = blend(tone, WOOD[0], 0.75 * (1 - smooth(1.2, 3.2, under)))
            head = tone_of(IRON, 1.1 - 0.55 * ((y - at_y) + 0.6 * (x - at_x)) / 1.7)
            tone = blend(tone, head, 1 - smooth(1.55, 1.95, far))
    return tone


def wood(x, y):
    # Lines of the grain run along the board and around two knots near its ends
    bend, dark = 0, 0
    for at_x, at_y, size in ((31, 4.5, 2.6), (166, 60.5, 3.0)):
        far = math.hypot((x - at_x) / 2.6, y - at_y)
        bend += (y - at_y) * 2.2 * math.exp(-((far / size) ** 2) / 3.2)
        dark += 1 - smooth(size * 0.35, size * 0.95, far)
    height = y + bend + 2.4 * (noise(x / 58, y / 30, 3) - 0.5)
    grain = 0.6 * noise(x / 84, height / 2.1, 11) + 0.4 * noise(x / 42, height / 0.85, 17)
    away = edge(x, y)
    # Worn light in the middle, where one reads, and that frays along the grain
    fray = grain - 0.5
    quiet = smooth(1, 12, min(y, HEIGHT - y) + 7 * fray) * smooth(1, 21, min(x, WIDTH - x) + 34 * fray)
    tone = mix(3.0, 4.75, quiet) + fray * mix(2.1, 1.0, quiet) + 0.6 * (layers(x / 70, y / 40, 23, 2) - 0.5)
    tone -= 1.5 * min(dark, 1)
    # Its edges are planed off
    tone += lit(x, y) * 1.1 * (1 - smooth(1.6, 2.8, away))
    # Short splits from both ends
    for side, at_y, long in ((0, 21.5, 15), (0, 47, 9), (1, 15.5, 10), (1, 44.5, 17)):
        far = (WIDTH - x if side else x) / long
        if far < 1:
            away_y = y - at_y - 0.8 * (noise(x / 5, at_y, 31) - 0.5)
            tone -= 1.7 * (1 - smooth(0, 0.42 * (1 - far) + 0.12, abs(away_y))) * (1 - far)
            tone += 0.5 * (1 - smooth(0, 0.5, abs(away_y - 0.75))) * (1 - far)
    return nail(x, y, tone_of(WOOD, tone))


def stone(x, y):
    away = edge(x, y)
    # Weather has taken its skin in patches. Where the words are cut it was smoothed
    crust = layers(x / 30, y / 17, 41, 4)
    quiet = smooth(1, 13, min(y, HEIGHT - y) + 16 * (crust - 0.5)) * smooth(1, 19, min(x, WIDTH - x) + 34 * (crust - 0.5))
    skin = smooth(0.47, 0.53, crust)
    tone = mix(2.55, 4.7, quiet) + (skin - 0.5) * mix(0.85, 0.36, quiet) + (layers(x / 9, y / 7, 43, 3) - 0.5) * mix(1.7, 0.5, quiet)
    # Hewn at the edges, not everywhere equally wide
    wide = 2.4 + 2.2 * (noise(x / 6, y / 6, 47) - 0.5)
    tone += lit(x, y) * 1.25 * (1 - smooth(wide - 0.5, wide + 0.4, away))
    # Small holes, light where they look up
    for i in range(34):
        at_x, at_y, size = 4 + chance(i, 1, 5) * (WIDTH - 8), 4 + chance(i, 2, 5) * (HEIGHT - 8), 0.35 + 0.7 * chance(i, 3, 5)
        if min(at_y, HEIGHT - at_y) > 8 and min(at_x, WIDTH - at_x) > 15:
            continue
        tone -= 1.3 * (1 - smooth(size * 0.6, size * 1.2, math.hypot((x - at_x) / 1.5, y - at_y)))
        tone += 0.8 * (1 - smooth(size * 0.4, size * 1.1, math.hypot((x - at_x) / 1.5, y - at_y - size * 1.1)))
    # A hair crack from the upper edge, another one from below
    for from_x, from_y, way, long in ((158, 0, 1, 19), (31, HEIGHT, -1, 16)):
        down = (y - from_y) * way
        if 0 <= down < long:
            at_x = from_x + 5.5 * (noise(down / 5, from_x, 53) - 0.5) + down * 0.75
            thin = 1 - down / long
            tone -= 1.9 * thin * (1 - smooth(0, 0.6, abs(x - at_x)))
            tone += 0.7 * thin * (1 - smooth(0, 0.6, abs(x - at_x - 0.9)))
    result = tone_of(STONE, tone)
    # Moss in two corners, where it stays wet
    wet = max(1 - math.hypot(x / 40, (HEIGHT - y) / 9), 0.8 - math.hypot((WIDTH - x) / 26, (HEIGHT - y) / 8), 0.62 - math.hypot((WIDTH - x) / 12, y / 9))
    grown = smooth(0.50, 0.60, wet * 0.75 + layers(x / 8, y / 5, 61, 3) * 0.62)
    return blend(result, tone_of(MOSS, 0.3 + 1.3 * noise(x / 2.4, y / 1.8, 67) + 0.5 * lit(x, y)), 0.66 * grown)


def paper(x, y):
    away = edge(x, y)
    tone = 4.1 + (layers(x / 46, y / 30, 71, 3) - 0.5) * 0.9
    # Browned from the edges on
    brown = 1 - smooth(0, 11 + 13 * (layers(x / 15, y / 11, 73, 2) - 0.5), away)
    tone -= 1.9 * brown * brown + 0.6 * (1 - smooth(0, 1.1, away))
    # Folded twice
    for fold in (WIDTH / 3, WIDTH * 2 / 3):
        beside = x - fold - 0.5 * (noise(y / 12, fold, 79) - 0.5)
        tone += 0.22 * math.exp(-((beside + 0.8) / 0.9) ** 2) - 0.38 * math.exp(-((beside - 0.5) / 0.8) ** 2) - 0.12 * math.exp(-abs(beside) / 6)
    # Where something wet stood
    ring = math.hypot(x - 173, (y - 15) * 1.06) - 8.2 - 0.8 * (noise(x / 6, y / 6, 83) - 0.5)
    tone -= 0.36 * (1 - smooth(0.1, 0.9, abs(ring))) + 0.10 * (1 - smooth(-1, 0.4, ring))
    return tone_of(PAPER, tone)


def triangle(x, y):
    """How deep a place lies in an arrow that points down, around the middle of its picture. Less than 0 beside it."""
    return min(y + 1.75, (1.95 - y - abs(x) * 1.28) * 0.616)


def diamond(x, y):
    return (2.35 - abs(x) - abs(y)) * 0.7071


def written(x, y, shape):
    """Ink has run a little into the parchment, and is darkest where the pen stopped."""
    deep = shape(x, y) + 0.3 * (noise(x / 0.7 + 9, y / 0.7 + 9, 91) - 0.5)
    return INK, smooth(-0.22, 0.22, deep) * (0.82 + 0.18 * smooth(0.9, 0.2, deep))


def cut(x, y, shape):
    """A notch: its upper side lies in the shade, and light catches the edge below it."""
    inside, light = smooth(-0.15, 0.15, shape(x, y)), smooth(-0.2, 0.2, shape(x, y - 0.5))
    if inside <= 0:
        return (1, 1, 1), 0.5 * light
    dark = 0.5 + 0.4 * (1 - smooth(0, 0.9, shape(x, y - 0.55)))
    return blend((1, 1, 1), (0.05, 0.04, 0.03), inside), mix(0.5 * light, dark, inside)


def metal(x, y, shape):
    """Brass is let into the board: a seam around it and a shade below. An arrow has three slanted sides, a nail is round."""
    step = 0.12
    deep = shape(x, y)
    slope = (shape(x + step, y) - shape(x - step, y)) * 0.55 + shape(x, y + step) - shape(x, y - step)
    steep = 1.3 if shape is triangle else 1.5 * (1 - smooth(0.35, 2, deep))
    tone = 2.6 - 0.3 * y + slope / (2 * step) * steep
    body = smooth(-0.12, 0.12, deep)
    shade = max(0.65 * smooth(-0.6, -0.1, deep), 0.8 * smooth(-0.9, 0.5, shape(x - 0.2, y - 0.6)))
    whole = body + shade * (1 - body)
    return blend(WOOD[0], tone_of(BRASS, tone), body / max(whole, 0.001)), whole


def head(x, y):
    """Of a nail."""
    return 2.05 - math.hypot(x, y)


def marks():
    sheet = Sheet(MARK, 6 * MARK, MARK_FINE)
    shapes = ((metal, triangle), (metal, head), (cut, triangle), (cut, diamond), (written, triangle), (written, diamond))
    for number, (paint, shape) in enumerate(shapes):
        part = sheet.part(f'{paint.__name__} {shape.__name__}', 0, number * MARK, MARK, MARK)
        for row in range(part.rows):
            for column in range(part.columns):
                result, opacity = paint(part.at(column) - MARK / 2, part.at(row) - MARK / 2, shape)
                part.put(column, row, result, opacity)
    sheet.image.save(PICTURES / 'sNovaMark.png', optimize=True)


def main():
    marks()
    sheet = Sheet(WIDTH, 3 * HEIGHT, FINE)
    for number, paint in enumerate((wood, stone, paper)):
        part = sheet.part(paint.__name__, 0, number * HEIGHT, WIDTH, HEIGHT)
        for row in range(part.rows):
            for column in range(part.columns):
                part.put(column, row, paint(part.at(column), part.at(row)))
    sheet.image.convert('RGB').save(PICTURES / 'sNovaWritten.png', optimize=True)


if __name__ == '__main__':
    main()
