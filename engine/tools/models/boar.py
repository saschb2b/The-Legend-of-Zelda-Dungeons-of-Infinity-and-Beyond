"""The great boar over a door of the fortress (12:39 and 12:40): it glares out from below a lintel with three leaves and two framed triangles, between two pillars. Its red hide lies in heavy folds, which all
come out from below the lintel at its temple: one below its eye, one to its mouth, and three around its cheek down to its jaw. The drawing lies at the columns 126 to 133 and the rows 84 to 86 of the
original's sheet, 64 pixels wide and 24 high.

  blender -b --factory-startup -t 4 -P engine/tools/models/boar.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

STONE, SMOOTH, RED, IRIS, DARK, TUSK, FRAME, WHITE = range(8)

# It looks up to the viewer by so much. The places of its face are aside from its middle, down from its top and out of it, as somebody sees it who stands before it.
LOOKS_UP, VIEWER = 0.35, (0, -0.386, 0.922)
# The lintel above it: how far it stands out of the wall and how far down it goes. The framed triangles stand out farther, and the leaves.
OUT, LOW, WEDGE_OUT, LEAF = 4.2, 6.3, 5.9, 1.25


def there(q):
    return from_looking_up(q, LOOKS_UP, 0)


def back(p):
    return looking_up(p, LOOKS_UP, 0)


def at(x, row, z, *more):
    """A place of its face by the row of the drawing in which one sees it"""
    return (x, 1.158 * row - 0.418 * z, z, *more)


def hung(x, row, out):
    """The same for a place that is so far out of the wall. Without a row it is just below the lintel."""
    return tuple(back(np.array([(x, LOW + 0.08 if row is None else 1.455 * row - 0.925 * out, out)]))[0])


def places(text):
    """'name x row out', separated by commas, as places of its face by name. A row "-" is just below the lintel."""
    out = {}
    for each in text.replace('\n', ' ').split(','):
        name, x, row, far = each.split()
        out[name] = hung(float(x), None if row == '-' else float(row), float(far))
    return out


EYES, EYE_WAY, EYE_DOWN, EYE_SIZE = at(9.6, 9.6, 0.1), (0.22, -0.12, 1), (0.30, 1, 0), (5.4, 4.1, 1.8)
# Its snout: rings around it (how far out, how far down its middle is, half its width and height), and the disc at its end: where, how far it looks up, half its size, that of its hollow, how thick it is and how deep that hollow is
SNOUT = ((1.2, 12.0, 4.4, 4.5), (5.0, 12.1, 4.6, 4.9), (8.8, 12.8, 4.9, 4.2), (3.2, 12.1, 4.35, 4.4), (7.0, 12.3, 4.85, 4.8))
DISC, DISC_WAY, DISC_SIZE, FLAT, RIM, DEEP = at(0, 17.3, 13.0), 0.06, (7.4, 5.7), (5.7, 4.1), 2.0, 0.8
NOSTRIL = [(0.9, -0.6), (2.4, -0.85), (4.3, 1.45), (3.9, 2.65), (1.1, 2.65)]
TUSKS = [at(6.9, 20.7, 7.2, 1.35), at(9.7, 22.2, 9.4, 1.65), at(12.7, 19.6, 10.0, 1.3), at(14.0, 15.0, 9.2, 0.12)]
# The folds of its hide. Lines along them: on their ridges and in the grooves between them
HIDE = places('''U1 8.0 13.0 8.4, U2 10.7 12.3 7.7, U3 13.3 9.9 5.6, U4 15.6 - 2.6, K1 8.4 14.9 10.8, K2 11.9 13.9 9.9, K3 14.9 11.0 7.7, K4 17.3 - 3.8,
    V0 5.0 17.2 10.0, V1 9.2 16.7 9.0, V2 12.8 15.5 7.9, V3 16.0 12.5 5.7, S 18.0 9.2 4.0, V5 18.6 - 2.2, M1 9.8 18.7 12.2, M2 13.5 17.3 11.0, M3 16.7 14.2 8.4,
    N1 10.4 20.8 10.4, N2 14.6 19.1 8.9, N3 17.5 16.1 7.0, N4 18.7 12.6 5.4, Q3 18.2 16.5 7.5, Q2 17.0 19.7 10.3, Q1 13.9 22.4 11.6, T3 9.8 24.3 11.4, P3 18.9 16.5 6.6, P2 18.3 19.8 8.6, P1 15.4 22.9 9.0,
    C0 19.7 - 3.7, C1 20.6 9.7 6.2, C2 21.1 13.0 8.0, C3 21.0 16.4 9.0, C4 20.0 19.6 9.4, C5 17.8 22.3 9.4, T2 13.4 24.4 8.4,
    G0 20.9 - 1.9, G1 22.3 9.5 3.8, G2 23.2 12.9 4.8, G3 23.2 16.4 5.4, G4 22.1 19.7 5.6, G5 19.9 22.4 5.6, D0 21.8 - 2.5, D1 23.5 9.4 4.6, D2 24.4 12.9 5.6, D3 24.4 16.5 6.2, D4 23.3 20.1 6.4, D5 20.8 22.9 6.2,
    T1 17.4 24.2 5.6, W0 22.5 - 0, W1 24.6 9.3 0, W2 25.2 12.9 0, W3 25.1 16.5 0, W4 23.9 20.0 0, W5 21.1 22.4 0''')
RIDGES = ['K1 K2 K3 K4', 'M1 M2 M3 S', 'N4 Q3 Q2 Q1 T3', 'C0 C1 C2 C3 C4 C5 T2', 'D0 D1 D2 D3 D4 D5 T1']
GROOVES = ['V0 V1 V2 V3 S V5', 'N1 N2 N3 N4 S', 'T2 P1 P2 P3 N4', 'G0 G1 G2 G3 G4 G5 T1']


# --- Its form --------------------------------------------------------------------------------------------------------

def of_eye(q):
    """Along the eye, down, and out of it"""
    return turned(q, EYES, frame(EYE_WAY, EYE_DOWN))


def of_disc(q):
    """Aside, down along the disc of its snout, and out of it"""
    c, s = np.cos(DISC_WAY), np.sin(DISC_WAY)
    y, z = q[:, 1] - DISC[1], q[:, 2] - DISC[2]
    return q[:, 0], y * c + z * s, z * c - y * s


def on_disc(x, down, out):
    c, s = math.cos(DISC_WAY), math.sin(DISC_WAY)
    return x, DISC[1] + down * c - out * s, DISC[2] + down * s + out * c


def on_ellipse(around, size, out):
    a = math.radians(around)
    return on_disc(size[0] * math.sin(a) * (1 - 0.1 * math.cos(a)), -size[1] * math.cos(a), out)  # wider below


FORMS = {'=eye': lambda q: ball(of_eye(q), (0, 0, 0), EYE_SIZE)}


# --- Its surface -----------------------------------------------------------------------------------------------------

def seen(text):
    """'name x row z' as 'name x y z': places by the row of the drawing in which one sees them"""
    out = []
    for each in text.replace('\n', ' ').split(','):
        name, *numbers = each.split()
        out.append(' '.join([name, *(f'{number:.4f}' for number in at(*map(float, numbers)))]))
    return ', '.join(out)


def bulged(c, one, two, lift):
    """Between two lines of corners the near level is round: its new corners stand out there by `lift` of the way from one line to the other. Whoever looks along them has the second line on the right."""
    one, two = one.split(), two.split()
    a, b = (np.array([c.at[c.names[name]] for name in row], dtype=float) for row in (one, two))

    def half(q, i):
        before, after = q[i - 1] if i else 2 * q[0] - q[1], q[i + 2] if i + 2 < len(q) else 2 * q[-1] - q[-2]
        return (9 * (q[i] + q[i + 1]) - before - after) / 16

    def out(p, q, along):
        way = np.cross(along, q - p)
        place = there(((p + q) / 2 + lift * length(q - p) * way / max(length(way), 1e-9))[None])
        if place[0, 2] < OUT + 0.2:
            place[0, 1] = max(place[0, 1], LOW + 0.06)
        return back(place)[0]
    for i in range(len(one)):
        low, high = max(i - 1, 0), min(i + 1, len(one) - 1)
        if one[i] != two[i]:
            c.near_by(out(a[i], b[i], a[high] - a[low] + b[high] - b[low]), *c.row((one[i], two[i])))
        if i + 1 < len(one):
            c.near_by(out(half(a, i), half(b, i), a[i + 1] - a[i] + b[i + 1] - b[i]), *dict.fromkeys(c.row((one[i], one[i + 1], two[i + 1], two[i]))))


def carved(c, line, deep):
    """In the near level a groove runs along this ridge and makes two strands of it."""
    line, down = line.split(), deep * np.array(VIEWER)
    q = np.array([c.at[c.names[name]] for name in line], dtype=float)
    for i in range(len(line) - 1):
        much = min(1, 0.4 + 0.6 * i)
        if i:
            c.near_by(q[i] - down, *c.row(line[i:i + 1]))
        after = q[i + 2] if i + 2 < len(q) else 2 * q[-1] - q[-2]
        before = q[i - 1] if i else 2 * q[0] - q[1]
        c.near_by((9 * (q[i] + q[i + 1]) - before - after) / 16 - down * much * (0.5 if i + 2 == len(line) else 1), *c.row((line[i], line[i + 1])))


def head_cage():
    c = Cage(FORMS, there, back)
    for name, place in HIDE.items():
        c.point(name, *place, free=True)
    # Its snout: six corners around it at three places along it, from the top of the middle down to its lower side. Two corners of the first ring are the inner end of the fold below its eye.
    around = (0, 36, 76, 104, 134, 180)

    def on_snout(i, a):
        z, middle, wide, high = SNOUT[i]
        aside, up = math.sin(math.radians(a)), math.cos(math.radians(a))
        return wide * abs(aside) ** 0.75, middle - high * math.copysign(abs(up) ** 0.75, up), z + (0, 3.4, 1.0, 0, 2.2)[i] * ease(70, 130, a)
    rows = [[f'{letter}{i}' for i in range(6)] for letter in 'aef']
    c.points(seen('a3 4.9 13.0 4.9, a4 5.2 15.0 6.5'), free=True)
    c.point('a5', 0, *at(0, 17.0, 3.6)[1:], free=True)
    for i, ring in enumerate(rows):
        for name, a in zip(ring, around):
            if name not in c.names:
                c.point(name, *on_snout(i, a), free=True)
        for one, two, a, b in zip(ring, ring[1:], around, around[1:]):
            if i or two in ('a1', 'a2'):
                c.near_by(on_snout(i, (a + b) / 2), *c.row((one, two)))
    for one, two in zip(rows, rows[1:]):
        c.grid('bridge', STONE, ' '.join(one), ' '.join(two))
    for i, (one, two) in enumerate(zip(rows, rows[1:]), 3):  # a roll of skin lies across it
        for k, a in enumerate(around if i == 4 else around[:3]):
            c.near_by(on_snout(i, a), *c.row((one[k], two[k])))
            if k:
                c.near_by(on_snout(i, (around[k - 1] + a) / 2), *c.row((one[k - 1], one[k], two[k], two[k - 1])))
    # The disc at its end: behind, its rim, and its sunk middle with two nostrils
    disc = (0, 30, 60, 90, 120, 150, 180)
    for letter, size, out in (('b', (DISC_SIZE[0] - 0.4, DISC_SIZE[1] - 0.3), -RIM), ('d', (DISC_SIZE[0] - 0.6, DISC_SIZE[1] - 0.5), 0), ('h', FLAT, -DEEP)):
        for i, a in enumerate(disc):
            c.point(f'{letter}{i}', *on_ellipse(a, size, out), free=True)
        for i in range(6):
            c.near_by(on_ellipse(disc[i] + 15, size, out), *c.row((f'{letter}{i}', f'{letter}{i + 1}')))
    for i, a in enumerate(disc):  # the round side of its rim, which only the near level has
        c.near_by(on_ellipse(a, DISC_SIZE, -0.75), *c.row((f'b{i}', f'd{i}')))
        if i < 6:
            c.near_by(on_ellipse(a + 15, DISC_SIZE, -0.75), *c.row((f'b{i}', f'b{i + 1}', f'd{i + 1}', f'd{i}')))
    for corners in ('f0 f1 b1 b0', 'f1 f2 b2 b1', 'f2 f3 b3 b2', 'f3 f4 b4 b3', 'f4 b5 b4', 'f4 f5 b6 b5'):
        c.face('bridge', STONE, corners)
    c.grid('rim', SMOOTH, *(' '.join(f'{letter}{i}' for i in range(7)) for letter in 'bd'))
    c.grid('rim', SMOOTH, *(' '.join(f'{letter}{i}' for i in range(7)) for letter in 'dh'), still='across')
    c.edge(' '.join(f'h{i}' for i in range(7)))
    for i, (x, down) in enumerate(NOSTRIL):
        c.point(f'n{i}', *on_disc(x, down, -DEEP), free=True)
    for i, (x, down) in enumerate(((1.6, -1.0), (3.6, 0.15), (4.45, 2.15), (2.5, 2.95), (0.7, 1.1))):
        c.near_by(on_disc(x, down, -DEEP), *c.row((f'n{i}', f'n{(i + 1) % 5}')))
    flat = {'h0 h1 n1 n0': ('h0 h0-h1 n0', 'h0-h1 n0-n1 n0', 'h0-h1 h1 n1 n0-n1'), 'h1 h2 n1': ('h1 h1-h2 h2 n1',), 'h2 h3 n2 n1': ('h2 n1-n2 n1', 'h2 h2-h3 n2 n1-n2', 'h2-h3 h3 n2'),
            'h3 h4 n3 n2': ('h3 h3-h4 n2-n3 n2', 'h3-h4 h4 n3 n2-n3'), 'h4 h5 n3': ('h4 h4-h5 h5 n3',), 'h5 h6 n4 n3': ('h5 n3-n4 n3', 'h5 h5-h6 n4 n3-n4', 'h5-h6 h6 n4'),
            'h0 n0 n4 h6': ('h0 n0 n0-n4', 'h0 n0-n4 n4', 'h0 n4 h6')}
    for corners, near in flat.items():
        c.face('disc', STONE, corners, cut=[('disc', STONE, each) for each in near])
    for corners, near in {'n0 n1 n2 n4': ('n0 n0-n1 n1 n0-n4', 'n0-n4 n1 n1-n2 n4', 'n4 n1-n2 n2 n3-n4'), 'n2 n3 n4': ('n3-n4 n2 n2-n3 n3',)}.items():
        c.face('disc', DARK, corners, cut=[('disc', DARK, each) for each in near])
    # Its eyes go up behind the lintel, which cuts them off. A red iris in the inner corner, and a dark gap to the fold below
    c.points(seen('t1 5.6 6.9 0.8, t2 8.4 6.6 0.3, t3 12.0 6.6 -0.4, t4 14.7 7.3 -0.9, o3 12.6 9.7 0.7, o2 10.3 11.7 1.2, o1 7.9 12.2 1.5, o0 5.0 11.8 1.5, v 8.4 9.8 1.8'), on='=eye')
    for corners in ('t1 t2 v o0', 'o0 v o1'):
        c.face('=eye', IRIS, corners)
    for corners in ('t2 t3 o2 v', 'v o2 o1', 't3 t4 o3 o2'):
        c.face('=eye', WHITE, corners)
    c.line('t1 t2 t3 t4'), c.line('t4 o3 o2 o1 o0 t1'), c.line('t2 v o1')
    for corners in ('o0 o1 U1 a3', 'o1 o2 U2 U1', 'o2 o3 U3 U2', 'o3 t4 U4 U3', 't1 o0 a2 a1', 'o0 a3 a2'):
        c.face('gap', DARK, corners)
    # The tusks grow out of the end of the fold to its mouth.
    for name, place in zip(('gu', 'gf', 'gd', 'gb'), rings(TUSKS, (0.15,), (-90, 0, 90, 180), VIEWER)[0]):
        c.point(name, *place, free=True)
    for sides, place in zip(('gu gf', 'gf gd'), rings(TUSKS, (0.15,), (-45, 45), VIEWER)[0]):
        c.near_by(place, *c.row(sides))
    # Its folds
    c.points(seen('j0 0 21.4 6.4, j1 5.4 21.2 6.4, l0 0 23.4 7.3, l1 5.4 23.3 6.9, m0 0 25.0 6.0, m1 6.1 24.9 5.6'), free=True)
    for corners in ('a3 U1 K1 a4', 'U1 U2 K2 K1', 'U2 U3 K3 K2', 'U3 U4 K4 K3', 'a4 K1 V1 V0', 'K1 K2 V2 V1', 'K2 K3 V3 V2', 'K3 S V3', 'K3 K4 V5 S',
                    'V0 V1 M1 gu', 'V1 V2 M2 M1', 'V2 V3 M3 M2', 'V3 S M3', 'gu M1 N1 gb', 'M1 M2 N2 N1', 'M2 M3 N3 N2', 'M3 S N4 N3',
                    'N3 N4 Q3', 'N2 N3 Q3 Q2', 'N1 N2 Q2 Q1', 'gb N1 Q1 T3', 'Q3 N4 P3', 'Q2 Q3 P3 P2', 'Q1 Q2 P2 P1', 'T3 Q1 P1 T2',
                    'V5 C0 C1 S', 'S C1 C2 N4', 'N4 C2 C3 P3', 'P3 C3 C4 P2', 'P2 C4 C5 P1', 'P1 C5 T2', 'C0 G0 G1 C1', 'C1 G1 G2 C2', 'C2 G2 G3 C3', 'C3 G3 G4 C4', 'C4 G4 G5 C5', 'C5 G5 T1', 'C5 T1 T2',
                    'G0 D0 D1 G1', 'G1 D1 D2 G2', 'G2 D2 D3 G3', 'G3 D3 D4 G4', 'G4 D4 D5 G5', 'G5 D5 T1', 'D0 W0 W1 D1', 'D1 W1 W2 D2', 'D2 W2 W3 D3', 'D3 W3 W4 D4', 'D4 W4 W5 D5',
                    'gb T3 gd', 'gd T3 m1 l1', 'gd l1 j1 gf', 'gf j1 V0 gu', 'a5 a4 V0', 'a5 V0 j1 j0', 'j0 j1 l1 l0', 'l0 l1 m1 m0'):
        c.face('hide', RED, corners)
    c.edge('a3 U1 U2 U3 U4')
    for line in ('a4 K1 K2 K3 K4', 'gu M1 M2 M3 S', *RIDGES[2:], 'W0 W1 W2 W3 W4 W5', 'l0 l1 gd'):
        c.line(line)
    for line in ('V0 V1 V2 V3 S V5', 'gb N1 N2 N3 N4 S', *GROOVES[2:]):
        c.edge(line)
    c.edge('D3 D4 D5 T1 T2 T3 m1 m0')
    for one, two in (('a3 U1 U2 U3 U4', 'a4 K1 K2 K3 K4'), ('a4 K1 K2 K3', 'V0 V1 V2 V3'), ('V0 V1 V2 V3 S', 'gu M1 M2 M3 S'), ('gu M1 M2 M3 S', 'gb N1 N2 N3 N4'), ('N1 N2 N3 N4', 'Q1 Q2 Q3 N4'), ('Q1 Q2 Q3 N4', 'P1 P2 P3 N4'),
                     ('C0 C1 C2 C3 C4 C5 T2', 'V5 S N4 P3 P2 P1 T2'), ('G0 G1 G2 G3 G4 G5', 'C0 C1 C2 C3 C4 C5'), ('D0 D1 D2 D3 D4 D5 T1', 'G0 G1 G2 G3 G4 G5 T1')):
        bulged(c, one, two, 0.16)
    carved(c, 'C0 C1 C2 C3 C4 C5 T2', 0.5)
    c.point('tip', *TUSKS[-1][:3], free=True)
    c.tube('tusk', TUSK, 'x', TUSKS, (0.75, 1.4, 2.1), 'gu gf gd gb', 'tip', 0.15, VIEWER)
    # Back to the wall
    c.place('X0 0 25.5 0, X1 9.5 26.5 0, X2 13.4 28 0, X3 17.6 29.8 0, Y0 0 6.6 0, Y1 5.6 6.6 0, Y2 15.0 6.6 0', free=True)
    for corners in ('D5 W5 X3 T1', 'T1 X3 X2 T2', 'T2 X2 X1 T3', 'T3 X1 m1', 'm1 X1 X0 m0'):
        c.face('back', RED, corners)
    for corners in ('Y0 Y1 a1 a0', 'Y1 t1 a1', 'Y1 Y2 t3 t2', 'Y1 t2 t1', 'Y2 t4 t3', 'Y2 U4 t4'):
        c.face('back', DARK, corners)
    return c


def frame_cage(fine):
    """The lintel with its leaves and triangles, and the two stones of a pillar on each side. The near level has a narrow edge around each of them."""
    c, edge = Cage({}, there, back), 0.45 if fine else 0.0

    def put(name, x, y, z):
        c.place(f'{name} {x} {y} {z}', free=True)
    tip, slope = 7.6, (25.3 - 20.0) / 7.6
    columns = (0, 8.9, 20.0, 30.6, 31.6)
    for i, x in enumerate(columns):
        inner = x + slope * edge * (i == 2) - slope * edge * (i == 3)
        put(f't{i}', x, 0, 0), put(f'e{i}', inner, edge, OUT)
        if fine:
            put(f's{i}', x, 0, OUT - edge)
        if i in (2, 3):
            put(f'o{i}', inner, edge, WEDGE_OUT)
            if fine:
                put(f'q{i}', x, 0, WEDGE_OUT - edge)
    s, q = ('s', 'q') if fine else ('e', 'o')
    # Its top, and the narrow edge in front of that
    for i in range(4):
        c.face('lintel', FRAME, f't{i} t{i + 1} {s}{i + 1} {s}{i}')
        if fine and i != 2:
            c.face('lintel', FRAME, f's{i} s{i + 1} e{i + 1} e{i}')
    c.face('lintel', FRAME, f'{s}2 {s}3 {q}3 {q}2')
    if fine:
        c.face('lintel', FRAME, 'q2 q3 o3 o2'), c.face('lintel', FRAME, 's2 q2 o2 e2'), c.face('lintel', FRAME, 's3 q3 o3 e3')
    # The leaves
    cuts = ((0.13, 0.95, 0.7), (0.34, 1.6, 1.05), (0.6, 1.55, 1.0), (0.83, 0.85, 0.65)) if fine else ((0.24, 1.7, 1.1), (0.62, 1.65, 1.05))
    put('E0', 0, LOW, OUT), put('E1', 4.4, LOW, OUT), put('K', 25.3, LOW, OUT), put('E4', 31.6, LOW, OUT)
    sides = {}
    for name, (x0, y0), (x1, y1), top, end in (('M', (0, edge), (0, LOW), 'e0', 'E0'), ('L', (8.9, edge), (4.4, LOW), 'e1', 'E1')):
        way = unit(np.array([x1 - x0, y1 - y0], dtype=float))
        right, left, middle, more = [top], [top], [top], [[top], [top]]
        for i, (far, wide, high) in enumerate(cuts):
            x, y = x0 + (x1 - x0) * far, y0 + (y1 - y0) * far
            for letter, much, up, row in (('r', 1, 0, right), ('l', -1, 0, left), ('m', 0, 1, middle), ('u', 0.6, 0.75, more[0]), ('w', -0.6, 0.75, more[1])):
                if (name == 'M' and much < 0) or (abs(much) == 0.6 and not fine):
                    continue
                put(f'{name}{letter}{i}', x + way[1] * wide * much, y - way[0] * wide * much, OUT + LEAF * high * up)
                row.append(f'{name}{letter}{i}')
        for row in (right, left, middle, *more):
            row.append(end)
        across = [row for row in ((right, more[0], middle) if name == 'M' else (right, more[0], middle, more[1], left)) if len(row) > 2]
        for a, b in zip(across, across[1:]):
            for i in range(len(a) - 1):
                c.face('leaf', FRAME, list(dict.fromkeys((a[i], a[i + 1], b[i + 1], b[i]))))
        sides[name] = right, left
        for row in (right, left) if name == 'L' else (right,):
            c.edge(row)
    # The front of the lintel around them
    (inner, _), (outer, other) = sides['M'], sides['L']
    for i in range(len(inner) - 1):
        c.face('front', FRAME, (inner[i], other[i], other[i + 1], inner[i + 1]))
    c.face('front', FRAME, ('e1', 'e2', 'K', outer[1]))
    for one, two in zip(outer[1:], outer[2:]):
        c.face('front', FRAME, (one, 'K', two))
    c.face('front', FRAME, 'e3 e4 E4 K')
    # The triangles: a frame and its sunk middle
    put('O', 25.3, tip, WEDGE_OUT)
    for name, x, y in (('i2', 22.7, 1.6), ('i3', 27.9, 1.6), ('i4', 25.3, 5.3)):
        put(name, x, y, WEDGE_OUT), put(f'{name}b', 25.3 + (x - 25.3) * 0.82, 2.8 + (y - 2.8) * 0.82, WEDGE_OUT - 1.0)
    c.face('wedge', FRAME, 'o2 o3 i3 i2'), c.face('wedge', FRAME, 'o3 O i4 i3'), c.face('wedge', FRAME, 'O o2 i2 i4')
    c.face('wedge', FRAME, 'i2 i3 i3b i2b'), c.face('wedge', FRAME, 'i3 i4 i4b i3b'), c.face('wedge', FRAME, 'i4 i2 i2b i4b'), c.face('wedge', FRAME, 'i2b i3b i4b')
    c.face('wedge', FRAME, 'e2 o2 O K'), c.face('wedge', FRAME, 'o3 e3 K O')
    c.edge('o2 O o3'), c.edge('i2 i3 i4', closed=True), c.edge('i2b i3b i4b', closed=True), c.edge('e2 K e3')
    # Below and beside it
    put('B0', 0, LOW, 0), put('B1', 25.3, LOW, 0), put('B2', 31.6, LOW, 0)
    for corners in ('E0 E1 B0', 'E1 K B1 B0', 'K E4 B2 B1', 't4 e4 E4 B2') + (('t4 s4 e4',) if fine else ()):
        c.face('lintel', FRAME, corners)
    for b, (out, corners) in enumerate(((2.4, [(25.8, LOW), (31.2, LOW), (31.2, 18.5), (25.8, 18.5)]), (2.8, [(25.5, 19.1), (31.4, 19.1), (31.4, 31.0), (25.5, 31.0)]))):
        around = np.array(corners)
        middle = around.mean(axis=0)
        inside = around - np.sign(around - middle) * edge
        rows = []
        for letter, line, z in (('p', around, 0), ('q_', around, out - edge), ('r_', inside, out)) if fine else (('p', around, 0), ('q_', around, out)):
            rows.append([f'{letter}{b}{i}' for i in range(4)])
            for name, (x, y) in zip(rows[-1], line):
                put(name, x, y, z)
        c.grid(f'stone{b}', FRAME, *(row + row[:1] for row in rows))
        c.face(f'stone{b}', FRAME, rows[-1])
    return c


def tone(p, normal, light, out, paint):
    """What looks up is pale, most of all on the ridges of its folds, on the rim of its snout and on the lintel, and what looks down is dark, most of all in the grooves."""
    q = back(p)
    q[:, 0] = np.abs(q[:, 0])
    pale, dark = pale_and_dark(normal, True)
    hide = paint == RED
    ridge, groove = (np.min([near_line(q, [(*HIDE[name], 1) for name in line.split()])[0] for line in lines], axis=0) for lines in (RIDGES, GROOVES))
    below = hide * ease(21.8, 22.6, (q[:, 1] + 0.418 * q[:, 2]) / 1.158) * ease(8.0, 6.0, q[:, 0])  # its jaw, in the shade of its snout
    front = (paint == FRAME) & (np.abs(p[:, 1] - LOW / 2) < LOW / 2 + 1.5)
    on = ease(OUT + 0.02, OUT + 0.3, p[:, 2]) * (1 - (p[:, 2] < WEDGE_OUT - 0.2) * (outline(np.abs(p[:, :2]), [(22.5, 1.5), (28.1, 1.5), (25.3, 5.5)]) < 0))
    base = np.select([paint == STONE, paint == SMOOTH, hide, paint == TUSK, front, paint == FRAME, paint == WHITE], [0.55, 0.10, 0.42, 0.05, 0.76 - 0.62 * on, 0.60, 0.14], 0.0)
    # The front of its snout lies in the shade of the rim around it.
    x, down, before = of_disc(q)
    inside = (paint == STONE) * (np.abs(before + DEEP / 2) < 1.2) * (np.hypot(x / DISC_SIZE[0], down / DISC_SIZE[1]) < 0.95)
    base = np.where(inside, 0.88, base)
    base = base + 0.3 * (paint == STONE) * (q[:, 2] < 10.6) * swell(q[:, 2] - 8.8, 1.1)
    base = base + hide * (0.30 * swell(groove, 0.8) - 0.25 * swell(ridge, 0.8)) + 0.3 * below
    much = np.select([hide, inside, paint <= SMOOTH, front, paint == FRAME], [0.3, 0.15, 0.45, 0.8, 0.45], 0.0)
    return base - much * pale + np.select([hide, paint == STONE, paint == FRAME], [0.22, 0.3, 0.3], 0.0) * dark + 0.08 * rough(p, 2.5, 1)


def light_on_eye(p, light):
    """The lintel keeps the light from the upper half of the eye."""
    return 0.35 + 0.65 * ease(-2.2, 1.2, of_eye(back(p))[:, 1])


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    boar, far = Figure('boar', on_wall=True, aside=False), head_cage().begin()
    lit = {IRIS: light_on_eye, WHITE: light_on_eye}
    boar.build([far.divided(), frame_cage(True).begin()], tone, crease=0.55, lit=lit)
    boar.build([far, frame_cage(False).begin()], tone, crease=0.55, lit=lit)
    size = write(out / 'fortress/boar.glb', boar.grades, boar.views, __file__)
    boar.say(f'{size} bytes')
