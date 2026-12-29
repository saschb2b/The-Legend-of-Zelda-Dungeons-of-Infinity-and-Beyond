"""The great fairy in stone, who stands in the two basins of her pool (5:19, 9:30, 11:8): long hair, her arms spread down over the water, a bodice above a narrow waist, a skirt that falls in long
folds to the water, and two wings of three lobes each, hollow towards us. The drawing lies at the columns 28 to 31 and the rows 0 to 3 of the original's sheet, its middle is its column 16.
She stands upright: the crown of her hair and the ends of her wings are seen from above, all the rest from the front. Heights count from the water, one sees the place y and the height z in
the row FIRST + UP y - OUT z, and y counts from the middle of her foot. The near level has rounder forms, folds, lobes and fingers. The far one is as plain as it can be.

  blender -b --factory-startup -t 4 -P engine/tools/models/fairy.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

# All of one stone: her bodice and her skirt, their worn edges, her hair, her face with neck and arms. Then its closed eyes, her foot at the water, the fold at her waist, and again of the
# stone the steps between the lobes of her wings, the wings towards us and their back.
STONE, PALE, HAIR, SKIN, LID, MOSSY, GAP, STEP, WING, BACK, LOBE_ABOVE, LOBE_BETWEEN, LOBE_BELOW = range(13)
UP, OUT, FIRST = 0.829, 0.559, 17.8


class Body(Cage):
    """Its corners are given where they stand."""

    def turned_out(self):
        self.forms = {}
        return super().turned_out()


def wing_there(x, row):
    y = -1.45 - 0.29 * (x - 2.1)
    return x, y, (FIRST + UP * y - row) / OUT


# --- Near by -----------------------------------------------------------------------------------------------------------

# Her skirt from her waist to the water: at which angles it has corners, from her middle in front around to her middle behind, and which of them lie at the bottom of a fold. Its folds are round
# on top and of different width, as cloth falls.
FOLDS = [(0, 0), (14, 0), (22, 1), (30, 0), (50, 0), (59, 1), (68, 0), (84, 0), (93, 1), (102, 0), (122, 0), (133, 1), (146, 0), (160, 1), (180, 0)]
AT_WAIST = [(0, 0), (22, 1), (40, 0), (59, 1), (76, 0), (93, 1), (112, 0), (133, 1), (146, 0), (160, 1), (180, 0)]  # every fold has one ridge there
BELOW = [(0, 0), (40, 0), (76, 0), (112, 0), (146, 0), (180, 0)]  # below the water there are none
# Name, height, half its width, how far it goes to the front and to the back, how deep its folds are there, its corners
SKIRT = [('a', -2.0, 3.6, 3.5, 3.3, 0, BELOW), ('b', 0.1, 4.0, 3.85, 3.6, 0.62, FOLDS), ('c', 1.45, 2.95, 2.8, 2.6, 0.5, FOLDS), ('e', 3.2, 2.0, 1.9, 1.75, 0.2, AT_WAIST)]
# Her bodice from her waist to her shoulders, with a corner every 22.5 degrees. It is taut, and two folds go across it below her neckline.
NEAR = [('m', 4.25, 1.75, 1.65, 1.5), ('f', 5.4, 1.9, 1.8, 1.5), ('h', 8.2, 2.62, 2.66, 1.72), ('u', 10.1, 3.0, 3.27, 1.8), ('v', 11.4, 2.72, 2.76, 1.76), ('j', 12.6, 2.95, 3.2, 1.8),
        ('i', 12.85, 2.75, 2.75, 1.65), ('k', 16.0, 2.9, 1.45, 1.7)]
NEAR_PAINTS = {'m': GAP, 'j': PALE, 'i': SKIN}
FALLS = {'h': 0.4, 'u': 0.6, 'v': 0.8, 'j': 1.0, 'i': 1.0}  # how much of the point of her neckline a ring follows
POINTED = (2.4, 1.3, 0.45)  # so much lower that is at the first three of its corners
NECK = [('n', 16.7, 1.4, 1.05, 1.2), ('o', 17.6, 1.1, 0.95, 1.05)]  # one corner every 45 degrees
# Her arm from her shoulder to her hand: name, its outer and its inner side (aside and height), where it lies in depth, and how thick it is there.
ARM = [('A', (4.1, 16.25), (3.4, 13.2), -0.1, 1.55), ('B', (5.25, 16.05), (3.75, 13.1), -0.12, 1.6), ('C', (6.15, 15.2), (3.95, 12.6), -0.08, 1.55), ('D', (6.59, 12.8), (4.11, 12.4), 0.1, 1.38),
       ('E', (6.0, 9.4), (4.0, 9.2), 0.75, 1.15), ('F', (6.5, 7.37), (5.1, 6.63), 1.35, 0.95), ('G', (7.36, 5.37), (6.54, 4.43), 1.85, 0.82), ('H', (7.76, 4.45), (7.5, 3.66), 2.15, 1.1)]
# Her fingers: upper and lower corners at their roots from the back to the front, and their tips
HAND = """T0 8.3 1.5 3.92, T1 8.4 2.07 4.08, T2 8.4 2.63 4.08, T3 8.3 3.2 3.92, U0 8.25 1.5 3.62, U1 8.3 2.07 3.5, U2 8.3 2.63 3.5, U3 8.25 3.2 3.62,
V0 8.92 1.56 3.62, W0 8.98 1.88 3.6, V1 9.12 2.2 3.54, W1 9.12 2.5 3.54, V2 8.98 2.82 3.6, W2 8.92 3.14 3.62"""


def pointed(angle):
    return np.interp(angle, [0, 22.5, 45, 67.5], [*POINTED, 0])


def joins(form, paint, c, low, high, over):
    """Faces between two rows of corners. `over` says which one of the upper row stands over each of the lower one."""
    for k, (one, two) in enumerate(zip(over, over[1:])):
        c.face(form, paint, (f'{low}{k}', f'{low}{k + 1}', f'{high}{two}') + ((f'{high}{one}',) if one != two else ()))


def near_body():
    c = Body({})
    for name, z, wide, front, behind, deep, corners in SKIRT:
        for k, (angle, bottom) in enumerate(corners):
            at = math.radians(angle)
            before = front if angle <= 90 else behind
            less = 1 - deep * bottom / math.hypot(wide * math.sin(at), before * math.cos(at))
            c.point(f'{name}{k}', 0.0 if angle in (0, 180) else wide * math.sin(at) * less, before * math.cos(at) * less, z, free=True)
    for name, z, wide, front, behind in NEAR:
        for k in range(9):
            at = math.radians(22.5 * k)
            c.point(f'{name}{k}', 0.0 if k in (0, 8) else wide * math.sin(at), (front if k <= 4 else behind) * math.cos(at), z - FALLS.get(name, 0) * float(pointed(22.5 * k)), free=True)
    # Below the water one corner is below every ridge, and the bottom of a fold has one on each side.
    under = -1
    for k, (angle, bottom) in enumerate(FOLDS):
        if bottom:
            c.face('skirt', MOSSY, (f'a{under}', f'b{k}', f'b{k - 1}')), c.face('skirt', MOSSY, (f'a{under}', f'a{under + 1}', f'b{k}')), c.face('skirt', MOSSY, (f'a{under + 1}', f'b{k + 1}', f'b{k}'))
        elif k and not FOLDS[k - 1][1]:
            c.face('skirt', MOSSY, (f'a{under}', f'b{k}', f'b{k - 1}'))
        if not bottom and (k == 0 or FOLDS[k - 1][1]):
            under += 1
    joins('skirt', STONE, c, 'b', 'c', range(15)), joins('skirt', STONE, c, 'c', 'e', [0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 7, 8, 9, 10]), joins('body', PALE, c, 'e', 'm', [0, 1, 2, 3, 3, 4, 5, 6, 6, 7, 8])
    for (one, *_), (two, *_) in zip(NEAR, NEAR[1:]):
        for k in range(8):
            if one == 'i' and k in (3, 4):
                continue  # here her arm begins
            c.face('body', NEAR_PAINTS.get(one, STONE), (f'{one}{k}', f'{one}{k + 1}', f'{two}{k + 1}', f'{two}{k}'))
    for name, z, wide, front, behind in NECK:
        for k in range(0, 9, 2):
            at = math.radians(22.5 * k)
            c.point(f'{name}{k}', 0.0 if k in (0, 8) else wide * math.sin(at), (front if k <= 4 else behind) * math.cos(at), z, free=True)
    for k in range(0, 8, 2):
        c.face('body', SKIN, (f'k{k}', f'k{k + 1}', f'n{k + 2}', f'n{k}'))
        if k < 6:  # The back of her neck lies under her hair.
            c.face('body', SKIN, (f'k{k + 1}', f'k{k + 2}', f'n{k + 2}')), c.face('body', SKIN, (f'n{k}', f'n{k + 2}', f'o{k + 2}', f'o{k}'))
    # Her arm, six corners around: on top, twice in front, below, twice behind
    before = ['k4', 'k3', 'i3', 'i4', 'i5', 'k5']
    for name, (ax, az), (bx, bz), y, deep in ARM:
        ring = []
        for k in range(6):
            at = math.radians(60 * k)
            c.point(f'{name}{k}', (ax + bx) / 2 + (ax - bx) / 2 * math.cos(at), y + deep * math.sin(at), (az + bz) / 2 + (az - bz) / 2 * math.cos(at), free=True)
            ring.append(f'{name}{k}')
        c.grid('body', SKIN, before + before[:1], ring + ring[:1])
        before = ring
    c.points(HAND, free=True)
    for corners in ('H5 H0 T1 T0', 'H0 T2 T1', 'H0 H1 T3 T2', 'H4 H3 U1 U0', 'H3 U2 U1', 'H3 H2 U3 U2', 'H1 H2 U3 T3', 'H5 H4 U0 T0', 'T0 T1 W0 V0', 'U0 U1 W0 V0', 'T1 T2 W1 V1', 'U1 U2 W1 V1', 'T2 T3 W2 V2', 'U2 U3 W2 V2',
                    'T0 U0 V0', 'T1 U1 W0', 'T1 U1 V1', 'T2 U2 W1', 'T2 U2 V2', 'T3 U3 W2'):
        c.face('body', SKIN, corners)
    for ring, many in (('b', 15), ('e', 11), ('m', 9), ('f', 9), ('j', 9), ('i', 9)):
        c.edge([f'{ring}{k}' for k in range(many)])
    return c


# Her wing: the upper outline, the lower edges of its first and second lobe, and the lower outline, at six stations from her back out to where their tips begin, then the tips. Aside and row.
UPPER = [(2.25, 11.25), (4.4, 10.0), (6.45, 8.4), (7.15, 5.9), (8.9, 3.4), (11.0, 1.1)]
LOBES = [[(2.55, 11.8), (5.0, 10.6), (7.3, 8.8), (9.2, 6.6), (11.0, 4.3), (13.3, 1.9)], [(2.6, 12.45), (5.4, 11.3), (8.0, 9.6), (10.2, 7.6), (12.2, 5.6), (14.6, 3.4)]]
LOWER = [(1.95, 13.3), (5.0, 12.4), (7.9, 10.6), (10.4, 8.8), (12.6, 7.0), (14.0, 5.7)]
TIPS = [[(11.9, 0.75), (12.75, 0.85), (13.25, 1.3)], [(13.95, 1.1), (14.75, 1.05), (15.25, 1.55), (15.2, 2.5)], [(15.1, 3.45), (15.45, 3.95), (15.35, 4.6), (14.8, 5.15)]]
STANDS_OUT = np.array([0.279, 0.960, 0])  # away from her wing, towards us
CREST, EDGES = 0.62, (0.36, 0.3)  # so far its raised upper edge stands out, and the lower edges of its first two lobes
HOLLOWS = (0.25, 0.9, 1, 1, 1, 0.85)  # how much of its relief is there at every station


def near_wing():
    c = Body({})
    count = len(UPPER)

    def corner(name, x, row, out):
        c.point(name, *(np.array(wing_there(x, row)) + out * STANDS_OUT), free=True)
        return name

    def between(a, b, part):
        return tuple(a[i] + (b[i] - a[i]) * part for i in (0, 1))
    first, second = LOBES
    rows = []  # at each station from its upper to its lower outline: the raised upper edge, the hollows, the lower edges of the lobes and what lies below each of them
    for i, much in enumerate(HOLLOWS):
        u, a, b, d = UPPER[i], first[i], second[i], LOWER[i]
        rows.append([corner(f'u{i}', *u, 0.12 * much), corner(f'c{i}', *between(u, a, 0.24), CREST * much), corner(f'h{i}', *between(u, a, 0.64), -0.12 * much), corner(f'a{i}', *a, EDGES[0] * much),
                     corner(f'f{i}', *a, -0.2 * much), corner(f'g{i}', *between(a, b, 0.5), -0.1 * much), corner(f'b{i}', *b, EDGES[1] * much), corner(f's{i}', *b, -0.22 * much),
                     corner(f'l{i}', *between(b, d, 0.5), -0.08 * much), corner(f'd{i}', *d, 0.08 * much)])
        corner(f'U{i}', *u, -0.25), corner(f'D{i}', *d, -0.2), corner(f'M{i}', *(between(a, b, 0.5) if i < count - 1 else between(u, a, 0.5)), -0.85 * much if i < count - 1 else -0.4)
    for one, two in zip(rows, rows[1:]):
        for k in range(9):
            c.face('wing', STEP if k in (3, 6) else WING, (one[k], one[k + 1], two[k + 1], two[k]))
    # The tips of the lobes, thin
    last, outline = rows[-1], [rows[-1][0]]
    for (left, middle, right), tip in zip(((0, (1, 2), 3), (4, (5,), 6), (7, (8,), 9)), TIPS):
        ends = [corner(f't{len(outline) + i}', x, row, 0.05) for i, (x, row) in enumerate(tip)]
        inner = [last[left], *(last[k] for k in middle), last[right]]
        outline += ends + [last[right]] + ([last[right + 1]] if right < 9 else [])
        if len(middle) == 2:
            c.face('wing', WING, (inner[0], inner[1], ends[0])), c.face('wing', WING, (inner[1], inner[2], ends[1], ends[0])), c.face('wing', WING, (inner[2], ends[2], ends[1])), c.face('wing', WING, (inner[2], inner[3], ends[2]))
        else:
            around = [inner[0], *ends, inner[2]]
            for p, q in zip(around, around[1:]):
                c.face('wing', WING, (inner[1], p, q))
    # Its back and its rim
    behind = ['U5']
    for name in outline[1:-1]:
        if name[0] in 'fs':
            continue  # it shares its place with the lower edge of the lobe above it
        x, y, z = c.at[c.names[name]]
        c.point(f'B{name}', *(np.array([x, y, z]) - np.array([0.279, 0.96, 0]) * 0.25 - STANDS_OUT * (EDGES['ab'.index(name[0])] * HOLLOWS[-1] if name[0] in 'ab' else 0.05)), free=True)
        behind.append(f'B{name}')
    behind.append('D5')
    for i in range(count - 1):
        c.face('wing', BACK, (f'U{i}', f'U{i + 1}', f'M{i + 1}', f'M{i}'))
        if i < count - 2:
            c.face('wing', BACK, (f'M{i}', f'M{i + 1}', f'D{i + 1}', f'D{i}'))
        c.face('wing', WING, (f'u{i}', f'u{i + 1}', f'U{i + 1}', f'U{i}')), c.face('wing', WING, (f'd{i}', f'd{i + 1}', f'D{i + 1}', f'D{i}'))
    # Its back is flat at the tips: every lobe has its own fan there.
    notch, second_notch = behind.index('Ba5'), behind.index('Bb5')
    for hub, some in (('M5', behind[:notch + 1]), ('Ba5', behind[notch + 1:second_notch + 1]), ('D5', behind[second_notch:-1])):
        for p, q in zip(some, some[1:]):
            c.face('wing', BACK, (hub, p, q))
    c.face('wing', BACK, ('M4', 'M5', 'Ba5')), c.face('wing', BACK, ('M4', 'Ba5', 'Bb5', 'D5')), c.face('wing', BACK, ('M4', 'D5', 'D4'))
    front = [name for name in outline if name[0] not in 'fs']
    for (p, q), (r, s) in zip(zip(front, front[1:]), zip(behind, behind[1:])):
        c.face('wing', WING, (p, q, s, r))
    c.edge([*(f'u{i}' for i in range(count)), *front[1:-1], *(f'd{i}' for i in reversed(range(count)))])
    c.edge([*(f'U{i}' for i in range(count)), *behind[1:-1], *(f'D{i}' for i in reversed(range(count)))])
    return c


# Her head and her hair: name, aside, y, height. It is parted in the middle (0), where it lies lower, and one thick roll goes from there around each side of her face down to her shoulder.
# P: the edge of her face, where the roll begins; C: its crest, O: its outer side, S: the crease behind it; K, L, R, M: the smooth back of her head and what hangs down her back, its side,
# its ridge and the parting; N: the inner side of that. In front of her neck and her shoulders there is no hair.
HEAD = """P0 0 2.45 25.7, P1 1.05 2.6 25.0, P2 1.95 2.2 23.5, P3 2.3 1.65 21.6, P4 2.1 1.4 19.6, P5 1.4 1.55 18.2,
C0 0 2.25 26.3, C1 0.5 2.75 26.7, C2 2.75 2.55 24.5, C3 3.3 2.0 21.9, C4 3.2 1.7 19.5, C5 2.45 1.5 17.7,
O0 0 0.75 27.35, O1 0.6 1.35 28.1, O2 3.65 1.5 26.2, O3 4.75 0.8 22.8, O4 4.95 0.3 19.4, O5 4.3 0.1 17.1,
S0 0 -1.0 27.2, S1 0.55 -0.6 27.7, S2 3.2 -0.8 25.9, S3 4.05 -1.3 22.5, S4 4.2 -1.7 19.0, S5 3.65 -1.9 16.7,
K0 0 -2.5 26.75, K1 0.5 -2.2 27.1, K2 2.85 -2.3 25.3, K3 3.7 -2.6 22.0, K4 3.9 -2.9 18.5, K5 3.45 -2.9 15.8,
L0 0 -3.6 25.3, L1 0.7 -3.45 25.8, L2 2.3 -3.6 24.2, L3 3.0 -3.95 21.2, L4 3.2 -4.1 18.2, L5 3.0 -4.05 15.0, L6 2.3 -3.9 10.4, L7 1.5 -3.4 6.8,
R3 1.55 -4.7 21.8, R4 1.65 -4.95 18.4, R5 1.65 -5.0 14.6, R6 1.25 -4.7 9.8, R7 0.75 -3.9 5.4,
M3 0 -4.2 21.9, M4 0 -4.35 18.4, M5 0 -4.35 14.4, M6 0 -4.0 9.6, M7 0 -3.3 5.9,
N5 2.6 -2.35 14.8, N6 1.65 -2.35 10.4, N7 0.95 -2.4 7.0, V7 0 -2.4 6.6"""
FACE_EDGE = [(0, 2.45, 25.7, 1), (1.05, 2.6, 25.0, 1), (1.95, 2.2, 23.5, 1), (2.3, 1.65, 21.6, 1), (2.1, 1.4, 19.6, 1), (1.4, 1.55, 18.2, 1)]  # these places P once more
HEAD_AT = {words[0]: tuple(map(float, words[1:])) for words in (each.split() for each in HEAD.replace('\n', ' ').split(','))}
HALVES = {'P': (1, 2, 3, 4), 'C': (1, 2, 3, 4), 'O': (1, 2, 3, 4), 'S': (1, 2, 3, 4), 'K': (1, 2, 3, 4), 'L': (1, 2)}  # near by there is one more corner after these ones, on a smooth line
# Her face: flat in its middle, and round only at its sides. The shadow that a torch throws on it has a soft edge there; where a face turns fast it is a line.
FACE = """F1 0 2.92 23.5, B1 0.55 2.92 23.1, B2 1.45 2.72 22.9, N0 0 3.04 20.7, N1 0.5 3.0 20.45, E1 0.45 2.98 21.25, E2 1.68 2.72 20.95, E3 1.05 2.94 20.97, E4 1.05 2.95 20.6, R1 1.6 2.72 19.8,
          T0 0 3.0 19.8, T1 0.75 2.93 19.2, T2 0 2.97 19.1, J0 0 2.85 17.95, J1 0.75 2.73 18.0"""


def row_of(ring):
    """The names of the corners of one of her head's rows near by"""
    return [name for i in range(6) for name in ([f'{ring}{i}', f'{ring}{i}h'] if i in HALVES.get(ring, ()) else [f'{ring}{i}'])]


