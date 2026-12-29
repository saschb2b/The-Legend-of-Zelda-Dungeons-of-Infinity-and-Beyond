"""The idol of the temple (temple/idol): one great face of blue glaze with three round eyes, ears that stand, and a beard of soft strands. Its mouth is open, and its grey tongue hangs out of it.

Its face is that of the leaning relief this view had first (models_temple.cpp): the numbers are aside from the middle, the row of the drawing, and how far it stands out. Its head is a skin, and its brows,
nose, lip, strands and eyes lie on that. It stands on add_plinth.

  blender -b --factory-startup -t 4 -P engine/tools/models/idol.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403
from skin import *  # noqa: E402,F403

HALVES = 1  # Its rods go from one side to the other.
LIT, DARK, GLASS, SHINE, TONGUE, WET, EDGE, TOP = range(8)
FOOT_HIGH = 3  # the plate it stands on

# Rows and their heights, where they stand out by 2.5: its face stands upright up to the brows, and its crown is round and goes back.
FACE = Sheet([(28.8, 3), (24, 10.8), (20, 17.3), (16, 23.6), (13, 27.5), (10.5, 30), (8, 31.9), (5.5, 33.2), (3, 33.9), (1.4, 34.1), (-1, 34.1)], 2.5)
EAR = standing((16, 25), (8, 24.6), (0, 24), at=0.5)


def right(left):
    """A line of the left half, as (x, row, out, half its thickness) of the drawing: how far aside from its middle"""
    return [(16 - x, *rest) for x, *rest in left]


def across(left):
    """The same from one side to the other"""
    half = right(left)
    return [(-x, *rest) for x, *rest in half[:-1]] + half[::-1]


HEAD = softened(round_it([(11.6, 22), (7.4, 20.4), (5.6, 15), (5.2, 9.4), (7.2, 4.6), (11, 1.4)]), 2)
JAW = softened(round_it([(11, 28.5), (6.8, 27), (4.2, 23.4), (3.3, 20), (3.6, 15), (6, 12)]))
MOUTH = softened(round_it([(13.8, 27.4), (12.3, 26), (11.5, 23.6), (11, 20.8)]))
SOCKET = softened([(16 - x, row) for x, row in [(8.4, 17.4), (8.8, 14.6), (11, 13.4), (14, 14.4), (14.8, 17), (13, 18.8), (10, 18.8)]])
NOSTRIL = softened(round_it([(14.5, 20.2), (14.2, 19.1)]))
EAR_LINE = softened([(16 - x, row) for x, row in [(4.8, 14.6), (2.6, 12.4), (1.8, 7), (2.8, 1.4), (5, 4.4), (8.6, 6.6), (8.6, 14)]])
EAR_IN = right([(3.3, 3.8, 1.6, 0.35), (3.7, 6.6, 2.1, 1), (4.6, 10.4, 2.1, 0.5)])
BROW = right([(7.8, 16, 4, 0.6), (9.6, 13.6, 5.8, 1.1), (12.6, 13.4, 6.4, 1.1), (14.8, 15.2, 6.2, 0.7)])
NOSE = right([(16, 12.8, 5.8, 0.6), (16, 15.4, 6.8, 1), (16, 17.8, 6.5, 1.15)])
CHEEK = right([(8, 18.4, 3.8, 0.5), (10.4, 19.6, 5, 0.9), (13.4, 19.5, 5.4, 0.6)])
LIP = across([(11.2, 20.4, 4, 0.5), (13.4, 20.9, 4.8, 0.8), (16, 21, 5, 0.95)])
FAR_LIP = across([(11.2, 20.4, 4, 0.5), (13.7, 21, 5, 0.85), (16, 21, 5, 0.9)])  # straight in its middle, for one line of light
CHIN = across([(10.4, 27, 2.9, 0.6), (13, 28, 3.6, 0.85), (16, 28.3, 3.7, 0.9)])
STRANDS = [right(line) for line in ([(4.8, 15.2, 1.4, 1), (3.4, 19, 2.4, 1.25), (4.4, 24, 2.8, 1.2), (8.4, 27.4, 3, 0.8)], [(6.8, 16.8, 2, 1), (6, 20.6, 3.2, 1.3), (7.2, 24.6, 3.6, 1.25), (10.6, 27.5, 3.9, 0.8)],
                                    [(9, 19.4, 3, 0.9), (9.1, 22.2, 3.8, 1.2), (10.1, 24.8, 4.3, 1.1), (12.4, 27.1, 4.5, 0.75)])]
WORN = [right(line) for line in ([(5.9, 18.4, 4.2, 0.2), (5.9, 20.2, 4.6, 0.5), (6.6, 22.8, 4.95, 0.55), (8.2, 25, 5, 0.2)], [(9.1, 20.9, 4.7, 0.2), (9.2, 22.4, 5.2, 0.5), (9.8, 24.2, 5.45, 0.5), (11, 25.7, 5.4, 0.2)])]
# The light on its crown is a colour of the smooth stone: pale on top, and two streaks run down from there on each side of the third eye. FAN: how far aside the outer one is in a row.
FAN = (1.2, 1.9, 3, 4.5, 7, 10.8), (3.2, 4.1, 6, 7.4, 8.2, 8.6)
STREAKS = 0.66, 1
GLINT = right([(8.4, 25.75, 0.12), (9, 26.35, 0.2), (9.7, 26.95, 0.12)])  # a small one on a strand

# --- The skin: its head, its ears, and the dark behind its beard and in its mouth ------------------------------------


def skull(p):
    """The back of its head: round, and seen from the front no wider and no higher than its face"""
    q = raised(p)
    return np.maximum(melt(egg(q, (0, 20.8, 29.2), (10.4, 9.6, 19.1), 2.7), ball(q, (0, 21, 14), (10.4, 7.8, 12.5)), 4), FACE.flat(p)[:, 2] - 1)


def jaw(p, deep=1.0, mouth=0.0):
    """The dark behind its beard: so deep that each strand lies half in it. `mouth`: how much deeper its open mouth is, where that is no hollow"""
    q = FACE.flat(p)
    high, much = np.zeros(len(q)), np.zeros(len(q))
    for line in STRANDS:
        far, out, _ = in_drawing(q, line)
        high, much = high + out / (far * far + 0.4), much + 1 / (far * far + 0.4)
    high = high / much - deep
    if mouth:
        high = high - mouth * ease(0.4, -1.2, outline(q[:, :2], MOUTH))
    return melt(rounded(outline(q[:, :2], JAW), np.maximum(q[:, 2] - high, -3.4 - q[:, 2]), 1.0), skull(p) + 0.5, 2.5)


HEAD_PLATE = cut(FACE, HEAD, -4, 2.4, 2, 2.8)
BELOW_NOSE = on(FACE, beside(lambda q: ball(q, (0, 19.6, 2.4), (6, 2.4, 1.8)), (-6, 17, 0), (6, 22, 4.2)))
EAR_FORM = cut(EAR, EAR_LINE, -1.2, 1.7, 0.9)
GROUND = [(-11, 12), (11, 12), (13, 29.6), (-13, 29.6)]  # aside and south: what it is cast on, low and dark
HOLLOW = on(FACE, lambda q: -plate(q, MOUTH, -4.5, 9, 0.6))


def head(p):
    return melt(melt(HEAD_PLATE(p), skull(p), 1.5), BELOW_NOSE(p), 1.5)


def open_head(p):
    return np.maximum(head(p), HOLLOW(p))


def front_of(form):
    """The part of its head that is laid by hand (`front` in `laid`): the same surface, and only a hair further out so that it is a part of its own"""
    def far(p):
        q = FACE.flat(p)
        return np.maximum(form(p) - 0.02, -np.minimum.reduce([np.maximum(q[:, 1] - 2.8, p[:, 1] - 17.2), 20 - q[:, 1], q[:, 2] + 0.6]))
    return far


def front(fine):
    """Its columns follow the streaks of light, and the outer ones the outline. One row near its top is a piece of its own: only that shows a lamp, as a narrow white light."""
    out = []
    for row in (2.4, 3.3, 3.85, 4.9, 6.3, 8.3, 10.6, 13.4, 16.2, 18.6, 20.8) if fine else (2.4, 3.3, 3.95, 5.4, 7.7, 10.6, 14, 17.6, 20.8):
        a, b = HEAD, np.roll(HEAD, -1, axis=0)
        some = (a[:, 1] < row) != (b[:, 1] < row)
        a, b = a[some], b[some]
        wide, fan = 0.995 * (a[:, 0] + (row - a[:, 1]) / (b[:, 1] - a[:, 1]) * (b[:, 0] - a[:, 0])).max(), np.interp(row, *FAN)
        half = [fan * x for x in ((0.28, 0.5, 0.6, 0.72, 0.82, 0.93, 1.06) if fine else (0.5, 0.66, 0.83, 1))]
        half += [(max(half[-1], 0.86 * wide) + wide) / 2, wide] if fine else [wide]
        out.append([(-x, row) for x in half[::-1]] + [(0, row)] + [(x, row) for x in half])
    over = (17.4, 15.4) if fine else (15.8,)
    places, within, *rest = net_on(FACE, head, out, over=over)
    return [(places[a:b], within[a:b], *rest) for a, b in ((len(over) + 1, len(over) + 3), (0, len(over) + 2), (len(over) + 2, None))]


# Each with its paint, how dark it is, and how much it counts. From afar its ears are plates, and its mouth is no hollow but the dark behind its tongue.
SKIN = {'head': (head, LIT, 0.6, 1), 'front of it': (front_of(head), LIT, 0.6, 0.03), 'ear': (EAR_FORM, LIT, 1.0, 1), 'jaw': (jaw, DARK, 0.95, 0.7), '=mouth': (HOLLOW, DARK, 1.0, 0.8)}


FAR_SKIN = {'head': (open_head, LIT, 0.6, 1), 'front of it': (front_of(open_head), LIT, 0.6, 0.03), 'jaw': (lambda p: jaw(p, 1.0, 3.0), DARK, 0.95, 0.8)}

# --- What lies on it, laid by hand -----------------------------------------------------------------------------------


def tongue(rows, columns):
    """It comes out of the mouth, goes over the lower lip and hangs down. A furrow runs along its middle and ends before its tip."""
    out = []
    for row in rows:
        wide = np.interp(row, (20.5, 24, 25.6, 26.6, 27.3, 27.8), (2.9, 3.05, 3, 2.7, 2.25, 1.55))
        high = np.interp(row, (20.5, 21.6, 22.4, 23.4, 24.4, 25.4, 26.4, 27.8), (-2.4, 0.6, 2.6, 4.4, 5.4, 5.8, 5.6, 4.3))
        furrow = 0.7 * ease(25, 24, row)
        out.append([(wide * x, row, high - 1.1 * x ** 4 - 0.25 * x * x - furrow * max(1 - abs(x) / 0.2, 0)) for x in columns] + [(0.6 * wide, row, high - 2.2), (-0.6 * wide, row, high - 2.2)])
    out.append([(0, 28, 3.9)] * (len(columns) + 2))
    out = np.array(out)
    return FACE.there(out.reshape(-1, 3)).reshape(out.shape), FACE.there([(0, row, np.mean(ring, axis=0)[2]) for row, ring in zip((*rows, 28), out)]), None, False


def laid(fine):
    """(name, paint, how dark, its shapes). What comes later lies on what comes before."""
    face = FACE.there
    crown, *rest = front(fine)
    columns = range(crown[0].shape[1] - 1)
    rows = [('front', LIT, 0.6, rest, columns), ('crown', EDGE, 0.6, [crown], columns),
            ('ground', DARK, 0.95, [slab(np.asarray, cornered(GROUND, 2.4, 3 if fine else 2), FOOT_HIGH - 0.4, 4.6, 0.8, fine=fine, sides=True)]), ('chin', DARK, 0.6, rods(fine, face, CHIN, more=0.12)), ('strand 0', LIT, 0.9, both(rods(fine, face, STRANDS[0], pieces=2, more=0.12))), ('strand 1', LIT, 0.5, both(rods(fine, face, STRANDS[1], pieces=2, more=0.12))), ('strand 2', LIT, 0.5, both(rods(fine, face, STRANDS[2], pieces=2, more=0.12))),
            ('worn', LIT, 0.05, both(rods(fine, face, *WORN, sides=4, pieces=2, more=0.15))), ('sockets', DARK, 0.85, both([slab(face, few(SOCKET, 0.06 if fine else 0.6), 2, 5.4, 0.4, 0, fine)])), ('ring', DARK, 0.85, [slab(face, oval(0, 8.7, 3.25, 2.95, 22 if fine else 9), 2, 6.15, 0.4, 0, fine)]),
            ('nostril', DARK, 0.9, [slab(face, few(NOSTRIL, 0.05 if fine else 0.2), 3, 5.6, 0.3, 0, fine)]), ('eyes', GLASS, 1, both(lens(fine, face, (4.2, 16.6, 5.45), (2.3, 1.8, 0.95), 18))), ('third eye', GLASS, 0, lens(fine, face, (0, 8.7, 6.1), (2.62, 2.35, 1.1), 22)),
            ('gleams', SHINE, 0, both(lens(fine, face, (4.4, 15.8, 6.15), (1.0, 0.65, 0.4), 12 if fine else 8)) + lens(fine, face, (-0.4, 7.9, 7.05), (0.95, 0.7, 0.3), 12 if fine else 8)), ('cheeks', LIT, 0.35, both(rods(fine, face, CHEEK, more=0.12))), ('brows', EDGE, 0.15, both(rods(fine, face, BROW, pieces=2, more=0.12, far=6))),
            ('nose', EDGE, 0.15, [tube(face, NOSE, 8, 1)] if fine else rods(fine, face, NOSE, more=0.12)), ('lip', EDGE, 0.1, [tube(face, LIP, 8, 1)] if fine else rods(fine, face, FAR_LIP, more=0.12)),
            ('tongue', TONGUE, 0.2, [tongue((20.5, 21.8, 23, 24, 25, 26, 26.8, 27.4, 27.8), (-1, -0.85, -0.5, -0.2, 0, 0.2, 0.5, 0.85, 1)) if fine else tongue((21, 22.6, 24.2, 25.8, 27.3), (-1, -0.7, 0, 0.7, 1))]),
            ('wet', WET, 0, lens(fine, face, (-0.45, 25.7, 5.78), (1.05, 0.5, 0.3), 10))]
    if fine:
        strand = tube(face, STRANDS[1], 6, 2)
        rows.append(('glints', TOP, 0, both(rods(fine, face, lying(FACE, lambda p: from_rod(p, *strand[1:]), GLINT, -0.03), sides=4))))
    else:
        rows.insert(0, ('ears', LIT, 1, both([slab(EAR.there, few(EAR_LINE, 0.45), -1, 1.7, 0.9, fine=fine)])))
    rows.insert(1, ('ears within', EDGE, 0.05, both(rods(fine, EAR.there, EAR_IN, pieces=2, more=0.2, far=3, stroke=True))))
    return rows


def tones(names, dark):
    """How dark each part is there"""
    fine = 'ear' in names

    def tone(p, part):
        p = np.column_stack([np.abs(p[:, 0]), p[:, 1:]])
        q, out = FACE.flat(p), dark[part]
        for number in np.unique(part):
            some, name = part == number, names[number]
            at = q[some]
            if name in ('head', 'front', 'crown'):
                far = at[:, 0] / np.interp(at[:, 1], *FAN)
                streak = np.max([ease(0.16, 0.07, np.abs(far - each)) for each in STREAKS], axis=0) * ease(1.7, 3.2, at[:, 1]) * ease(11.6, 7.4, at[:, 1]) * (name != 'head')
                out[some] = out[some] * (1 - 0.95 * streak) + 0.3 * ease(8, 10.8, at[:, 0])
            elif name == 'jaw' and not fine:
                out[some] += 0.25 * ease(0.4, -0.8, outline(at[:, :2], MOUTH)) - 0.4 * ease(27.2, 28, at[:, 1])
            elif name == 'tongue':
                out[some] += 0.8 * ease(23.2, 21.6, at[:, 1]) + 0.9 * swell(at[:, 0], 0.5) * ease(25, 24, at[:, 1]) + 0.3 * ease(26.4, 27.6, at[:, 1]) + 0.35 * ease(2.1, 3.1, at[:, 0])
        return out
    return tone


def build(figure, fine, faces, step, **how):
    carve(figure, SKIN if fine else FAR_SKIN, laid(fine), tones, ((0, 5, FOOT_HIGH - 0.6), (15.4, 34.5, 43)), faces, step, FACE, foot=FOOT_HIGH, cuts={'=mouth': ('head', 'jaw')} if fine else None, lies={'front': open_head, 'crown': open_head}, hidden=('front of it',), lit={'front': 0.93, 'crown': 0.96, 'third eye': 0.9}, **how)


LEVELS = [(True, 560, 0.27, {}), (False, 80, 0.33, {'fold': 0.55, 'turn': 0.25, 'shape': 0.2, 'limit': 60.0, 'counts': (1, 0.06, 0.05)})]

if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    figure = Figure('idol', halves=HALVES)
    for fine, faces, step, how in LEVELS:
        build(figure, fine, faces, step, **how)
    size = write(out / 'temple/idol.glb', figure.grades, figure.views, __file__)
    figure.say(f'{size} bytes')
