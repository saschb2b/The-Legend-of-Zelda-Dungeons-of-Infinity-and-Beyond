#!/usr/bin/env python3
"""Paint the arcade ice. The top half of the sheet lies below the eye, the bottom half above it."""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parents[2] / 'game/pictures'
R = random.Random(7)
S = 16
SIZE = 60 * S, 31 * S


def at(x, y):
    return round((x + 30) * S), round((y + 15.5) * S)


def spot(pen, x, y, radius, colour, **more):
    pen.ellipse([at(x - radius, y - radius), at(x + radius, y + radius)], colour, **more)


def cloud(w, h):
    image = Image.new('L', (w, h))
    image.putdata([R.randrange(256) for _ in range(w * h)])
    return image.resize(SIZE, Image.Resampling.BICUBIC)


def smooth(a, b, t):
    t = min(1, max(0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


def carp(deep):
    """The fins, then the scales, gill and eye. Leave the pupil to the player."""
    def tint(a, b, part):
        return tuple(x + (y - x) * part for x, y in zip(a, b))

    def times(rgb, scale):
        return tuple(c * scale for c in rgb)

    shadow = Image.new('L', SIZE)
    ImageDraw.Draw(shadow).ellipse([at(-14, 7.5), at(4, 14.5)], 108)
    deep.paste('#0a365f', (0, 0, *SIZE), shadow.filter(ImageFilter.GaussianBlur(2.2 * S)))
    for y in range(at(0, -1)[1], SIZE[1]):
        for x in range(at(-19, 0)[0], at(6, 0)[0]):
            dx, dy = x / S - 26, y / S - 22.4
            u = dx * 0.97437 - dy * 0.22495
            v = dx * 0.22495 + dy * 0.97437 + 0.012 * (u + 1) ** 2 - 0.3
            along = (u + 8.6) / 17
            inside = 0 < along < 1
            belly = 4.5 * along ** 0.72 * math.sqrt(1 - along ** 3.6) + 0.55 * (1 - along) if inside else 0
            water = deep.getpixel((x, y))
            colour = water
            tail = -7.2 - u
            fork = 6 - 2.7 * math.exp(-(v / 1.5) ** 2) - 0.09 * v * v
            if -1.2 < tail < fork and abs(v) < 0.75 + 0.92 * max(tail, 0):
                rays = math.sin(math.atan2(v, u + 9.4) * 26)
                colour = tint(colour, times((255, 131, 43), 0.78 + 0.29 * rays), 0.92)
            back = abs(u + 0.4) < 4.6 and -belly - 2.6 * math.exp(-((u + 0.4) / 3.3) ** 4) < v < 0
            fu, fv = (u - 0.6) * 0.8 - (v - 4.6) * 0.6, (u - 0.6) * 0.6 + (v - 4.6) * 0.8
            fin = times((252, 134, 58), 0.76 + 0.30 * math.sin((u * 0.9 + v * 0.35) * 5))
            if back or math.hypot(fu / 1.5, fv / 3.1) < 1:
                colour = tint(colour, fin, 0.94)
            if inside and abs(v) < belly:
                row = math.floor(v / 1.02)
                scale = math.hypot(((u + 0.62 * (row % 2)) / 1.24) % 1 - 0.75, (v / 1.02) % 1 - 0.5)
                white = abs(u + 2.9 + 0.85 * v + 0.49 * math.sin(v * 2.6)) < 1.5 or (u - 2) ** 2 + (v + 1.4) ** 2 < 2.6
                dark = (u + 5.3) ** 2 + (v - 0.1) ** 2 < 0.92 or (u + 0.5) ** 2 + (v + 1.6) ** 2 < 0.81
                skin = (37, 29, 48) if dark else (254, 241, 220) if white else (255, 106, 20)
                skin = times(skin, (0.60 + 0.52 * smooth(0.65, 0.28, scale)) * (0.73 + 0.39 * smooth(3.6, -2.6, v)))
                if u > 4.3:
                    skin = tint(skin, (249, 109, 29), 0.74)
                skin = tint(skin, (255, 216, 170), smooth(1, 3.8, v) * 0.62)
                if u > 2.5 and abs(math.hypot(u - 0.9, v * 0.92) - 3) < 0.16 or u > 6.3 and abs(v - 1.15 + 0.35 * (u - 7.6)) < 0.15:
                    skin = times(skin, 0.39)
                colour = tint(colour, skin, 0.96)
            pu, pv = (u - 1.6) * 0.92 + (v - 1.5) * 0.39, -(u - 1.6) * 0.39 + (v - 1.5) * 0.92
            if math.hypot(pu / 2.3, pv / 1.05) < 1:
                colour = times(fin, 1.1)
            if colour != water:
                deep.putpixel((x, y), tuple(round(c) for c in tint(colour, water, 0.26)))
    spot(ImageDraw.Draw(deep), 0.7, 4.7, 1.74, '#371D1C')
    spot(ImageDraw.Draw(deep), 0.7, 4.7, 1.42, '#fff5e3')


def slab():
    deep = Image.composite(Image.new('RGB', SIZE, '#2b94bf'), Image.new('RGB', SIZE, '#0d3a73'), cloud(7, 5))
    light = Image.new('L', SIZE)
    ImageDraw.Draw(light).ellipse((at(-18, -12), at(18, 12)), 155)
    deep.paste('#10b4d7', (0, 0, *SIZE), light.filter(ImageFilter.GaussianBlur(7 * S)))
    carp(deep)
    top = Image.new('RGBA', SIZE)
    pen = ImageDraw.Draw(top)
    for x, y, r in [(-8.1, 6.7, 0.37), (-7.9, 7.4, 0.24), (-4.2, 5.2, 0.26), (-1, 8.2, 0.38), (1.2, 7.2, 0.19)]:
        spot(pen, x, y, r, (212, 244, 255, 25), outline=(222, 251, 255, 155), width=2)
        spot(pen, x - r * 0.36, y - r * 0.36, r * 0.25, (255, 255, 255, 205))
    pen.arc([at(-25, -12), at(7, 8)], 24, 127, (205, 244, 255, 98), width=2)
    pen.arc([at(-23, 3), at(14, 36)], 205, 263, (205, 244, 255, 93), width=2)
    for _ in range(53):
        x, y = R.uniform(-28, 28), R.uniform(-14, 14)
        for j in range(R.randint(1, 3)):
            spot(pen, x + j * 0.15, y + j * 0.53, R.uniform(0.16, 0.43), (222, 243, 255, 24), outline=(222, 243, 255, 130 - j * 29))
    for points in [
        [(-30, -10), (-26, -8), (-23, -5), (-20, -4), (-16, -4.4), (-13, -7), (-10, -11), (-8, -12)],
        [(29, 14), (26, 13), (24, 10), (23, 6), (19, 2), (19, -1), (21, -6), (19, -10)],
        [(12, -16), (11, -13), (8, -11), (7, -9), (3, -8), (1, -6)],
        [(-10, 16), (-9, 14), (-7, 13), (-6, 11)],
    ]:
        for width, alpha, off in [(22, 38, 1.1), (13, 69, 0.5), (4, 191, 0)]:
            pen.line([at(x, y + off) for x, y in points], (215, 240, 255, alpha), width)
    for _ in range(38):
        x, y = at(R.uniform(-25, 25), R.uniform(-13, 13))
        r, a = R.randint(130, 500), R.randrange(360)
        x, y = x - r * math.cos(math.radians(a)), y - r * math.sin(math.radians(a))
        pen.arc((x - r, y - r, x + r, y + r), a - 11, a + 11, (204, 246, 255, 46))
    fine, broad = cloud(290, 155), cloud(30, 16)
    for y in range(SIZE[1]):
        for x in range(SIZE[0]):
            edge = min(x, y, SIZE[0] - x, SIZE[1] - y) + 0.18 * (broad.getpixel((x, y)) - 128)
            if edge < 4.5 * S:
                pen.point((x, y), (213, 239, 251, int(smooth(4.5 * S, 0, edge) * (135 + fine.getpixel((x, y)) * 0.47))))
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