def near_head():
    c = Body({})
    c.points(HEAD, free=True)
    for ring, halves in HALVES.items():
        for i in halves:
            q = [np.array(HEAD_AT[f'{ring}{k}']) if f'{ring}{k}' in HEAD_AT and k else None for k in (i - 1, i, i + 1, i + 2)]
            q[0] = 2 * q[1] - q[2] if q[0] is None else q[0]
            q[3] = 2 * q[2] - q[1] if q[3] is None else q[3]
            c.point(f'{ring}{i}h', *((9 * (q[1] + q[2]) - q[0] - q[3]) / 16), free=True)
    for name, z, wide, front, behind in NECK[-1:]:
        for k in range(0, 9, 2):
            at = math.radians(22.5 * k)
            c.point(f'{name}{k}', 0.0 if k in (0, 8) else wide * math.sin(at), (front if k <= 4 else behind) * math.cos(at), z, free=True)
    c.grid('hair', HAIR, *(row_of(ring) for ring in 'PCOSK'))
    k, l = row_of('K'), row_of('L')
    for i in range(len(k) - 1):
        a, b = k[i:i + 2]
        to = [name for name in (f'L{a[1:]}', f'L{b[1:]}') if name in l]
        if a.endswith('h') and f'L{a[1:]}' not in l:
            c.face('hair', HAIR, (a, b, f'L{b[1:]}', f'L{a[1]}'))
        elif len(to) == 2:
            c.face('hair', HAIR, (a, b, to[1], to[0]))
        else:
            c.face('hair', HAIR, (a, b, f'L{a[1:]}'))
    c.grid('hair', HAIR, 'L3 L4 L5 L6 L7', 'R3 R4 R5 R6 R7', 'M3 M4 M5 M6 M7')
    for corners in ('L0 L1 R3 M3', 'L1 L1h L2 R3', 'L2 L2h L3 R3', 'L5 N5 N6 L6', 'L6 N6 N7 L7', 'L7 N7 V7 R7', 'R7 V7 M7', 'K5 N5 L5'):
        c.face('hair', HAIR, corners)
    # What lies in the shade below her hair, around her neck
    for corners in ('P5 C5 o4 o2', 'C5 O5 o4', 'O5 S5 o6 o4', 'S5 K5 o6', 'K5 N5 o6'):
        c.face('under', HAIR, corners)
    # Her face is calm, and its eyes are closed.
    c.points(FACE, free=True)
    for corners in ('P0 P1 B1 F1', 'P1 P1h B1', 'P1h P2 B2 B1', 'P2 P2h B2', 'P2h P3 E2 B2', 'F1 B1 E1 N0', 'B1 B2 E3 E1', 'B2 E2 E3', 'E1 N1 N0', 'E1 E4 N1', 'E4 R1 N1', 'E4 E2 R1', 'E2 P3 P3h', 'E2 P3h P4 R1',
                    'N0 N1 T0', 'N1 R1 T1', 'N1 T1 T2 T0', 'R1 P4 P4h', 'R1 P4h P5 J1', 'R1 J1 T1', 'T1 J1 J0 T2'):
        c.face('face', SKIN, corners)
    c.face('face', LID, 'E1 E3 E2 E4')
    c.face('under', SKIN, 'J0 J1 o0'), c.face('under', SKIN, 'J1 P5 o2'), c.face('under', SKIN, 'J1 o2 o0')
    c.edge(row_of('S')), c.edge(row_of('P'))
    return c


