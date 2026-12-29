"""A hero in the large pixels of the game's flat view, as the engine draws him there: python flat.py OUT.png HERO MOVE[@VIEW],… [LARGE] [EYES]
EYES: which of the ways to mark the eyes (0 none, 1 what the engine has); more than one side by side: 0,1,2"""
import math
import sys

import cv2
import numpy as np

from bones import NAMES, corners, weights
from faces import FACES
from light_show import Light
from moves import Moves
from show import VIEWS
from ways import vec

SAMPLES = 4
FRAME = (-32, -46, 32, 18)
DARK, WHITE = np.array((.09, .06, .10)), np.array((.93, .88, .80))
# from the middle of the eye: right (outwards) and down, and the colour
EYES = [(), ((0, 0, DARK), (0, 1, DARK), (1, 0, WHITE), (1, 1, WHITE)), ((0, 0, DARK), (0, 1, DARK), (1, 1, WHITE)), ((0, 0, DARK), (1, 0, DARK), (0, 1, DARK), (1, 1, WHITE))]


def most_of(picture):
    """The colour that most of the samples of a pixel have, if at least half of them are his."""
    h, w = picture.shape[0] // SAMPLES, picture.shape[1] // SAMPLES
    s = picture.reshape(h, SAMPLES, w, SAMPLES, 4).transpose(0, 2, 1, 3, 4).reshape(h, w, SAMPLES * SAMPLES, 4)
    there, c = s[..., 3] > .5, np.floor(s[..., :3] * 31 + .5) / 31
    c = np.where(there[..., None], c, -9)
    apart = ((c[..., :, None, :] - c[..., None, :, :]) ** 2).sum(axis=-1)
    same = np.where(there, (apart <= .01).sum(axis=-1), 0)
    best = np.take_along_axis(c, same.argmax(axis=-1)[..., None, None], axis=2)[..., 0, :]
    is_there = there.sum(axis=-1) > 7.5
    return np.where(is_there[..., None], best, 0), is_there


def bordered(c, there):
    wide = cv2.dilate(there.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_CROSS, (3, 3))) > 0
    out = np.full(c.shape, (.46, .56, .60))
    out[wide] = (.09, .07, .10)
    out[there] = c[there]
    return out


def eyes_of(moves, hero, turns, places, view):
    """Where the eyes are in the picture, whether they look at us, and to which side."""
    head = NAMES.index('head')
    turned, down = (math.radians(v) for v in VIEWS[view])
    right, eye = vec(math.cos(turned), math.sin(turned), 0), vec(math.sin(turned) * math.cos(down), -math.cos(turned) * math.cos(down), math.sin(down))
    up = np.cross(eye, right)
    for at, way in moves.skeleton.eyes(FACES[hero]):
        at, way = turns[head] @ (at - moves.skeleton.at_rest[head]) + places[head], turns[head] @ way
        yield at @ right, -(at @ up) * 1.206, way @ eye, way @ right


if __name__ == '__main__':
    out, hero, names, *more = sys.argv[1:]
    large, ways = int(more[0]) if more else 6, [int(v) for v in (more[1] if len(more) > 1 else '1').split(',')]
    light, moves = Light(hero), Moves(hero)
    much = weights(moves.skeleton, light)
    light.wear(1, 1)
    row = []
    for asked in names.split(','):
        name, view = (asked + '@above').split('@')[:2]
        name, guard = (name + '+').split('+')[:2]
        turns, places, sizes, _ = moves.of(name)
        if guard:
            turns, places = moves.held(turns, places, guard)
        i = len(turns) // 3
        moved, turned = corners(light, much, moves.skeleton, turns[i], places[i], sizes[i])
        c, there = most_of(light.seen(view, SAMPLES, moved, turned, frame=FRAME, over=1, lines=False))
        column = []
        for way in ways:
            q = c.copy()
            for x, y, front, aside in eyes_of(moves, hero, turns[i], places[i], view):
                if front < .1:
                    continue
                u, v = int(np.floor(x - FRAME[0])), int(np.floor(y - FRAME[1])) - 1
                for across, down, colour in EYES[way]:
                    k = u + (across if aside > 0 else -across), v + down
                    if there[k[1], k[0]]:
                        q[k[1], k[0]] = colour
            column.append(cv2.resize(bordered(q, there)[14:52, 12:52], None, fx=large, fy=large, interpolation=cv2.INTER_NEAREST))
        row.append(np.vstack(column))
    cv2.imwrite(out, np.clip(np.hstack(row) * 255, 0, 255).astype(np.uint8)[..., ::-1])
