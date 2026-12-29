"""How the outline of a face looks from the game's camera, before anything is built: python outline.py OUT.png her|him [CASES.txt]
Above: from the game's camera, below: from the front. A lower face that only gets narrower is a wedge from above. CASES.txt: {'name': (rows(front=((height, change), ...), wide=..., power=...), pitch), ...}"""
import math
import sys

import cv2
import numpy as np
from scipy.interpolate import PchipInterpolator

import head

now = head.OUTLINE[sys.argv[2]]


def rows(front=None, wide=None, power=None):
    r = now.copy()
    for column, change in ((2, front), (1, wide), (5, power)):
        if change:
            r[:, column] += np.interp(r[:, 0], *zip(*change))
    return r


def points(r, pitch):
    """Places of the sections, turned by `pitch` (looking up is negative) and seen from the game's camera."""
    curves = PchipInterpolator(r[:, 0], r[:, 1:])
    out = []
    for z in np.linspace(0, .62, 120):
        w, front, c, back, n = curves(z)
        a = np.linspace(-math.pi / 2, math.pi / 2, 61)
        x, y = np.sign(np.sin(a)) * np.abs(np.sin(a)) ** (2 / n) * w, c - np.cos(a) ** (2 / n) * (c - front)
        t = math.radians(pitch)
        y2, z2 = y * math.cos(t) - (z - .3) * math.sin(t), (z - .3) * math.cos(t) + y * math.sin(t)
        out.append((x, z, z2, y2))
    return out


def seen(r, pitch, down, stretch):
    d = math.radians(down)
    return [np.column_stack([x, (z2 * math.cos(d) + y2 * math.sin(d)) * stretch]) for x, z, z2, y2 in points(r, pitch)]


ROUND = rows(front=((0, .056), (.10, .060), (.20, .042), (.32, 0), (.70, 0)), wide=((0, .006), (.05, .026), (.10, .038), (.18, .036), (.30, .010), (.40, 0), (.70, 0)), power=((0, .3), (.15, .6), (.26, .4), (.40, 0), (.70, 0)))  # `round` in head.py
CASES = eval(open(sys.argv[3]).read()) if len(sys.argv) > 3 else {'as measured from the front': (now, -17), 'round=1': (ROUND, -17)}
sheet = []
for name, (r, pitch) in CASES.items():
    cell = np.full((520, 300, 3), 255, np.uint8)
    for k, (down, stretch, y0) in enumerate(((56, 1.206, 140), (12, 1.0, 390))):
        mask = np.zeros((520, 300), np.uint8)
        for line in seen(r, pitch, down, stretch):
            q = np.round(np.column_stack([150 + line[:, 0] * 300, y0 - line[:, 1] * 300])).astype(int)
            cv2.fillPoly(mask, [q], 255)
        cell[mask > 0] = (150, 190, 225) if k == 0 else (190, 210, 230)
        for line in seen(r, pitch, down, stretch)[::19]:
            q = np.round(np.column_stack([150 + line[:, 0] * 300, y0 - line[:, 1] * 300])).astype(int)
            cv2.polylines(cell, [q], False, (90, 110, 150), 1)
        ys = np.flatnonzero(mask.any(axis=1))
        widths = [int(mask[y].astype(bool).sum()) for y in range(ys.max() - 3, ys.max() - 90, -10)]
        print(name, 'above' if k == 0 else 'front', widths)
    cv2.putText(cell, name, (6, 14), 0, .45, (0, 0, 0), 1)
    sheet.append(cell)
cv2.imwrite(sys.argv[1], np.hstack(sheet))