# --- Far away ----------------------------------------------------------------------------------------------------------

# Her skirt: eight folds around, which end just below the water, and at her waist a corner every 60 degrees
FAR_FOLDS = [(0, 0), (22, 1), (45, 0), (67, 1), (90, 0), (113, 1), (135, 0), (158, 1), (180, 0)]
FAR_HEM = (-0.25, 4.15, 4.0, 3.7, 0.75)  # height, half its width, how far it goes to the front and to the back, how deep the folds are
# Her body from her waist to her neck: name, height, half its width, how far it goes to the front and to the back, one corner every 60 degrees. The bodice ends in an edge (j to i) that falls to a
# point between her breasts.
RINGS = [('d', 3.3, 1.9, 1.8, 1.65), ('g', 7.6, 2.4, 2.5, 1.65), ('j', 12.6, 2.95, 3.2, 1.8), ('i', 13.45, 2.75, 2.75, 1.65), ('k', 16.0, 2.9, 1.45, 1.7), ('o', 17.6, 1.1, 0.95, 1.05)]
# Her arm: the middle of each place, how thick it is out and to the front, and which way is out there. Its first one is her shoulder, the last one is her hand, flat over the water.
FAR_ARM = [('p', (4.65, -0.15, 14.95), 1.55, 1.45, (0.6, 0, 0.8)), ('r', (5.0, 0.75, 9.3), 1.0, 1.05, (1, 0, 0.1)), ('t', (6.95, 1.85, 4.9), 0.62, 0.75, (0.65, 0, 0.75)), ('v', (9.1, 2.55, 3.6), 0.2, 0.6, (0.2, 0, 1))]
# Her wing: its upper root (r) and its lower one (q), the bend of its lower outline, the blunt tips of its three lobes from below and the notches between them: aside and row. The lobes spread from r.
FAR_WING = {'r': (2.1, 11.3), 'q': (2.1, 13.4), 'b': (8.6, 10.1), 'l': (14.7, 5.2), 'm': (15.4, 4.1), 'n': (14.4, 3.4), 's': (15.3, 2.4), 't': (14.5, 1.35), 'u': (13.1, 2.0), 'v': (12.8, 0.9), 'w': (11.2, 1.0)}
FAR_FACES = [(LOBE_ABOVE, 'ruvw'), (LOBE_BETWEEN, 'rnu'), (LOBE_BETWEEN, 'nstu'), (LOBE_BELOW, 'rqbn'), (LOBE_BELOW, 'blmn')]
# How high each corner lies in its lobe: 1 on the raised edge, 0 where the next lobe begins below it
FAR_LOBES = {LOBE_ABOVE: {'r': 0.4, 'u': 0, 'v': 0.5, 'w': 1}, LOBE_BETWEEN: {'r': 0.4, 'n': 0, 's': 0.25, 't': 0.8, 'u': 1}, LOBE_BELOW: {'r': 0.5, 'q': 0, 'b': 0, 'l': 0.1, 'm': 0.55, 'n': 1}}
FAR_DARK = 0.25  # so much light is left where it is darkest


