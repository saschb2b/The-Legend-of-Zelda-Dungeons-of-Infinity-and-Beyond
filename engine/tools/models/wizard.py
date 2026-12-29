"""The statue of the wizard in the fortress (fortress/wizard), both hands raised beside his head: hair in one round cap, heavy brows, a soft amber face with pale eyes and a red mouth, a white
collar, a dark robe that is closed all around and has a red cord along its hems. He stands on add_plinth.

What one sees from above is the leaning relief this view had first (models_fortress.cpp), stood up: the numbers are the column and the row of the drawing, and how far something stands out. All that is laid
by hand. The round back of his head and the bell of his robe with its folds are new, one closed skin behind it.

  blender -b --factory-startup -t 4 -P engine/tools/models/wizard.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403
from skin import *  # noqa: E402,F403

HALVES = 1  # Rods go from one side to the other.
HAIR, FACE, RED, FIRE, ROBE, NIGHT = range(6)
FOOT_HIGH = 3  # the plate he stands on

STAND = standing((29.2, 30.2), (24, 29.2), (16, 27.8), (8, 27.2), (-1, 26.8), at=4)
HANDS = standing((14, 27), (0, 26), at=2.6)


def right(*knots):
    """(column, row, out, half its thickness) of the left half, as places of the right one"""
    return [(16 - x, *rest) for x, *rest in knots]


def dots(*places):
    return softened([(16 - x, row) for x, row in places])


GROUND = [(-12, 14), (12, 14), (12, 29.3), (-12, 29.3)]  # aside and south: what he is cast on, low and dark

# --- The skin: his back ----------------------------------------------------------------------------------------------


def bell(p):
    """His robe, closed all around, wider and in deeper folds further down"""
    p = raised(p)
    low = np.clip((36 - p[:, 2]) / 33, 0, 1)
    y = p[:, 1] - 20 + 0.6 * low
    wide, deep = 6.8 + 4.2 * low ** 0.8, np.where(y > 0, 4.0 + 3 * low, 5.4 + 5.6 * low)
    fold = 1 + (0.015 + 0.055 * low) * np.cos(9 * np.arctan2(p[:, 0], -y)) * ease(3, -2, y)
    return only((np.hypot(p[:, 0] / wide, y / deep) / fold - 1) * np.minimum(wide, deep) * 0.9, p[:, 2] - 36.5, 5)


def hair(p):
    """Round behind his white crown: one head. From above it stays within what is drawn."""
    q = STAND.flat(p)
    return np.maximum(egg(raised(p), (0, 21.8, 39.8), (5.6, 7.8, 10.8), 2.2), q[:, 2] - np.interp(q[:, 1], (4.2, 6.5), (3.6, 0.8)))


# Each with its paint, how dark it is, and how much it counts
SKIN = {'hair': (hair, HAIR, 0.3, 1), 'robe': (bell, ROBE, 0.75, 0.9)}
FAR_WORTH = {'hair': 0.6, 'robe': 0.4}

# --- What one sees from above, laid by hand --------------------------------------------------------------------------

FRONT = softened(round_it([(8.6, 28.1), (5.4, 26.3), (4.4, 22), (5, 16), (7, 10), (10, 6)]))
SASH, SWELL = softened(round_it([(12.8, 26), (14.2, 21.6), (14.6, 17)])), softened(round_it([(13.8, 24.8), (15, 21.4)]))
SLEEVE, OPENING = dots((8, 8.4), (11.2, 12.4), (11, 17.4), (8.6, 21.8), (3, 21.4), (4.4, 15.4), (6.2, 10)), dots((4.2, 20.8), (5.2, 18.7), (8.3, 18.7), (7.5, 20.9))
HEAD = softened(round_it([(13, 13), (9.8, 9.6), (9.5, 5), (11.2, 2), (14, 0.4)]))  # the shade that his face lies in
FACE_LINE, MOUTH = softened(round_it([(15, 12.2), (12.4, 10.4), (10.7, 8.6), (11.2, 7.5), (13.6, 8)])), softened(round_it([(16, 11.9), (15, 11.2), (14.8, 9.8)]))
PANEL = right((10.8, 14.6, 3.6, 0.9), (10.5, 19.6, 4.4, 1.8), (11.2, 24.8, 3, 0.7))
FOLDS = right((10.6, 16, 0.3), (10.2, 17.4, 0.52), (10, 18.8, 0.65), (10.1, 20.2, 0.52), (10.4, 21.6, 0.3)), right((8.3, 10.6, 5, 0.35), (7.4, 13.8, 5.7, 0.8), (6.4, 17.6, 5, 0.3))  # the inner ones lie on his panels
CORDS = [right(*knots) for knots in (((7.2, 21, 3.2, 0.4), (8.8, 23.2, 4.4, 0.6), (10.4, 25.6, 4, 0.75)), ((13.5, 17.4, 5, 0.45), (13.2, 21.6, 5.7, 0.6), (10.4, 25.6, 4.1, 0.65)), ((7.4, 8.8, 3.2, 0.4), (5.2, 13.8, 4.2, 0.65), (3.4, 20.8, 3.9, 0.65)))]
ZIGZAG, MIDDLE = right((12.4, 13.4, 0.4), (13.6, 15, 0.55), (14.6, 16.8, 0.4)), [(-1.2, 14, 0.4), (0, 15.4, 0.55), (1.2, 14, 0.4)]
CHEEK, BROW = right((10.2, 4.6, 4.4, 0.35), (10.4, 6.8, 5, 0.6), (11.4, 8.4, 5.2, 0.7)), right((11, 3.9, 5.2, 0.55), (12.4, 5.9, 6.4, 1.1), (14.8, 5.1, 7.2, 0.6))
EYE, NOSE = right((13.2, 8.4, 6, 0.3), (14.7, 9, 6.6, 0.5)), right((16, 7.4, 5.8, 0.4), (16, 9.1, 7, 0.65))
LOCK, COLLAR = right((9.6, 8, 4.6, 0.35), (10.6, 9.9, 5.4, 0.7), (10, 11.8, 4.8, 0.35)), right((13, 12, 0.35), (14, 13, 0.5), (14.6, 14, 0.25))
ARM = right((5, 12.6, 1.4, 1), (4.4, 10.8, 1.9, 1.35), (4.3, 9, 1.7, 1.6))
FINGERS = [right(*knots) for knots in (((2.8, 8, 3, 1), (1.5, 5.8, 3.4, 0.95), (1.3, 3.2, 3, 0.35)), ((4, 7, 3.4, 1), (4.6, 4.2, 4, 0.95), (4.1, 1, 3.2, 0.3)), ((5.2, 7.8, 3.4, 1), (6.8, 5.4, 3.8, 0.95), (9.4, 3.9, 3, 0.3)))]
TIPS = [right(*knots) for knots in (((1.5, 5.4, 4.3, 0.3), (1.3, 4.2, 4, 0.42), (1.3, 2.7, 3.2, 0.16)), ((4.6, 4, 4.9, 0.3), (4.4, 2.6, 4.3, 0.42), (4, 0.6, 3.2, 0.16)), ((6.8, 5.2, 4.7, 0.3), (8.2, 4.3, 4.1, 0.42), (9.8, 3.6, 3, 0.16)))]


def laid(fine):
    """(name, paint, how dark, its shapes). What comes later lies on what comes before."""
    stand, hands = STAND.there, HANDS.there

    def plate_of(line, near, far, *how):
        return slab(stand, few(line, near if fine else far), *how, fine=fine)
    panel = rods(fine, stand, PANEL, sides=9, pieces=1)
    inner = lying(STAND, lambda p: from_rod(p, *panel[0][1:]), FOLDS[0][:: 1 if fine else 2], 0.12)

    def breast(p):
        q = STAND.flat(p)
        return np.minimum.reduce([plate(q, FRONT, -5, 1.6, 1.6, 2.2), plate(q, HEAD, -1, 3.7, 1.6, 0.9), plate(q, FACE_LINE, 3, 5.6, 0.9, 0.8), *(from_rod(p, *each[1:]) for each in both(panel))])
    zigzag, middle, collar = (lying(STAND, breast, line, 0.25) for line in (ZIGZAG, MIDDLE, COLLAR))
    return [('ground', NIGHT, 0.2, [slab(np.asarray, cornered(GROUND, 4.5, 3 if fine else 2), FOOT_HIGH - 0.4, 5, 0.9, fine=fine, sides=True)]), ('front', NIGHT, 0.2, closed(fine, plate_of(FRONT, 0.25, 0.6, -5, 1.6, 1.6, 2.2))), ('shoes', RED, 0, both([dome(stand, (5.6, 27.2, 3), (2.3, 1.7, 1.6), (0, 35, 64, 95) if fine else (0, 50, 92), 16 if fine else 7)])), ('panels', ROBE, 0, both(panel)),
            ('inner folds', HAIR, 1, both(rods(fine, stand, inner, more=0.08, far=3, stroke=True))), ('sash', HAIR, 1, [plate_of(SASH, 0.06, 0.45, 1, 5.2, 0.8, 0.6)]), ('swell', HAIR, 0, [plate_of(SWELL, 0.05, 0.5, 4.6, 6.2, 0.5)]),
            ('cords', FIRE, 0, both(rods(fine, stand, *CORDS[:2], sides=5, pieces=2, more=0.12, far=3))), ('sleeves', ROBE, 0, both(closed(fine, plate_of(SLEEVE, 0.06, 0.4, -1.4, 4.4, 1.2, 1.4)))), ('openings', NIGHT, 0.6, both([plate_of(OPENING, 0.08, 0.8, 3.4, risen(SLEEVE, OPENING, 4.4, 1.4).max() + 0.35, 0.3)])),
            ('folds', HAIR, 1, both(rods(fine, stand, FOLDS[1], more=0.08, far=3, stroke=True))), ('hems', FIRE, 0, both(rods(fine, stand, CORDS[2], sides=5, pieces=2, more=0.12, far=3))), ('zigzag', RED, 0, both(rods(fine, stand, zigzag, sides=5, more=0.16, far=3, stroke=True)) + rods(fine, stand, middle, sides=5, more=0.16, far=3, stroke=True)),
            ('shade', NIGHT, 0, closed(fine, plate_of(HEAD, 0.1, 0.5, -1, 3.7, 1.6, 0.9))), ('cheeks', FACE, 0, both(rods(fine, stand, CHEEK, sides=5, far=3, stroke=True))), ('face', FACE, 0, [plate_of(FACE_LINE, 0.06, 0.35, 3, 5.6, 0.9, 0.8)]),
            ('cap', HAIR, 0, closed(fine, dome(stand, (0, 2.9, 4), (5.3, 2.9, 3.6), (0, 25, 48, 70, 95) if fine else (0, 45, 92), 26 if fine else 9), -1)), ('brows', HAIR, 1, both([tube(stand, BROW, 7, 3)] if fine else rods(fine, stand, BROW))), ('mouth', FIRE, 0, [plate_of(MOUTH, 0.03, 0.3, 5, 6.7, 0.3)]),
            ('nose', FACE, 0, rods(fine, stand, NOSE)), ('eyes', HAIR, 0, both(rods(fine, stand, EYE, sides=5, more=0.12, far=3))), ('locks', HAIR, 0, both(rods(fine, stand, LOCK, collar, sides=5, more=0.16, far=3, stroke=True))),
            ('arms', RED, 1, both(rods(fine, hands, ARM))), ('hands', RED, 0, both(closed(fine, dome(hands, (11.9, 8, 2.6), (2.4, 2.2, 1.5), (0, 35, 64, 95, 140) if fine else (0, 50, 92), 16 if fine else 7), -1))), ('fingers', RED, 0, both([tube(hands, line, 6, 2) for line in FINGERS] if fine else rods(fine, hands, *FINGERS))),
            ('tips', FACE, 0, both(rods(fine, hands, *TIPS, sides=4, more=0.18, far=3, stroke=True)))]


def tones(names, dark):
    def tone(p, part):
        p = np.column_stack([np.abs(p[:, 0]), p[:, 1:]])
        out = dark[part]
        some = part == names.index('robe')  # Its folds are dark, and so is all of its front.
        r = raised(p[some])
        low = np.clip((36 - r[:, 2]) / 33, 0, 1)
        y = r[:, 1] - 20 + 0.6 * low
        out[some] = np.where(y > 2, 1, 0.4 - 0.45 * np.cos(9 * np.arctan2(r[:, 0], -y)) * (0.25 + 0.75 * low))
        return out
    return tone


def build(figure, fine, faces, step, **how):
    parts = SKIN if fine else {name: (*SKIN[name][:3], much) for name, much in FAR_WORTH.items()}
    carve(figure, parts, laid(fine), tones, ((0, 2, FOOT_HIGH - 0.6), (16.4, 34, 40)), faces, step, STAND, foot=FOOT_HIGH, lit={'face': 0.94, 'cap': 0.94, 'cheeks': 0.9, 'hands': 0.85, 'fingers': 0.85, 'sash': 0.85}, **how)


LEVELS = [(True, 560, 0.27, {}), (False, 50, 0.34, {'fold': 0.35, 'turn': 0.25, 'shape': 0.2, 'limit': 400.0, 'counts': (1, 0.06, 0.05)})]

if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    figure = Figure('wizard', halves=HALVES)
    for fine, faces, step, how in LEVELS:
        build(figure, fine, faces, step, **how)
    size = write(out / 'fortress/wizard.glb', figure.grades, figure.views, __file__)
    figure.say(f'{size} bytes')
