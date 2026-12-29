"""The statue of the knight in the fortress (fortress/knight): polished steel and bronze, a round helmet with the horns of a bull and one white light on it, round plates on his shoulders, a sword
upright in his closed gauntlet, a tall shield with its sign before him, a cloak behind. He stands on add_plinth.

What one sees from above is the leaning relief this view had first (models_fortress.cpp), stood up: the numbers are the column and the row of the drawing, and how far something stands out. Its rods, its
rims and its blade lie on a skin of what is large and round. His gauntlet, his collar, his legs and his boots are new, and so is all behind.

  blender -b --factory-startup -t 4 -P engine/tools/models/knight.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403
from skin import *  # noqa: E402,F403

HALVES = 1
STEEL, NIGHT, WHITE, BLADE, BRONZE, EYE, CLOAK = range(7)
FOOT_HIGH = 3  # the plate he stands on


# He stands upright. Before him are his shield and his sword.
STAND = standing((28.4, 27.9), (20, 27.6), (14, 27.4), (8, 27.4), (-1, 26.8), at=4.8)
SHIELD = standing((29.2, 30.65), (21, 30.1), (13, 29.8), at=6.4)
SWORD = standing((24, 30), (3, 29.2), at=4)


def aside(*knots):
    """(column, row, and what else a knot has) as places aside from the middle"""
    return [(x - 16, *rest) for x, *rest in knots]


def room(sheet, column, row, out):
    return sheet.there((column - 16, row, out))[0]


HELM = softened(round_it([(13.4, 16.6), (11.4, 14), (10.8, 9), (11, 4), (13.2, 0.9)]), 2)
VISOR = softened(round_it([(13.6, 14.6), (11.4, 11.8), (11.4, 9), (14.4, 10.2)]))
CHEST = softened(round_it([(12.2, 24.2), (9.8, 20), (8, 15), (9.6, 11.4)]))
FIELD = softened([(x - 16, row) for x, row in ((18.4, 16), (20, 13.3), (29.2, 13.3), (30.8, 16), (30.6, 23.6), (28.2, 27.8), (21, 27.8), (18.6, 23.6))], 2)
GROUND = [(-11.4, 12), (11.4, 12), (13, 29.6), (-13, 29.6)]  # aside and south: what he is cast on, low and dark
PAD, BIG_PAD, FIST = room(STAND, 8.8, 12.6, 2.4), room(STAND, 27.6, 10.2, 2.4), room(SWORD, 4.8, 21, 3)
ELBOW = room(STAND, 8.5, 19.4, 1.4)  # between his breast and his gauntlet, so one sees what holds the sword
HAND, HAND_SIZE = (4.8 - 16, 21, 3), (2.75, 2.45, 2)  # his gauntlet, in the drawing of his sword
PAD_WAY = np.array((0.22, 0.72, 0.66)) / np.linalg.norm((0.22, 0.72, 0.66))  # that the bronze plate on his shoulder looks
ACROSS = np.cross((0, 0, 1.0), PAD_WAY) / np.linalg.norm(np.cross((0, 0, 1.0), PAD_WAY))
PAD_FRAME = np.array([ACROSS, np.cross(ACROSS, PAD_WAY), PAD_WAY])


def on_pad(q):
    return BIG_PAD + np.asarray(q) @ PAD_FRAME


# --- The skin: what is large and round -------------------------------------------------------------------------------


def helmet(p):
    q = STAND.flat(p)
    back = np.maximum(egg(raised(p), (0, 21.8, 35), (5.7, 7.6, 13.4), 2.2), q[:, 2] - 2.6)
    return melt(plate(q, HELM, -2, 4.6, 2.4, 1.4), back, 2.5)


def chest(p):
    return melt(plate(STAND.flat(p), CHEST, -3, 3.4, 1.4, 1.4), ball(p, (0, 22.4, 15.4), (6.6, 4.6, 8.4)), 2)


def cloak(p):
    """From his shoulders to the plate, wider and in deeper folds further down"""
    p = raised(p)
    low = np.clip((27 - p[:, 2]) / 24, 0, 1)
    y = p[:, 1] - 20.6 + 1.1 * low
    wide, deep = 6.6 + 4.6 * low ** 0.8, np.where(y > 0, 3.0, 5.0 + 5.2 * low)
    around = np.arctan2(p[:, 0], -y)
    fold = 1 + (0.02 + 0.06 * low) * np.cos(8 * around) * (y < 0.5)
    far = np.hypot(p[:, 0] / wide, y / deep) / fold
    side = (far - 1) * np.minimum(wide, deep) * 0.9
    return only(side, p[:, 2] - 27.5, 4)


def collar(p):
    """It stands up around his neck, from one shoulder behind him to the other, and opens a little."""
    p = raised(p)
    far = np.hypot(p[:, 0], (p[:, 1] - 20.6) * 1.35)
    return rounded(np.abs(far - 7.4 - 0.22 * (p[:, 2] - 24)) - 0.75, np.maximum(np.abs(p[:, 2] - 24.4) - 2.6, p[:, 1] - 22.4), 0.6)


def arm(*knots):
    return lambda p: rod(p, knots)


def fist(p):
    """His closed hand"""
    return ball(SWORD.flat(p), HAND, HAND_SIZE)


# Each with its paint, how dark it is, and how much it counts
SKIN = {
    'helmet': (helmet, STEEL, 0.95, 3), 'trunk': (lambda p: ball(p, (0, 22.4, 15.4), (6.6, 4.6, 8.4)), STEEL, 0.9, 0.6),
    'cloak': (cloak, CLOAK, 0.5, 0.8), 'collar': (collar, STEEL, 0.5, 1),
    'arms': (of(arm((-PAD[0], PAD[1] - 0.9, PAD[2] - 1.7, 1.5), (9.8, 23, 18, 1.7), (10.2, 23, 13.4, 1.7), (9, 27.4, 14.4, 1.4))), STEEL, 0.7, 0.8)}
FAR_WORTH = {'helmet': 1.2, 'trunk': 0.2, 'cloak': 0.2}  # His other arm is behind the shield there.

# --- What lies on it, laid by hand -----------------------------------------------------------------------------------

CREST = aside((12.6, 1.6, 4.6, 0.4), (12, 4, 5.4, 0.7), (12.4, 7.2, 5.6, 0.6), (14.4, 8.8, 6.4, 0.5))
NOSE = aside((16, 9.6, 6.8, 0.65), (16, 13, 7.1, 0.8), (16, 15.6, 6.1, 0.6))
CHEEK = aside((11.4, 12.6, 4.8, 0.7), (12.8, 14.8, 5.6, 0.85), (15, 16.2, 5.8, 0.7))
HORN = aside((11.4, 7, 3, 1.7), (8.8, 5.9, 3.6, 1.9), (6.9, 3.7, 3.4, 1.5), (5.6, 0.8, 2.6, 0.35))
HORN_EDGE = aside((8.8, 5, 0.5), (7.2, 3.2, 0.7), (5.8, 1.1, 0.25))
EYE_SLIT = aside((11.7, 9.8, 6.2, 0.4), (13, 10.7, 6.7, 0.65), (14.4, 11.4, 6.9, 0.35))
RIB = aside((12.4, 15.4, 4.4, 0.8), (12.6, 18, 5, 1), (13.8, 21, 4.8, 0.8))
MIDDLE = aside((16, 14, 5.1, 0.6), (16, 18.4, 5.5, 0.8), (16, 22.4, 4.5, 0.6))
GRIP = aside((5, 17.4, 4.2, 0.75), (4.8, 20.6, 3.2, 0.75))  # from the guard into his fist
GUARD = aside((0.9, 15.2, 3.4, 0.4), (1.8, 17, 4.4, 0.9), (5, 18, 5.2, 1.1), (7.6, 17.2, 4.6, 0.8), (8.7, 15.9, 4, 0.45))
ARM = [(*PAD - (0.2, 0.9, 1.7), 1.45), (*ELBOW, 1.6), (*FIST + 0.25 * (ELBOW - FIST), 1.3)]  # the one that holds the sword, as places of the room
GAPS = 19.95, 21, 22.05  # the rows of the dark lines between his fingers
LEGS = [((-3.2, 24.6, 10.4, 1.9), (-4.9, 27, 8.6, 2.1), (-6, 26, 4.6, 1.6)), ((1.1, 24.6, 10.4, 1.9), (1.5, 27, 8.6, 2.1), (1.8, 26, 4.6, 1.6))]  # as places of the room
BOOTS = [((-4.8, 24.8, 5.3), (-10.7, 28.3, 5.1), 2.05, 1.95), ((1.6, 24.2, 5.3), (2.2, 30, 5.1), 2.05, 1.95)]  # from its heel to its toe, half as wide, half as high
RIM_EDGE = aside((18.6, 17.4, 0.3), (18.9, 15.6, 0.45), (20.2, 13.6, 0.45), (28.6, 13.3, 0.4))
POLE = aside((24.6, 14.2, 7, 0.5), (24.6, 20, 7.6, 0.6), (24.6, 26.6, 6.8, 0.5))
FORK = aside((21.3, 16.9, 7, 0.35), (21.4, 18.9, 7.2, 0.6), (24.6, 19.7, 7.9, 0.6), (27.8, 18.9, 7.2, 0.6), (27.9, 16.9, 7, 0.35))
HOOKS = [aside((24.6 + side * 3.2, 22.8, 7, 0.35), (24.6 + side * 3.1, 24.3, 7, 0.6), (24.6 + side * 1.9, 25.6, 6.9, 0.4)) for side in (-1, 1)]


def belt(form, row, thick, wide):
    """It is taut: it lies on the edges that stand out of his breast, and goes straight from one to the next."""
    path = []
    for dot in lying(STAND, form, [(x, row + 0.8 - 0.03 * x * x, thick) for x in np.linspace(-wide, wide, 41)], 0.12):
        while len(path) > 1 and (path[-1][0] - path[-2][0]) * (dot[2] - path[-1][2]) - (path[-1][2] - path[-2][2]) * (dot[0] - path[-1][0]) > -0.08:
            path.pop()
        path.append(dot)
    return path


def boot(heel, toe, wide, high, fine):
    """Round from its heel to its toe"""
    heel, toe = np.array(heel), np.array(toe)
    way = unit(toe - heel)
    aside = unit(np.cross((0, 0, 1), way))
    frame = np.array([way, aside, np.cross(way, aside)])
    return dome(lambda q: (heel + toe) / 2 + np.asarray(q) @ frame, (0, 0, 0), (length((toe - heel)[None])[0] / 2, wide, high), (0, 35, 65, 95, 130) if fine else (0, 55, 105), 12 if fine else 8)


def sword(rows):
    """Its bronze edge and its blade: ten places around each of these rows. It ends in a point."""
    out = []
    for row in rows:
        wide, blade = 2.1 * np.clip((row - 3) / 3.6, 0, 1), 1.05 * np.clip((row - 4.8) / 2, 0, 1)
        edge, slant = min(0.3, 0.4 * wide), min(0.3, 0.6 * blade)
        half = [(wide, 2), (wide, 3.7), (wide - edge, 4), (blade, 4), (blade - slant, 4 + 1.6 * slant)]
        ring = [(-x, high) for x, high in half] + half[::-1] if wide > 0 else [(0, 3.2)] * 10
        out.append([(x - 11, row, high) for x, high in ring])
    out = np.array(out)
    return SWORD.there(out.reshape(-1, 3)).reshape(out.shape), SWORD.there([(-11, row, 3) for row in rows]), None, False


def laid(fine):
    """(name, paint, how dark, its shapes, which columns of their faces). What comes later lies on what comes before."""
    stand, shield, blade = STAND.there, SHIELD.there, SWORD.there

    ribs = both(rods(fine, stand, RIB)) + rods(fine, stand, MIDDLE)

    def breast(p):
        return np.minimum.reduce([chest(p)] + [from_rod(p, *each) for _, *each in ribs])
    # Dark belts across his breast. The lowest one begins behind his leg.
    bands = [belt(breast, row, thick, wide) for row, thick, wide in ((17.4, 0.33, 4.9), (19.5, 0.33, 4.9), (21.6, 0.36, 2.9))]
    horn = tube(stand, HORN, 8, 3 if fine else 2)
    edge = lying(STAND, lambda p: from_rod(p, *horn[1:]), HORN_EDGE, -0.15)
    pads = both(closed(fine, dome(stand, (-7.2, 12.6, 3.7), (3.1, 2.75, 2.4), (0, 28, 56, 86, 135) if fine else (0, 50, 105), 18 if fine else 8), -1))
    around = np.arange(20 if fine else 8) * 2 * np.pi / (20 if fine else 8)
    rim = tube(shield, [(x, row, 6.4, 1.15) for x, row in few(FIELD, 0.06 if fine else 0.6)], 8 if fine else 5, loop=True)
    rim_edge = lying(SHIELD, lambda p: from_rod(p, *rim[1:]), RIM_EDGE, -0.15)
    gaps = [lying(SWORD, fist, [(HAND[0] + x, row + 0.25 - 0.06 * x * x, thick) for x, thick in (((-2.2, 0.14), (-0.9, 0.27), (0.6, 0.27), (1.9, 0.14)) if fine else ((-2.1, 0.12), (-0.2, 0.3), (1.8, 0.12)))], 0.07) for row in GAPS]
    way = unit(ELBOW - FIST)
    along = unit(np.cross((0, 0, 1), way))
    cuff = tube(np.asarray, [(*FIST + 3.1 * way + 1.75 * (np.cos(a) * along + np.sin(a) * np.cross(way, along)), 0.55) for a in np.arange(10) * np.pi / 5], 5, loop=True)  # the thick edge of his gauntlet
    ring = [(2.75 * np.cos(a), 2.2 * np.sin(a), 1.5, 0.48 if fine else 0.58) for a in around]
    sword_there = [sword((17.8, 6.8, 4.8, 3))]
    rows = [('ground', NIGHT, 0.9, [slab(np.asarray, cornered(GROUND, 2.4, 3 if fine else 2), FOOT_HIGH - 0.4, 4.6, 0.8, fine=fine, sides=True)]), ('chest', STEEL, 0.9, closed(fine, slab(stand, few(CHEST, 0.1 if fine else 0.6), -3, 3.4, 1.4, 1.4, fine))), ('arm', STEEL, 0.65, [tube(np.asarray, ARM, 8 if fine else 5, 2 if fine else 1, ends=1)]), ('field', NIGHT, 0.75, closed(fine, slab(shield, few(FIELD, 0.06 if fine else 0.8), 3.4, 6.4, 0.9, 0.35, fine))), ('visor', NIGHT, 0.9, [slab(stand, few(VISOR, 0.05 if fine else 0.4), 3, 6.35, 0.3, 0, fine)]), ('legs', STEEL, 0.4, [tube(np.asarray, line, 8 if fine else 5, 2 if fine else 1, ends=1) for line in LEGS]), ('boots', STEEL, 0.1, [boot(*each, fine) for each in BOOTS]), ('horns', STEEL, 0.9, both([horn] if fine else rods(fine, stand, HORN))), ('pads', STEEL, 0.1, pads), ('ribs', STEEL, 0.2, ribs), ('bands', NIGHT, 0.9, rods(fine, stand, *bands, sides=4, more=0.14, far=3, stroke=True)),
            ('horn edges', STEEL, 0.05, both(rods(fine, stand, edge, pieces=2, more=0.16, far=3, stroke=True))), ('crest', STEEL, 0.05, both([tube(stand, CREST, 6, 3)] if fine else rods(fine, stand, CREST, more=0.05))),
            ('cheeks', STEEL, 0.1, both(rods(fine, stand, CHEEK))), ('eyes', EYE, 0, both(rods(fine, stand, EYE_SLIT, more=0.22, far=3, stroke=True))), ('nose guard', STEEL, 0.05, rods(fine, stand, NOSE)), ('light', WHITE, 0, lens(fine, stand, (0, 4.7, 5.95), (2.35, 2.65, 1.4), 22)),
            ('small light', WHITE, 0, lens(fine, stand, (0, 8.6, 6.7), (1.05, 1.25, 0.9), 14 if fine else 8)), ('bronze plate', BRONZE, 0.85, closed(fine, dome(on_pad, (0, 0, 0), (3.5, 2.9, 2.2), (0, 42, 75, 110, 150) if fine else (0, 60, 112), 20 if fine else 8), -1)), ('ring', BRONZE, 0.05, [tube(on_pad, ring, 6 if fine else 4, loop=True)]), ('its light', WHITE, 0, lens(fine, on_pad, (0.2, -0.4, 2.2), (1.95, 1.55, 1), 18)),
            ('bronze edge', BRONZE, 0, sword_there, [0, 1, 2, 6, 7, 8, 9]), ('blade', BLADE, 0, sword_there, [3, 4, 5]), ('grip', NIGHT, 0.6, rods(fine, blade, GRIP)), ('gauntlet', STEEL, 0.05, closed(fine, dome(blade, HAND, HAND_SIZE, (0, 28, 56, 86, 135) if fine else (0, 50, 105), 18 if fine else 8), -1)), ('gaps', NIGHT, 0.9, rods(fine, blade, *gaps, sides=4, more=0.1, far=3, stroke=True)),
            ('guard', BRONZE, 0.75, [tube(blade, GUARD, 8, 3)] if fine else rods(fine, blade, GUARD)), ('rim', BRONZE, 0.75, [rim]), ('rim edge', BRONZE, 0.05, rods(fine, shield, rim_edge, sides=4, pieces=2)),
            ('pole', BRONZE, 0.75, rods(fine, shield, POLE)), ('sign', BRONZE, 0.05, rods(fine, shield, FORK, *HOOKS, sides=5, pieces=2, more=0.14, far=3)), ('knob', BRONZE, 0.05, lens(fine, shield, (8.6, 21.9, 7.7), (1.6, 1.1, 1.2), 14))]
    if fine:
        rows.insert(3, ('cuff', STEEL, 0.05, [cuff]))
    return rows


def tones(names, dark):
    def tone(p, part):
        out = dark[part]
        for number in np.unique(part):
            name, some = names[number], part == number
            if name == 'cloak':  # Its folds are dark, and before them, behind his legs, it is darkest.
                at = raised(p[some])
                low = np.clip((27 - at[:, 2]) / 24, 0, 1)
                y = at[:, 1] - 20.6 + 1.1 * low
                out[some] = 0.45 - 0.4 * np.cos(8 * np.arctan2(p[some, 0], -y)) * low + 0.6 * ease(-0.5, 1.5, y)
            elif name == 'helmet':  # polished, and light on top
                out[some] -= 0.7 * ease(3.2, 0, STAND.flat(p[some])[:, 2])
            elif name == 'collar':
                out[some] -= 0.4 * ease(25.4, 26.8, raised(p[some])[:, 2])
            elif name in ('light', 'its light'):
                middle = STAND.there((0, 4.7, 6.8))[0] if name == 'light' else BIG_PAD + 3.4 * PAD_WAY
                out[some] = 0.4 * ease(1.2, 2.6, length(p[some] - middle))
        return out
    return tone


def build(figure, fine, faces, step, **how):
    parts = SKIN if fine else {name: (*SKIN[name][:3], much) for name, much in FAR_WORTH.items()}
    carve(figure, parts, laid(fine), tones, ((-16.5, 6, FOOT_HIGH), (16.5, 33.5, 40)), faces, step, STAND, foot=FOOT_HIGH, half=False, flat=('bronze edge', 'blade'), lit={'bronze edge': 1, 'blade': 1, 'light': 1, 'its light': 1, 'small light': 1, 'rim': 0.9, 'field': 0.9, 'gauntlet': 0.9}, **how)


LEVELS = [(True, 1080, 0.29, {}), (False, 110, 0.36, {'fold': 0.35, 'turn': 0.25, 'shape': 0.2, 'limit': 150.0, 'counts': (1, 0.06, 0.05)})]

if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    figure = Figure('knight', halves=HALVES)
    for fine, faces, step, how in LEVELS:
        build(figure, fine, faces, step, **how)
    size = write(out / 'fortress/knight.glb', figure.grades, figure.views, __file__)
    figure.say(f'{size} bytes')