def far_body():
    c = Body({})
    rows = []
    for name, z, wide, front, behind in RINGS:
        for k in (0, 2, 4, 6):
            at = math.radians(30 * k)
            c.point(f'{name}{k}', 0.0 if k in (0, 6) else wide * math.sin(at), (front if k <= 3 else behind) * math.cos(at), z - (2.4 if k == 0 else 0) * (name in 'ij'), free=True)
        rows.append([f'{name}{k}' for k in (0, 2, 4, 6)])
    z, wide, front, behind, deep = FAR_HEM
    for k, (angle, bottom) in enumerate(FAR_FOLDS):
        at = math.radians(angle)
        before = front if angle <= 90 else behind
        less = 1 - deep * bottom / math.hypot(wide * math.sin(at), before * math.cos(at))
        c.point(f'h{k}', 0.0 if angle in (0, 180) else wide * math.sin(at) * less, before * math.cos(at) * less, z, free=True)
    for corners in ('h0 h1 d0', 'h1 d2 d0', 'h1 h2 d2', 'h2 h3 d2', 'h3 h4 d2', 'h4 d4 d2', 'h4 h5 d4', 'h5 h6 d4', 'h6 h7 d4', 'h7 d6 d4', 'h7 h8 d6'):
        c.face('skirt', STONE, corners)
    c.edge([f'h{k}' for k in range(9)])
    for one, two in zip(rows, rows[1:]):
        for i in range(3):
            if one[0][0] == 'i' and i == 1:
                continue  # here her arm begins
            c.face('body', {'j': PALE, 'i': SKIN, 'k': SKIN}.get(one[0][0], STONE), (one[i], one[i + 1], two[i + 1], two[i]))
    before = None
    for name, place, wide, deep, out in FAR_ARM:
        out, ring = np.array(out, dtype=float) / math.sqrt(sum(v * v for v in out)), []
        for k, (o, f) in enumerate(((0.8, 0.8), (-0.8, 0.8), (-0.8, -0.8), (0.8, -0.8))):
            c.point(f'{name}{k}', *(np.array(place) + out * wide * 1.1 * o + np.array([0, deep * 1.1 * f, 0])), free=True)
            ring.append(f'{name}{k}')
        c.grid('body', SKIN, *([before + before[:1]] if before else [['k2', 'i2', 'i4', 'k4', 'k2']]), ring + ring[:1])
        before = ring
    c.face('body', SKIN, before)
    for ring in ('d', 'j', 'i'):
        c.edge([f'{ring}{k}' for k in (0, 2, 4, 6)])
    return c


