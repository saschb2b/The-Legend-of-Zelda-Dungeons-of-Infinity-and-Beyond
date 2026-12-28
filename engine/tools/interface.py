#!/usr/bin/env python3
"""Makes sNovaHeart in game/pictures/, with which game/scripts/NovaUI.gml draws hearts of glass: red is the distance to the edge, green the light
on it, blue how much of it lies below. The letters of the interface come from letters.py.

  engine/tools/interface.py
"""
import math

from PIL import Image, ImageDraw

from letters import FINER, PICTURES, distances

# --- The heart

HEART = 48  # pixels


def heart():
    side = HEART * FINER
    large = Image.new('L', (side, side))
    draw = ImageDraw.Draw(large)
    unit = side / 48
    for x in (15.2, 32.8):
        draw.ellipse([unit * value for value in (x - 10.4, 5.6, x + 10.4, 26.4)], fill=255)
    # From the sides of both circles down to the tip, a little curved
    right = [(43.1 - 19.1 * t, 17.0 + 26.0 * t ** 0.86) for t in (step / 24 for step in range(25))]
    draw.polygon([(unit * x, unit * y) for x, y in [(24, 11.5), *right, *((48 - x, y) for x, y in reversed(right))]], fill=255)
    values = large.tobytes()
    into = [[math.sqrt(value) for value in row] for row in distances([value < 128 for value in values], side, side)]
    out = [[math.sqrt(value) for value in row] for row in distances([value >= 128 for value in values], side, side)]
    dome = [[1 - (1 - min(1, into[y][x] / unit / 9)) ** 2 for x in range(side)] for y in range(side)]
    rows = [sum(value >= 128 for value in values[y * side:(y + 1) * side]) for y in range(side)]
    distance, light, below = [], [], []
    for y in range(side):
        under = sum(rows[y:]) / sum(rows)
        for x in range(side):
            inside = values[y * side + x] >= 128
            far = into[y][x] - 0.5 if inside else 0.5 - out[y][x]
            distance.append(round(255 * max(0, min(1, 0.5 + far / unit / 10))))
            slope_x = dome[y][min(x + 2, side - 1)] - dome[y][max(x - 2, 0)]
            slope_y = dome[min(y + 2, side - 1)][x] - dome[max(y - 2, 0)][x]
            lit = 0.42 + 1.5 * (slope_x * 0.6 + slope_y * 0.8)
            u, v = x / unit, y / unit
            spot = max(0, 1 - math.hypot((u - 14.5) + (v - 13) * 0.55, (v - 13) * 1.35 - (u - 14.5) * 0.35) / 6.2)
            back = max(0, 1 - math.hypot((u - 32) / 9, (v - 27) / 7))
            light.append(round(255 * max(0, min(1, lit + 1.1 * spot ** 0.7 + 0.28 * back))) if inside or out[y][x] < 3 * unit else 0)
            below.append(round(255 * under))
    channels = []
    for data in (distance, light, below):
        channel = Image.new('L', (side, side))
        channel.putdata(data)
        channels.append(channel.resize((HEART, HEART), Image.BOX))
    Image.merge('RGBA', (*channels, Image.new('L', (HEART, HEART), 255))).save(PICTURES / 'sNovaHeart.png', optimize=True)


if __name__ == '__main__':
    heart()
