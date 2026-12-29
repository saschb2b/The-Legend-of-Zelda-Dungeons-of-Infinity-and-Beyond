#!/usr/bin/env python3
"""Paint the arcade ice. The top half of the sheet lies below the eye, the bottom half above it."""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parents[2] / 'game/pictures'
R = random.Random(7)
S = 10
SIZE = 60 * S, 31 * S


def at(x, y):
    return round((x + 30) * S), round((y + 15.5) * S)


def spot(pen, x, y, radius, colour, **more):
    pen.ellipse([at(x - radius, y - radius), at(x + radius, y + radius)], colour, **more)


def cloud(w, h):
    image = Image.new('L', (w, h))
    image.putdata([R.randrange(256) for _ in range(w * h)])
    return image.resize(SIZE, Image.Resampling.BICUBIC)


def carp(deep):
    fish = Image.new('RGBA', SIZE)
    pen = ImageDraw.Draw(fish)

    def point(u, v):
        return at(-4 + 0.974 * u + 0.225 * v, 6.9 - 0.225 * u + 0.974 * v)

    def fin(points, rays):
        pen.polygon([point(*p) for p in points], '#b45d32')
        for a, b in rays:
            pen.line([point(*a), point(*b)], '#e88f49', 2)

    fin([(-7, 0), (-13, -5), (-11, -1), (-11, 0), (-12, 4), (-7, 1)],
        [((-7, 0), (-11 - abs(i) / 4, i)) for i in range(-4, 4)])
    fin([(-5, -1), (-3, -4.8), (2, -5.3), (4, -2)], [((i, -1), (i, -4.7)) for i in range(-3, 3)])
    fin([(-2, 1), (1, 6.3), (3.4, 6), (2.5, 2)], [((i, 2), (i + 2, 5.8)) for i in range(-1, 2)])
    skin = Image.new('RGBA', SIZE, '#ec7a29')
    scales = ImageDraw.Draw(skin)
    for row in range(-4, 4):
        for column in range(-9, 5):
            u = column * 1.18 + 0.55 * (row % 2)
            x, y = point(u, row)
            tone = '#ffc890' if row >= 2 else '#ee7625'
            if (u + 3) ** 2 + (row + 2.2) ** 2 < 7 or (u - 3) ** 2 + row ** 2 < 2:
                tone = '#ffeacd'
            if R.random() < 0.10:
                tone = '#493241'
            scales.ellipse((x - 7, y - 6, x + 7, y + 6), tone, '#99562d', 1)
    mask = Image.new('L', SIZE)
    outline = [point(u, side * (0.55 * (1 - t) + 4.5 * t ** 0.72 * math.sqrt(1 - t ** 3.6)) - 0.012 * (u + 1) ** 2)
               for side in (-1, 1) for i in range(101) for t in [(i if side == 1 else 100 - i) / 100] for u in [t * 17 - 8.6]]
    ImageDraw.Draw(mask).polygon(outline, 255)
    fish.paste(skin, mask=mask)
    pen.line([point(3, -2.7), point(3.9, -1), point(3.6, 1), point(2.6, 2)], '#7e492e', 3)
    pen.line([point(6.6, 0.9), point(8, 0.35)], '#733927', 3)
    fin([(-0.8, 0.7), (1.1, 2.7), (3.4, 1.8)], [((0, 1), (2, 2))])
    shadow = Image.new('RGB', SIZE, '#0f4962')
    deep.paste(shadow, (0, 14), fish.getchannel('A').filter(ImageFilter.GaussianBlur(9)).point(lambda a: a * 0.7))
    deep.paste(fish.filter(ImageFilter.GaussianBlur(1.5)), mask=fish.getchannel('A').point(lambda a: a * 0.89))
    spot(ImageDraw.Draw(deep), 0.7, 4.7, 1.65, '#452c32')
    spot(ImageDraw.Draw(deep), 0.7, 4.7, 1.42, '#fff1db')