def far_wing_at(name):
    return np.array(wing_there(*FAR_WING[name])) + ((-0.3, 0.2, 0) if name in 'qr' else (0, 0, 0))  # Its root is where her flatter back is.


def far_wing():
    c = Body({})
    for name in FAR_WING:
        c.point(name, *far_wing_at(name), free=True)
    for name, x, row, deep in (('back', 8.6, 6.6, 1.1), ('near', 4.2, 10.6, 0.9)):
        c.point(name, *(np.array(wing_there(x, row)) - deep * STANDS_OUT), free=True)
    for paint, corners in FAR_FACES:
        c.face('wing', paint, tuple(corners))
    for around, hub in (('blmnstuvw', 'back'), ('wrqb', 'near')):  # It is thin towards its rim.
        for one, two in zip(around, around[1:]):
            c.face('wing', BACK, (one, two, hub))
    c.face('wing', BACK, ('b', 'back', 'near')), c.face('wing', BACK, ('w', 'near', 'back'))
    c.edge(list(FAR_WING), closed=True), c.edge(('r', 'u')), c.edge(('r', 'n'))
    return c


HEAD_FAR = """P0 0 2.5 25.8, P2 1.95 2.3 23.4, P4 2.2 1.5 20.0, P5 1.5 1.55 18.2,
C0 0 1.9 26.4, C1 1.5 2.65 26.4, C2 2.85 2.6 24.5, C4 3.5 1.8 20.0, C5 2.85 1.2 17.5,
O0 0 -0.2 27.2, O1 1.8 0.5 27.7, O2 3.7 1.0 26.0, O3 4.7 0.7 23.2, O4 4.95 0.2 20.0, O5 4.3 -0.4 17.0,
K0 0 -3.0 26.5, K2 2.5 -3.0 25.7, K3 3.6 -2.9 22.5, K4 3.9 -2.9 18.4, L6 2.6 -3.7 12.5,
M4 0 -4.8 19.0, M6 0 -4.7 12.0, M7 0 -3.6 5.6, N6 2.4 -2.65 14.5, V7 0 -2.4 6.8"""


