"""What makes cloth and leather of a smooth form: folds with a firm edge, seams, stitches, and lines drawn on it with a brush."""
import math

import numpy as np

from sculpt import first, slopes
from ways import between, unit


def laid(shape, points, ways, count=14, out=2.5, reach=6.0):
    """Points of a line, laid down on a surface. `ways`: which way to go to meet it, one for all or one for each point."""
    line = between(points, count) if len(points) > 1 else np.asarray(points, float)
    ways = np.asarray(ways, float)
    ways = between(ways, count) if ways.ndim == 2 else np.tile(ways, (count, 1))
    ways = ways / np.linalg.norm(ways, axis=1, keepdims=True)
    on = first(shape, line - ways * out, ways, reach, 90)
    good = np.flatnonzero(np.abs(shape(on)) < .12)  # a line that runs past the shape ends where it leaves it
    if 0 < len(good) < count:
        on = on[good[np.abs(np.arange(count)[:, None] - good).argmin(axis=1)]]
    return on, ways


def folded(shape, folds):
    """Pressed-in folds: each is (places on the surface, how wide to each side, how deep). They run out at both ends. A negative depth raises them."""
    folds = [(np.asarray(line, float), wide, deep) for line, wide, deep in folds]

    def far(p):
        d = shape(p)
        for line, wide, deep in folds:
            middle = line.mean(axis=0)
            reach = np.linalg.norm(line - middle, axis=1).max() + wide
            near = np.flatnonzero((np.linalg.norm(p - middle, axis=1) < reach) & (np.abs(d) < wide * 2 + abs(deep)))
            if not len(near):
                continue
            q = p[near]
            best, at = np.full(len(near), 1e9), np.zeros(len(near))
            for i in range(len(line) - 1):
                a, along = line[i], line[i + 1] - line[i]
                t = np.clip((q - a) @ along / max(along @ along, 1e-12), 0, 1)
                s = np.linalg.norm(q - a - t[:, None] * along, axis=1)
                closer = s < best
                best[closer], at[closer] = s[closer], (i + t[closer]) / (len(line) - 1)
            taper = np.clip(np.sin(math.pi * np.clip(at, 0.02, 0.98)), 0, 1) ** 0.55
            d[near] = d[near] + deep * taper * np.clip(1 - best / (wide * (0.35 + 0.65 * taper)), 0, 1)
        return d
    return far


def stroke(cut, part, shape, points, ways, wide, matter, lift=0.03, count=18, out=2.5, reach=6.0):
    """A line drawn on a surface as with a brush. `wide`: half its width, from its beginning to its end."""
    on, ways = laid(shape, points, ways, count, out, reach)
    r = np.maximum(np.interp(np.linspace(0, 1, count), np.linspace(0, 1, len(wide)), wide), .004)
    beside = np.cross(np.gradient(on, axis=0), ways)
    beside /= np.maximum(np.linalg.norm(beside, axis=1, keepdims=True), 1e-9)
    rows = []
    for a in (-1, 0, 1):
        at = first(shape, on + beside * (a * r)[:, None] - ways * .8, ways, 1.8, 60)
        at = np.where((np.abs(shape(at)) < .12)[:, None], at, on)
        up = slopes(shape, at)
        rows.append(at + up / np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-9) * lift)
    places = np.array(rows).reshape(-1, 3)
    quads = np.array([(i * count + j, i * count + j + 1, (i + 1) * count + j + 1, (i + 1) * count + j) for i in range(2) for j in range(count - 1)])
    triangles = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
    a, b, c = (places[triangles[:, i]] for i in range(3))
    if np.sum(np.cross(b - a, c - a) * ways.mean(axis=0)) > 0:
        triangles = triangles[:, ::-1]
    normal = slopes(shape, places)
    cut.begin(part)
    cut.mesh(places, triangles, normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9), np.full(len(triangles), matter))


def stitches(cut, part, shape, points, ways, matter, each=.34, long=.62, wide=.045, across=False, lift=0.035, out=2.5, reach=6.0):
    """A row of stitches along a line; `across`: those that hold a patch, crosswise."""
    on, ways = laid(shape, points, ways, 60, out, reach)
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(on, axis=0), axis=1))])
    at = lambda s: np.array([np.interp(s, far, on[:, i]) for i in range(3)])
    way = lambda s: unit([np.interp(s, far, ways[:, i]) for i in range(3)])
    n = max(int(far[-1] / each), 1)
    for i in range(n):
        s = (i + .5) * far[-1] / n
        half = each * long / 2
        if across:
            beside = unit(np.cross(at(min(s + .1, far[-1])) - at(max(s - .1, 0)), way(s))) * half * 1.3
            line = [at(s) - beside, at(s), at(s) + beside]
        else:
            line = [at(max(s - half, 0)), at(s), at(min(s + half, far[-1]))]
        stroke(cut, part, shape, line, way(s), (wide * .7, wide, wide * .7), matter, lift, 4, .6, 1.6)


def round_limb(a, b, front, steps, r=2.0):
    """Places around a limb from `a` to `b`: steps of (how far along it, degrees from its front), and the ways back to its axis."""
    along = unit(b - a)
    front = unit(front - along * (front @ along))
    beside = np.cross(along, front)
    out = [(math.cos(math.radians(d)) * front + math.sin(math.radians(d)) * beside) for _, d in steps]
    return np.array([a + (b - a) * t + o * r for (t, _), o in zip(steps, out)]), -np.array(out)
