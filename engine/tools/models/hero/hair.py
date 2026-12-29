"""Hair as thick locks that follow the skull and leave the face free. Places as in head.py: the head is 1 high."""
import math

import numpy as np

from sculpt import ball, both, chain, near, skin, within
from ways import between, unit, vec

MIDDLE, SKULL = vec(0, 0.078, 0.600), vec(0.366, 0.412, 0.400)


def on(around, high, lift=0.0):
    """A place over the skull. `around`: 0 in front, 90 at her left ear, 180 behind. `high`: 0 at the middle of the skull, 90 on top (degrees). `lift`: how far over it."""
    a, h = math.radians(around), math.radians(high)
    d = vec(math.sin(a) * math.cos(h), -math.cos(a) * math.cos(h), math.sin(h))
    return MIDDLE + SKULL * d + unit(d / SKULL) * lift


def lock(points, wide, thin=0.45, steps=14, out=None, k=0.030, point=0.010):
    """A lock along some places, `wide` (half) at each of them, running into a point. `out`: from which middle it lies away; it is flat against that."""
    line = between(points, steps)
    t = np.linspace(0, len(wide) - 1, steps)
    r = np.maximum(np.interp(t, np.arange(len(wide)), wide), point)
    away = MIDDLE if out is None else vec(*out)
    over = [unit((line[i] + line[i + 1]) / 2 - away) for i in range(steps - 1)]
    return chain(line, r, k, thin, over)


def cap(line, thick=0.045):
    """Hair close to the skull above a line: pairs (around, z) from in front to behind."""
    arounds, heights = np.array(line).T

    def above(p):
        a = np.abs(np.degrees(np.arctan2(p[:, 0], -(p[:, 1] - MIDDLE[1]))))
        return (np.interp(a, arounds, heights) - p[:, 2]) * 0.8
    round_ = both(0.10, ball(MIDDLE, SKULL + thick), ball((0, 0.17, 0.40), (0.25, 0.26, 0.22)))
    return within(0.03, round_, above)


def plait(points, thick, turns, over=(0, 1, 0), only=(0, 1, 2)):
    """Three strands laid over each other: lobes that lie to the left and to the right in turn. `only`: some of the strands."""
    line = between(points, turns + 1)
    lobes = []
    for i in range(turns):
        if i % 3 not in only:
            continue
        a, b = line[i], line[i + 1]
        way = unit(b - a)
        r = np.interp(i / max(turns - 1, 1), np.linspace(0, 1, len(thick)), thick)
        up = unit(vec(*over) - way * (vec(*over) @ way))
        beside = np.cross(way, up) * (1 if i % 2 else -1)
        middle = (a + b) / 2 + beside * r * 0.42
        ahead = unit(way * 0.80 - beside * 0.62)
        ways = np.stack([np.cross(ahead, up), up, ahead], axis=1)
        lobes.append(near(ball(middle, (r * 0.66, r * 0.78, max(np.linalg.norm(b - a) * 1.05, r * 1.0)), ways), middle, r * 2.2))
    return both(0.012, *lobes)


def surface(shape, low, high, each, matter):
    """To be made by `sculpt.worked`."""
    def job():
        places, triangles, normals = skin(shape, low, high, each)
        return [(places, triangles, normals, np.full(len(triangles), matter))]
    return job