def far_head():
    c = Body({})
    c.points(HEAD_FAR, free=True)
    _, z, wide, front, behind = RINGS[-1]
    for k in (0, 2, 4, 6):
        at = math.radians(30 * k)
        c.point(f'o{k}', 0.0 if k in (0, 6) else wide * math.sin(at), (front if k <= 3 else behind) * math.cos(at), z, free=True)
    for corners in ('P0 P2 C1 C0', 'P2 C2 C1', 'P2 P4 C4 C2', 'P4 P5 C5 C4', 'C0 C1 O1 O0', 'C1 C2 O2 O1', 'C2 O3 O2', 'C2 C4 O4 O3', 'C4 C5 O5 O4',
                    'O0 O1 K0', 'O1 O2 K2 K0', 'O2 O3 K3 K2', 'O3 O4 K4 K3', 'O4 O5 K4', 'K0 K2 K3 M4', 'K3 K4 M4', 'K4 L6 M6 M4', 'L6 N6 V7 M7', 'L6 M7 M6', 'K4 N6 L6'):
        c.face('hair', HAIR, corners)
    for corners in ('P5 C5 o2', 'C5 O5 o4 o2', 'O5 K4 N6 o4'):
        c.face('under', HAIR, corners)
    c.points('N0 0 3.5 21.0, J0 0 2.75 18.0', free=True)
    for corners in ('P0 P2 N0', 'P2 P4 N0', 'N0 P4 P5 J0'):
        c.face('face', SKIN, corners)
    c.face('under', SKIN, 'J0 P5 o2 o0')
    c.edge('P0 P2 P4 P5')
    return c