def slab():
    deep = Image.composite(Image.new('RGB', SIZE, '#338dbe'), Image.new('RGB', SIZE, '#123e73'), cloud(7, 5))
    light = Image.new('L', SIZE)
    ImageDraw.Draw(light).ellipse((115, 36, 485, 274), 188)
    deep.paste('#20c1e3', (0, 0, *SIZE), light.filter(ImageFilter.GaussianBlur(75)))
    carp(deep)
    top = Image.new('RGBA', SIZE)
    pen = ImageDraw.Draw(top)
    for _ in range(53):
        x, y = R.uniform(-28, 28), R.uniform(-14, 14)
        for j in range(R.randint(1, 3)):
            spot(pen, x + j * 0.15, y + j * 0.53, R.uniform(0.16, 0.43), (222, 243, 255, 24), outline=(222, 243, 255, 130 - j * 29))
    for x, y, heading, count in [(-30, -10, 0.38, 11), (30, 13, 3.8, 12), (13, -16, 2.2, 8), (-9, 16, 5.6, 6)]:
        points = [(x, y)]
        for _ in range(count):
            heading += R.gauss(0, 0.4)
            x, y = x + 2 * math.cos(heading), y + 2 * math.sin(heading)
            points.append((x, y))
        for width, alpha, off in [(14, 22, 1.1), (8, 47, 0.5), (2, 158, 0)]:
            pen.line([at(x, y + off) for x, y in points], (215, 240, 255, alpha), width)
    for _ in range(38):
        x, y = at(R.uniform(-25, 25), R.uniform(-13, 13))
        r, a = R.randint(130, 500), R.randrange(360)
        x, y = x - r * math.cos(math.radians(a)), y - r * math.sin(math.radians(a))
        pen.arc((x - r, y - r, x + r, y + r), a - 11, a + 11, (204, 246, 255, 46))
    fine, broad = cloud(290, 155), cloud(30, 16)
    for y in range(SIZE[1]):
        for x in range(SIZE[0]):
            edge = min(x, y, SIZE[0] - x, SIZE[1] - y) + 0.11 * (broad.getpixel((x, y)) - 128)
            if edge < 36:
                pen.point((x, y), (213, 239, 251, int(min(1, (36 - edge) / 36) ** 2 * (90 + fine.getpixel((x, y)) * 0.6))))
    sheet = Image.new('RGBA', (SIZE[0], SIZE[1] * 2))
    sheet.paste(deep, (0, 0))
    sheet.paste(top, (0, SIZE[1]))
    sheet.save(OUT / 'sNovaIce_Slab.png')
    deep.paste(top, mask=top)
    return deep


def case(ice, scale, name):
    frame = Image.new('RGBA', (72 * scale, 50 * scale))
    pen = ImageDraw.Draw(frame)

    def box(x, y, w, h, colour):
        pen.rectangle((x * scale, y * scale, (x + w) * scale - 1, (y + h) * scale - 1), colour)

    box(1, 1, 70, 49, '#253067')
    box(1, 1, 70, 39, '#e2c6a9')
    box(4, 3, 64, 34, '#986639')
    box(5, 4, 62, 33, '#282944')
    for x, colour in [(2, '#1f9a49'), (65, '#bc3138')]:
        box(x, 16, 5, 9, colour)
    frame.paste(ice.resize((60 * scale, 31 * scale), Image.Resampling.LANCZOS), (6 * scale, 5 * scale))
    for x in (0, 67):
        box(x, 39, 5, 11, '#9e6935')
        for y in (0, 36):
            box(x, y, 5, 5, '#d79c49')
            box(x + 2, y + 2, 1, 1, '#fff4ab')
    for x in range(8, 65, 5):
        box(x, 42, 2, 2, '#ffe29b')
        for j in range(5):
            box(x - j // 2, 45 + j, 2, 1, '#a3a8d1')
    frame.save(OUT / f'sNovaIce_{name}.png')


if __name__ == '__main__':
    ice = slab()
    case(ice, 1, 'Table')
    case(ice, 3, 'Large')
