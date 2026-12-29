"""The bird of green stone that crouches in the ruins (8:16): shoulders drawn up over its head, pale brows over eyes of violet glass, a long beak with a pale ridge, spotted thighs, a pale claw where
each wing ends, and wings that lie around it in three steps down to its tail. It sits on a dark block (models_ruins.cpp).

What one sees from above is the leaning relief this view had first (models_ruins.cpp), stood up: the numbers are the column and the row of the drawing, and how far something stands out. All that is laid
by hand. The wings around its back are new, one closed skin behind it.

  blender -b --factory-startup -t 4 -P engine/tools/models/owl.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403
from skin import *  # noqa: E402,F403

HALVES = 1  # Rods go from one side to the other.
PALE, STONE, GLASS, BLACK = range(4)
FOOT_HIGH = 0  # The view lifts it onto its block.
STAND = standing((31.4, 30.6), (24, 29.2), (16, 27.6), (8, 27), (-1, 26.6), at=1, foot=FOOT_HIGH)


def right(*knots):
    """(column, row, out, half its thickness) of the left half, as places of the right one"""
    return [(16 - x, *rest) for x, *rest in knots]


def across(*knots):
    """The same from one side to the other"""
    half = right(*knots)
    return [(-x, *rest) for x, *rest in half[:-1]] + half[::-1]


def dots(*places, times=1):
    return softened([(16 - x, row) for x, row in places], times)


BODY = softened(round_it([(13.4, 30.6), (5.6, 30.2), (2.2, 29.9), (1.7, 25), (0.7, 20), (0.8, 6), (4, 1.4), (9, 0.4)]))  # broad where it sits

# --- The skin: its wings and its back --------------------------------------------------------------------------------

# The steps of its wings: the row each begins in, the one it ends in, how far its edge stands out there, how long its feathers are, and how many lie around it
STEPS = {'shoulder': (-2, 6.9, 1.4, 0.0, 9), 'wing': (4, 12.6, 1.5, 1.6, 9), 'low wing': (9, 19.6, 1.5, 2.0, 9), 'tail': (16, 40, 1.1, 0.0, 11)}


def back(p):
    """How far behind its face: there its back begins as wide as that, and then gets rounder"""
    return ease(0.5, -8, STAND.flat(p)[:, 2])


def core(p):
    q = raised(p, FOOT_HIGH)
    return rounded(outline(np.column_stack([q[:, 0], 28.7 - 0.559 * q[:, 2]]), BODY) + 0.4 + 2.2 * back(p), 8.6 - q[:, 1], 8)


def step(name):
    """One of them: it comes out from under the one above, and its feathers end in round tips. From the front none of them shows beside what is drawn."""
    first, last, out, long, count = STEPS[name]

    def far(p):
        q = raised(p, FOOT_HIGH)
        row = 28.7 - 0.559 * q[:, 2]
        around = np.arctan2(q[:, 0] / 12, (18 - q[:, 1]) / 9.5)
        tips = np.abs(np.sin(count * around / 2))
        down = np.clip((row - first) / (last - first), 0, 1)
        edge = core(p) - 0.1 - (0.15 + out * down + 0.3 * (tips - 0.6) * down) * back(p)
        return np.maximum(np.maximum(rounded(edge, row - last + long * (1 - tips), 0.5), first - row), STAND.flat(p)[:, 2] + 0.2)
    return far


# Each with its paint, how dark it is, and how much it counts
SKIN = {'core': (lambda p: np.maximum(core(p), STAND.flat(p)[:, 2] + 0.2), STONE, 1.0, 0.5), **{name: (step(name), STONE, 0.3, 1) for name in STEPS}}
FAR_WORTH = {'core': 0.3, 'shoulder': 1, 'wing': 1, 'low wing': 1, 'tail': 0.6}

# --- What one sees from above, laid by hand --------------------------------------------------------------------------

GROUND = [(-12.6, 13), (12.6, 13), (13, 27.8), (-13, 27.8)]  # aside and south: what it is cast on, low and dark
FACE_LINE, KNOB = softened(round_it([(7.6, 13), (7.4, 5)])), softened(round_it([(14.2, 12.4), (13.8, 8.4), (12, 6.4), (14, 4.8)]))
BEAK, BREAST = softened(round_it([(15.4, 24.6), (14.2, 22), (12.9, 19), (13.1, 16.8), (14.7, 14.6), (14.9, 12.2)])), softened(round_it([(13.4, 25.6), (12, 22.6), (8.2, 18), (8.6, 15.8), (11, 14.8)]))  # what is dark behind it
WING = dots((4.2, 24.6), (2, 20.6), (1, 16.6), (3.4, 13.4), (5.6, 14.6), (8.8, 18), (13.2, 22.6), (13.4, 24.4), (9, 25.6))
SPOTTED = dots((5, 23.8), (3.8, 20.4), (6.6, 16.8), (12.8, 23), (12.4, 24), (8.6, 24.8))
FOOT = [(16 - x, row) for x, row in ((7.2, 30.4), (7.2, 28.2), (7.8, 27.6), (12.2, 27.6), (12.8, 28.2), (12.8, 30.4), (12.2, 31), (7.8, 31))]
SOCKET, INNER = dots((8.2, 13), (8, 9), (13.6, 9), (13.6, 13)), dots((9.6, 12.2), (9.6, 9.8), (12.4, 9.8), (12.4, 12.2))
HOOD = across((7, 2.2, 1.2, 1.2), (12, 1.6, 2, 1.4), (16, 1.55, 2.1, 1.4))  # its hunched back, light where it bulges most, and a round shoulder at each end of it
EDGE, SIDE = across((8, 3.3, 1.8, 0.6), (12, 3.1, 2.4, 0.67), (16, 3, 2.6, 0.7)), right((2, 6.6, 0.8, 0.9), (1.7, 10.4, 1, 1), (2.4, 13.4, 1.2, 0.9))
BROW, RIDGE = right((8, 9.8, 3.7, 0.5), (9.6, 8.5, 4.4, 0.8), (12.4, 8.5, 4.6, 0.8), (13.8, 9.6, 4.2, 0.45)), right((16, 13, 5, 0.4), (16, 17.4, 6.4, 0.9), (16, 21.6, 5, 0.35))
CLAW = right((1.4, 17.6, 3, 0.8), (3.2, 18.8, 3.8, 1), (5.2, 16.8, 4.1, 0.9), (4.8, 13.8, 3.3, 0.6))
TOES = [right((x, 24.8, 3.3, 0.7), (x, 27, 4.7, 0.95), (x, 28.8, 4.3, 0.6)) for x in (8.3, 10, 11.7)]
SPOTS = [(6.4, 18.8), (8.4, 19.6), (5.2, 20.6), (7.2, 21.2), (9.4, 21.6), (6, 23), (8.2, 23.4), (10.6, 23)]


def laid(fine):
    """(name, paint, how dark, its shapes). What comes later lies on what comes before."""
    there = STAND.there

    def plate_of(line, near, far, *how):
        return slab(there, few(line, near if fine else far), *how, fine=fine)
    spots = [(16 - x, row, out + 0.03) for (x, row), out in zip(SPOTS, risen(SPOTTED, [(16 - x, row) for x, row in SPOTS], 4, 0.6))]
    return [('ground', STONE, 1, [slab(np.asarray, cornered(GROUND, 2, 3 if fine else 2), 0, 3.4, 0.9, fine=fine, sides=True)]), ('body', STONE, 1, closed(fine, plate_of(BODY, 0.05, 0.6, -1.4, 0.6, 1))), ('hood', PALE, 0.47, [tube(there, HOOD, 10, 3)] if fine else rods(fine, there, HOOD)), ('edge', STONE, 0, rods(fine, there, EDGE)),
            ('shoulders', PALE, 0.47, both(closed(fine, *lens(fine, there, (10.8, 3.9, 1), (3, 2.3, 1.9), 20), -1))), ('sides', STONE, 0, both(rods(fine, there, SIDE, more=0.1))), ('face', STONE, 1, [plate_of(FACE_LINE, 0.08, 0.4, -0.5, 2.4, 1, 1)]), ('knob', STONE, 0, [plate_of(KNOB, 0.1, 0.5, 1.4, 4, 0.7, 0.4)]),
            ('light', PALE, 0.47, lens(fine, there, (0, 5.7, 4.2), (1.4, 0.9, 0.7), 14)), ('sockets', BLACK, 0, both([plate_of(SOCKET, 0.12, 0.6, 1.5, 3.6, 0.4)])), ('glass', GLASS, 1, both([plate_of(INNER, 0.12, 0.6, 3, 4, 0.3)])), ('gleams', GLASS, 0, both(lens(fine, there, (5, 10.5, 4.06), (1.1, 0.8, 0.5), 14))),
            ('brows', PALE, 0, both([tube(there, BROW, 7, 3)] if fine else rods(fine, there, BROW))), ('breast', BLACK, 0, [plate_of(BREAST, 0.15, 0.5, 0, 1.2, 0.3)]), ('beak', PALE, 0.47, [plate_of(BEAK, 0.1, 0.35, 0.6, 4.6, 1.5, 1)]), ('ridge', PALE, 0, [tube(there, RIDGE, 8, 2)] if fine else rods(fine, there, RIDGE)),
            ('wings', STONE, 0, both([plate_of(WING, 0.12, 0.4, -0.6, 3, 1.2, 0.9)])), ('spotted', PALE, 0.47, both([plate_of(SPOTTED, 0.08, 0.4, 2, 4, 0.7, 0.6)])), ('spots', STONE, 1, both([dome(there, spot, (0.66, 0.66, 0.35), (0, 50, 90), 8) if fine else dome(there, spot, (0.74, 0.74, 0.3), (0, 90), 4) for spot in spots])),
            ('claws', PALE, 0, both([tube(there, CLAW, 7, 3)] if fine else rods(fine, there, CLAW))), ('feet', STONE, 0, both([slab(there, FOOT if fine else FOOT[::2], -1, 4.1, 0.8, fine=fine)])), ('toes', PALE, 0.47, both([tube(there, line, 6, 1, ends=1) for line in TOES] if fine else rods(fine, there, *TOES, more=0.1, far=3)))]


def tones(names, dark):
    def tone(p, part):
        p = np.column_stack([np.abs(p[:, 0]), p[:, 1:]])
        out = dark[part]
        for number in np.unique(part):
            name, some = names[number], part == number
            if name in STEPS:  # Each step is dark under the one above, and its worn edge is light.
                r = raised(p[some], FOOT_HIGH)
                row = 28.7 - 0.559 * r[:, 2]
                first, last, _, long, count = STEPS[name]
                tips = np.abs(np.sin(count * np.arctan2(r[:, 0] / 12, (18 - r[:, 1]) / 9.5) / 2))
                out[some] = 0.75 + 0.25 * (1 - tips) if name == 'tail' else 0.85 - 0.85 * ease(first + 0.45 * (last - first), last, row + long * (1 - tips)) + 0.25 * (1 - tips)
        return out
    return tone


def build(figure, fine, faces, step_wide, **how):
    parts = SKIN if fine else {name: (*SKIN[name][:3], much) for name, much in FAR_WORTH.items()}
    carve(figure, parts, laid(fine), tones, ((0, 2, FOOT_HIGH - 0.6), (16.4, 34.5, 38)), faces, step_wide, STAND, foot=FOOT_HIGH, lit={'ground': 0.95, 'body': 0.85, 'spots': 0.8, 'sides': 0.9, 'brows': 0.9, 'claws': 0.9, 'hood': 0.9, 'shoulders': 0.9}, **how)


LEVELS = [(True, 640, 0.27, {}), (False, 90, 0.34, {'fold': 0.35, 'turn': 0.25, 'shape': 0.2, 'limit': 400.0, 'counts': (1, 0.06, 0.05)})]

if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    figure = Figure('owl', halves=HALVES)
    for fine, faces, step_wide, how in LEVELS:
        build(figure, fine, faces, step_wide, **how)
    size = write(out / 'ruins/owl.glb', figure.grades, figure.views, __file__)
    figure.say(f'{size} bytes')