def folds(p):
    """Near by: how deep a place of her skirt lies in a fold, and a place of her bodice in one of the two that go across it, from 0 to 1"""
    angle, z = np.degrees(np.arctan2(np.abs(p[:, 0]), p[:, 1])), p[:, 2]
    below = pointed(np.clip(angle, 0, 67.5))
    long = np.interp(angle, *zip(*FOLDS)) * np.interp(z, [-2, 0, 1.5, 3.2, 3.3], [0, 1, 1, 0.7, 0])
    return long, (z > 5.5) * np.maximum(swell(z + 0.8 * below - 11.4, 0.8), 0.7 * swell(z + 0.4 * below - 8.2, 1.2))


def far_folds(p):
    """Far away: how deep a place of her skirt lies in a fold, from 0 to 1"""
    return np.interp(np.degrees(np.arctan2(np.abs(p[:, 0]), p[:, 1])), *zip(*FAR_FOLDS)) * (p[:, 2] < 3.4)


def nearest(p, places):
    """Which of these places each corner is nearest to"""
    aside = np.column_stack([np.abs(p[:, 0]), p[:, 1], p[:, 2]])
    return np.argmin([length(aside - np.array(place)) for place in places], axis=0)


def in_lobe(p, paint):
    """Far away: how high in its lobe a place of her wing lies, from 0 to 1. Between the corners it goes straight."""
    at = np.array([np.abs(p[:, 0]), FIRST + UP * p[:, 1] - OUT * p[:, 2]])
    best, high = np.full(len(p), -np.inf), np.zeros(len(p))
    for corners in (corners for one, corners in FAR_FACES if one == paint):
        for three in (corners[:3], corners[0] + corners[2:])[:len(corners) - 2]:
            a, b, c = (np.array(FAR_WING[name]) for name in three)
            along, aside = np.linalg.solve(np.column_stack([b - a, c - a]), at - a[:, None])
            parts = np.array([1 - along - aside, along, aside])
            inside = parts.min(axis=0)
            high = np.where(inside > best, np.array([FAR_LOBES[paint][name] for name in three]) @ parts, high)
            best = np.maximum(best, inside)
    return np.clip(high, 0, 1)


def in_hood(p):
    """Far away: how deep a place of her face lies in the shade of her hair, from 0 to 1. Her nose is out of it, and her chin nearly."""
    x, z = np.abs(p[:, 0]), p[:, 2] - 21.2
    return np.clip(np.hypot(x / 2.1, z / np.where(z > 0, 4.6, 8.0)), 0, 1) ** 1.5 * (p[:, 2] > 17.9)


def stands_out(p):
    """How far a place of her wing stands out from its plane"""
    return 0.279 * p[:, 0] + 0.96 * p[:, 1] + 0.806


def tone(p, normal, light, out, paint, near=False):
    """She is one stone. Light has worn it on the roll of hair around her face, on her crown, her shoulders, her breast and the upper edge of her wings. What looks away or lies deep is darker."""
    pale, dark = pale_and_dark(normal)
    x, z = np.abs(p[:, 0]), p[:, 2]
    aside = np.column_stack([x, p[:, 1], z])
    # Her hair is told apart by its carving: its roll is worn, and where that begins at her face and ends in a crease it is darker. From behind a few strands go down her back.
    forward = p[:, 1] + 0.17 * np.maximum(26 - z, 0) - 0.95 * np.minimum(x, 1.5)
    on = np.interp(forward, [-4.6, -3.4, -2.1, -0.1, 0.9, 1.8], [0.45, 0.35, 0.70, 0.18, 0.0, 0.0])
    crease = 0.55 * swell(near_line(aside, FACE_EDGE)[0], 0.55) if near else 0
    on = np.where(forward < 0, on * (1 - 0.75 * ease(24.5, 26.5, z)), on) + crease
    parting = swell(x, 0.4) * (z > 24.5)
    around = np.degrees(np.arctan2(x, -p[:, 1] - 0.3))
    strands = 0.1 * np.cos(np.radians(around * 9)) * (p[:, 1] < -3.2)
    shoulders = swell(length(aside - np.array([5.3, 0.0, 16.4])), 2.0)
    # Her throat lies in the shade of her chin, and her bodice below her breasts
    shade = 0.35 * swell(z - 14.8, 1.8) * ease(2.2, 1.0, x) + 0.4 * swell(z - 6.8, 1.5) * (x < 3.2) + 0.5 * swell(z - 2.7, 0.6) + 0.45 * swell(z - 4.6, 0.9)
    # Her face lies in the shade of her hair, her nose least. Below her chin and at the inner sides of her arms it is darkest, on her shoulders and her hands light.
    face = z > 18.4
    skin = np.where(face, 0.30 + 0.25 * ease(1.5, 2.3, x) + 0.3 * ease(23.6, 25.6, z) - 0.15 * swell(x, 0.6) * swell(z - 21.0, 1.6), 0.28 - 0.32 * shoulders + 0.6 * swell(z - 17.4, 1.5) * (x < 2.4)) - 0.12 * pale + 0.35 * dark
    if near:  # Between a tenth and nine tenths her paint is one gold: only what is worn is paler, and only what lies deep is darker.
        long, across = folds(p)
        stone = np.where(z < 3.3, 0.74 + 0.34 * long, 0.62 + 0.45 * across + 0.2 * swell(z - 4.9, 0.8)) - 0.15 * pale + 0.1 * dark
        wing = np.interp(stands_out(p), [-0.2, -0.05, 0.12, 0.33, 0.55], [1.0, 0.94, 0.6, 0.1, 0.0]) + 0.1 * dark
        hair = on + 0.14 * swell(x, 0.9) * (z > 24.5) - 0.1 * pale + 0.15 * dark + strands  # The groove itself shows her parting.
        return np.select([paint == HAIR, paint == STONE, paint == MOSSY, paint == WING, paint == STEP, paint == BACK, paint == PALE, paint == SKIN, paint == LID],
                         [hair, stone, 0.5 + 0.3 * dark, wing, 1.0 + 0 * dark, 0.45 - 0.2 * pale + 0.3 * dark, np.where(z < 5, 0.12 + 0.5 * ease(0.3, 1.4, x), 0.0), skin, 0.9 + 0 * dark], 0.45)
    fold = far_folds(p)
    for one in FAR_LOBES:
        skin = np.where(paint == one, np.interp(in_lobe(p, one), [0, 0.5, 0.8, 1], [1.05, 0.8, 0.4, -0.5]), skin)
    skin = np.where((paint == SKIN) & (z > 17.9), 0.35 + 0.75 * in_hood(p), skin)
    return np.select([paint == STONE, paint == PALE, paint == HAIR, (paint == SKIN) | (paint >= LOBE_ABOVE), paint == LID, paint == MOSSY, paint == GAP, paint == BACK],
                     [np.where(z < 3.35, 0.72 + 0.4 * fold, 0.42 - 0.25 * pale + 0.25 * dark + 0.6 * shade), 0.0 * z, on + 0.4 * parting - 0.1 * pale + 0.15 * dark + strands, skin, 0.9 + 0 * dark,
                      0.5 + 0.3 * dark, 0.45 + 0 * dark, 0.45 - 0.2 * pale + 0.3 * dark], 0.5)


def shade_on_skin(p, light):
    """Little light gets below her chin."""
    return light * (1 - 0.45 * swell(p[:, 2] - 17.2, 1.1) * (np.abs(p[:, 0]) < 2.4))


def shade_in_folds(p, light):
    """and less to the bottom of a fold"""
    long, across = folds(p)
    return light * (1 - 0.42 * long - 0.3 * across)


def far_shade(p, light):
    """Far away the same, but stronger, for one sees her small: less light to the bottom of a fold and to the sides of her body"""
    return light * (1 - (1 - FAR_DARK) * np.maximum(far_folds(p), 0.8 * ((np.abs(p[:, 0]) > 1.5) & (p[:, 2] > 3.4))))


def far_shade_on_skin(p, light):
    """to her face below her hair, and to the inner side of her arms"""
    middles, outs = np.array([arm[1] for arm in FAR_ARM]), np.array([arm[4] for arm in FAR_ARM], dtype=float)
    near, aside = nearest(p, middles), np.column_stack([np.abs(p[:, 0]), p[:, 1], p[:, 2]])
    inside = ((aside - middles[near]) * outs[near]).sum(axis=1) < 0
    return light * (1 - (1 - FAR_DARK) * np.where(p[:, 2] > 17.9, in_hood(p), 0.7 * (inside & (p[:, 2] < 15.5) & (np.abs(p[:, 0]) > 2.6))))


def far_shade_on(paint):
    """and to the lower side of each lobe"""
    return lambda p, light: light * (FAR_DARK + (1 - FAR_DARK) * in_lobe(p, paint))


def shade_on_wing(p, light):
    """and into the hollows of her wings, below the edge of the lobe above"""
    return light * np.interp(stands_out(p), [-0.22, -0.1, 0.05, 0.3], [0.55, 0.72, 0.9, 1.0])


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    fairy = Figure('fairy')
    near, far = [near_body().begin(), near_head().begin(), near_wing().begin()], [far_body().begin(), far_head().begin(), far_wing().begin()]
    fairy.build(near, lambda *all_of_it: tone(*all_of_it, near=True), soft=('face', 'hair', 'skirt'), lit={SKIN: shade_on_skin, STONE: shade_in_folds, WING: shade_on_wing, STEP: shade_on_wing})
    fairy.build(far, tone, soft=('face', 'skirt'), lit={SKIN: far_shade_on_skin, STONE: far_shade, **{paint: far_shade_on(paint) for paint in FAR_LOBES}})
    for grade in fairy.grades:  # all her stone is one paint in the file
        grade['paints'] = np.array([0, 0, 0, 0, 1, 2, 3, 0, 0, 0, 0, 0, 0])[grade['paints']]
    size = write(out / 'everywhere/fairy.glb', fairy.grades, fairy.views, __file__)
    fairy.say(f'{size} bytes')
