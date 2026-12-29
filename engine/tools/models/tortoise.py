"""The beast in its shell (7:4 and 11:10): it lies on a flat slab like a tortoise. The drawing shows seven plates of its shell from above, in the rows 0 to 16, and below them its face from
the front, in the rows 17 to 28: an eighth plate between two white eyes, a snub nose, and four teeth over a black mouth. Here it stands as a real one would: its shell lies level, its face
is upright below the front edge of that, and its sides and its back are closed. A place of the shell is given as its aside from the middle, the row in which one sees it, and its height; a
place of the face as its aside, its row, and how far it stands out. What nobody has drawn are the wall of its shell with its plates, and what lies below that.

  blender -b --factory-startup -t 4 -P engine/tools/models/tortoise.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

SLAB, SHELL, GROOVE, SKIN, WHITE, BLACK, RIM, EDGE = range(8)
# One sees something at the place y and the height z in the row FIRST + UP y - OUT z. What is drawn from the front is higher here by RISE, like all fronts of the game.
UP, OUT, FIRST, RISE = 0.829, 0.559, 5.5, 1.65
HIGH = 1.2  # How much its slab is higher than the first one was. What stands on it goes up with it, and as much to the south as leaves it in the same place of the picture.
TOP, FACE, CHIN, LOWER = 1.5 + HIGH, 28.4 + OUT / UP * HIGH, 28.6, 0.5  # how high its slab is; where its face stands, and its lowest row; and how much lower its shell is seen than drawn, because its face is a little shorter

LOOKS = {'seen': lambda q: OUT * q[:, 1] + UP * q[:, 2], 'side': lambda q: q[:, 0], 'north': lambda q: -q[:, 1], 'down': lambda q: 0.4 * q[:, 1] - q[:, 2]}


class Body(Cage):
    """Its corners are given where they stand. The names of its forms only say which way a piece looks."""

    def turned_out(self):
        self.forms = LOOKS
        out = super().turned_out()
        out.forms = {}
        return out


def raised(text):
    """'name aside y z' of the beast, as it stands on its slab"""
    return ', '.join(f'{name} {x} {float(y) + OUT / UP * HIGH:.4f} {float(z) + HIGH:.4f}' for name, x, y, z in (each.split() for each in text.split(',')))


def seen(x, row, z):
    """A place of its shell"""
    return x, (row + LOWER - FIRST + OUT * z) / UP, z


def on_face(x, row, out):
    """A place of its face. What stands out further is as much higher as one has to put it to see it in the same row."""
    out = out - 0.9 * (abs(x) / 11) ** 3
    return x, FACE + out, TOP + (CHIN - row) * RISE + UP / OUT * out


def dome(x, row):
    """How high the top of its shell is: it bends down more to its back."""
    return 24.6 + HIGH - 3.4 * (abs(x) / 11) ** 2.5 - (4.4 if row < 8 else 1.5) * (abs(row - 8.0) / 8.2) ** 2.5


def smaller(outline, by):
    """An outline with its sides moved inwards. What lies on the middle line stays on it."""
    count, moved = len(outline), []
    for i in range(count):
        a, b, c = (np.array(outline[k % count]) for k in (i - 1, i, i + 1))
        lines = []
        for p, q in ((a, b), (b, c)):
            way = (q - p) / math.hypot(*(q - p))
            normal = np.array([-way[1], way[0]])
            lines.append((normal, normal @ p + (0 if p[0] == q[0] == 0 else by)))
        (n, d), (m, e) = lines
        moved.append(tuple(np.linalg.solve(np.array([n, m]), np.array([d, e]))) if abs(n[0] * m[1] - n[1] * m[0]) > 1e-3 else tuple(b + n * by))
    return moved


# The plates of one half, around each of them, and how each is cut into faces
PLATES = {
    'm': [(0, 0.4), (2.6, 0.5), (3.4, 1.2), (3.4, 2.9), (2.6, 3.7), (0, 3.8)],
    'n': [(0, 4.7), (2.8, 4.7), (4.1, 6.0), (4.1, 8.0), (2.6, 9.9), (0, 9.9)],
    'o': [(0, 10.8), (3.0, 10.8), (4.1, 12.0), (4.1, 14.0), (3.2, 15.1), (0, 15.2)],
    's': [(4.3, 0.8), (7.6, 1.1), (9.8, 3.1), (10.3, 6.7), (5.8, 6.9), (4.3, 5.2)],
    't': [(5.5, 7.8), (10.4, 7.6), (10.4, 12.3), (8.6, 14.9), (5.0, 15.1)],
}
BETWEEN = ('m1 s0 m2', 'm2 s0 s5 m3', 'm4 m3 s5 n1', 'm5 m4 n1 n0', 'n1 s5 s4 n2', 'n2 s4 t0 n3', 's4 s3 t1 t0', 'n3 t0 o2 n4', 'n5 n4 o1 o0', 'n4 o2 o1', 't0 t4 o3 o2', 'o3 t4 o4',
           's1 q1 q2 s2', 's2 q2 q3 s3', 's3 q3 t1', 't1 q3 q4 t2', 't2 q4 q5 t3', 't3 q5 q6 t4', 't4 q6 o4', 'o4 q6 q7 o5'), ('m0 m1 q9 q8', 'm1 s0 q9', 's0 s1 q1 q9')
# In the near level those at the sides are rounder.
ROUNDER = {**PLATES,
           's': [(4.4, 1.5), (5.2, 0.7), (7.8, 0.9), (10.1, 3.0), (10.7, 5.6), (9.7, 6.8), (5.8, 6.9), (4.4, 5.5)],
           't': [(5.7, 7.9), (9.8, 7.7), (10.8, 8.8), (10.7, 12.2), (8.8, 14.8), (6.0, 15.1), (5.0, 14.1), (4.9, 8.8)]}
BETWEEN_ROUNDER = ('m1 s1 s0 m2', 'm2 s0 s7 m3', 'm4 m3 s7 n1', 'm5 m4 n1 n0', 'n1 s7 s6 n2', 'n2 s6 t0 n3', 's6 s5 t1 t0', 'n3 t0 t7', 'n3 t7 n4', 'n5 n4 o1 o0', 'n4 t7 t6 o2', 'n4 o2 o1', 'o2 t6 o3', 'o3 t6 t5 o4',
                   's2 q1 q2 s3', 's3 q2 q3 s4', 's4 q3 s5', 's5 q3 t2 t1', 't2 q3 q4 t3', 't3 q4 q5 t4', 't4 q5 q6 t5', 't5 q6 o4', 'o4 q6 q7 o5'), ('m0 m1 q9 q8', 'm1 s1 q9', 's1 s2 q1 q9')


def rounded(outline, by):
    """An outline with its corners cut off. What lies on the middle line stays there."""
    out = []
    for i, corner in enumerate(outline):
        before, corner, after = (np.array(outline[k % len(outline)], dtype=float) for k in (i - 1, i, i + 1))
        if corner[0] == 0:
            out.append(tuple(corner))
            continue
        for other in (before, after):
            way = other - corner
            out.append(tuple(corner + way * min(by / math.hypot(*way), 0.36)))
    return out


def plate(c, name, outline, place, rim, high, fine=False, form='seen'):
    """A plate with one edge around it that catches light, so wide and so high. `place` says where a place of the drawing is, so much above what is around it. Where the near level has more
    corners, they are cut off above, and its foot has those of the outline."""
    foot = [f'{name}{i}' for i in range(len(outline))]
    for corner, (x, row) in zip(foot, outline):
        c.point(corner, *place(x, row, 0), free=True)
    closed, more = outline[0][0] != 0, fine and len(outline) < 8
    dots = smaller(outline, rim)
    dots = rounded(dots, 1.1) if more else dots
    top = [f'{name}a{i}' for i in range(len(dots))]
    for corner, (x, row) in zip(top, dots):
        c.point(corner, *place(max(x, 0), row, high), free=True)
    if more:  # from each corner of its foot to the two above it
        above = iter(top)
        row = [[next(above)] if x == 0 else [next(above), next(above)] for x, _ in outline]
        for i, corner in enumerate(foot):
            if len(row[i]) == 2:
                c.face(form, RIM, (corner, *row[i]))
            if closed or i + 1 < len(foot):
                k = (i + 1) % len(foot)
                c.face(form, RIM, (corner, foot[k], row[k][0], row[i][-1]))
    else:
        c.grid(form, RIM, foot + foot[:closed], top + top[:closed])
    k = len(top)
    for i in range((k - 1) // 2):
        c.face(form, SHELL, list(dict.fromkeys((top[i], top[i + 1], top[k - 2 - i], top[k - 1 - i]))))
    c.edge(foot, closed=closed)
    c.edge(top, closed=closed)


def scute(c, name, corners):
    """A plate on the wall of its shell between four corners: above, above, below, below. What begins in the middle goes on in the other half."""
    a, b, d, e = (np.array(c.at[c.names[corner]]) for corner in corners)
    wide, high = length(np.array([b - a, d - e])).mean(), length(np.array([e - a, d - b])).mean()
    out = np.cross(b - a, e - a)
    out /= length(out[None])[0] * (1 if out @ (a + b + d + e - 4 * np.array([0, 19.0, 14.0])) > 0 else -1)
    middle, g, k = a[0] == 0, 0.6, 1.3  # how wide the groove is, and how much of each corner is cut off
    outline = [(0, g), (wide - g - k, g), (wide - g, g + k), (wide - g, high - g - k), (wide - g - k, high - g), (0, high - g)] if middle else \
        [(g, g + k), (g + k, g), (wide - g - k, g), (wide - g, g + k), (wide - g, high - g - k), (wide - g - k, high - g), (g + k, high - g), (g, high - g - k)]

    def on_wall(x, row, up):
        u, v = x / wide, row / high
        place = (a * (1 - u) + b * u) * (1 - v) + (e * (1 - u) + d * u) * v + out * up
        return 0.0 if middle and x == 0 else place[0], place[1], place[2]
    plate(c, name, outline, on_wall, 0.8, 0.4, form='wall')
    n = [f'{name}{i}' for i in range(len(outline))]
    for around in ((corners[0], corners[1], n[1], n[0]), (corners[1], n[2], n[1]), (corners[1], corners[2], n[3], n[2]), (corners[2], n[4], n[3]), (corners[2], corners[3], n[5], n[4])) if middle else \
            ((corners[0], corners[1], n[2], n[1]), (corners[1], n[3], n[2]), (corners[1], corners[2], n[4], n[3]), (corners[2], n[5], n[4]), (corners[2], corners[3], n[6], n[5]), (corners[3], n[7], n[6]),
             (corners[3], corners[0], n[0], n[7]), (corners[0], n[1], n[0])):
        c.face('wall', GROOVE, around)


def shell(fine):
    c = Body({})
    for letter, outline in (ROUNDER if fine else PLATES).items():
        plate(c, letter, outline, lambda x, row, up: seen(x, row, dome(x, row) + up), 0.8, 0.9, fine)
    # The edge of its top, where its wall begins, and in front the edge that hangs over its face
    for name, x, row, z in (('q8', 0, -0.2, 19.6), ('q9', 4.6, 0.0, 19.5), ('q1', 9.4, 1.1, 18.6), ('q2', 11.4, 3.2, 18.0), ('q3', 12.3, 8.2, 18.2), ('q4', 12.3, 12.6, 18.6), ('q5', 11.4, 15.6, 20.0), ('q6', 5.0, 16.6, 21.9), ('q7', 0, 16.7, 22.0)):
        c.point(name, *seen(x, row, z + HIGH), free=True)
    # The lower edge of its wall: near the floor behind and at its sides, and in front up to its face
    c.points(raised('w8 0 3.8 6.2, w9 5.2 4.0 6.2, w1 9.7 5.9 6.2, w2 11.4 9.8 6.2, w3 11.5 16.0 6.4, w4 11.5 22.5 7.6, w5 11.5 26.1 12.2'), free=True)
    above, north = BETWEEN_ROUNDER if fine else BETWEEN
    for corners in above + north:
        c.face('seen', GROOVE, corners)
    if fine:  # Its wall has plates, and below them a thick edge goes around it.
        c.points(raised('k8 0 4.9 10.6, k9 4.9 5.1 10.6, k1 9.1 6.7 10.6, k2 10.8 10.0 10.6, k3 10.9 16.0 10.7, k4 10.9 21.4 11.2, k5 10.9 25.3 14.2'), free=True)
        c.points(raised('j8 0 3.7 9.6, j9 5.2 3.9 9.6, j1 9.7 5.8 9.6, j2 11.4 9.7 9.6, j3 11.5 16.0 9.7, j4 11.5 21.9 10.3, j5 11.5 25.6 13.6'), free=True)
        for name, corners in (('D', 'q8 q9 k9 k8'), ('C', 'q9 q1 k1 k9'), ('A', 'q2 q3 k3 k2'), ('B', 'q3 q4 k4 k3'), ('F', 'q4 q5 k5 k4')):
            scute(c, name, corners.split())
        c.face('wall', GROOVE, 'q1 q2 k2 k1')
        c.grid('wall', RIM, 'k8 k9 k1 k2 k3 k4 k5', 'j8 j9 j1 j2 j3 j4 j5')
        c.grid('wall', SHELL, 'j8 j9 j1 j2 j3 j4 j5', 'w8 w9 w1 w2 w3 w4 w5')
        c.face('wall', RIM, 'k5 j5 q5')
        c.face('wall', SHELL, 'j5 w5 q5')
        c.edge('k8 k9 k1 k2 k3 k4 k5 q5')
        c.edge('j8 j9 j1 j2 j3 j4 j5 q5')
    else:
        c.grid('wall', GROOVE, 'q8 q9 q1 q2 q3 q4 q5', 'w8 w9 w1 w2 w3 w4 w5')
    c.edge('q8 q9 q1 q2 q3 q4 q5 q6 q7')
    # Below that its body goes down to the slab.
    c.points(raised('b8 0 5.2 5.6, b9 4.8 5.4 5.6, b1 8.9 7.1 5.6, b2 10.6 10.6 5.6, b3 10.8 16.0 5.8, b4 10.9 22.9 7.0, b5 11.0 26.2 11.6, d8 0 5.2 1.5, d9 5.2 5.3 1.5, d1 9.4 7.2 1.5, d2 11.4 11.0 1.5, d3 11.7 16.0 1.5, d4 11.8 22.6 1.5'), free=True)
    c.points(NECK, free=True)
    for corners in ('w8 w9 b9 b8', 'w9 w1 b1 b9', 'w1 w2 b2 b1', 'w2 w3 b3 b2', 'w3 w4 b4 b3', 'w4 w5 b5 b4', 'w5 q5 T3 b5', 'q5 q6 T2 T3', 'q6 T1 T2', 'q6 q7 T0 T1'):
        c.face('under', SKIN, corners)
    for corners in ('b8 b9 d9 d8', 'b9 b1 d1 d9', 'b1 b2 d2 d1', 'b2 b3 d3 d2', 'b3 b4 d4 d3'):
        c.face('body', SKIN, corners)
    c.edge('w8 w9 w1 w2 w3 w4 w5 q5')
    return c


# Under the front edge of its shell its face begins.
NECK = raised('T0 0 27.2 20.8, T1 3.3 27.2 20.8, T2 8.4 27.0 20.3, T3 10.8 26.0 18.9')


def face(fine):
    c = Body({})

    def on_front(text):
        """'name aside row out'"""
        for each in text.split(','):
            name, *place = each.split()
            c.point(name, *on_face(*map(float, place)), free=True)
    # From under the edge of its shell down to its eyes, and outside of them down to the slab
    c.points(', '.join(NECK.split(', ')[1:]), free=True)
    on_front('U3 11.1 17.3 0.6, H1 11.9 17.2 -0.3, H2 12.1 21.4 0.1, H3 11.9 24.6 0.2, W4 8.9 21.4 1.6, W5 7.1 22.9 1.7, W6 2.8 23.3 1.4, X4 10.5 23.6 0.6, X5 9.0 24.0 0.9, X6 2.4 24.4 1.1, X7 0 24.4 1.1')
    # The plate between its eyes
    outline = [(0, 16.6), (3.1, 16.6), (3.2, 18.2), (2.3, 20.0), (1.7, 21.0), (0, 21.0)] if fine else [(0, 16.6), (3.2, 16.6), (2.8, 19.0), (1.7, 21.0), (0, 21.0)]
    plate(c, 'p', outline, lambda x, row, up: on_face(x, row, (0.5 if row > 17.2 else -0.9) + 0.7 * up), 0.65, 1.1, fine)
    # The black around its eye, and the eye, which bulges a little
    on_front('E1 3.4 18.2 -0.9, E2 10.1 17.9 -0.6, E4 8.1 21.3 -0.2, E5 6.6 22.4 -0.1, E6 2.8 22.7 -0.2, E7 2.3 20.4 -0.7')
    on_front('V1 4.0 19.3 -0.1, V2 8.3 18.8 0.1, V3 8.2 20.2 0.2, V4 6.8 21.9 0.3, V5 3.2 22.0 0.3, V6 2.9 20.6 -0.1')
    on_front('v1 4.5 19.8 0.7, v2 7.6 19.4 0.8, v4 6.6 21.3 1.2, v5 3.9 21.4 1.15')
    if fine:
        on_front('U1 3.5 17.6 0.2, U2 9.4 17.4 0.3, W3 9.9 19.2 1.3, E3 9.1 19.4 -0.4')
    for corners in ('T1 T2 U2 U1', 'T2 T3 U3 U2', 'T3 H1 U3', 'U1 U2 E2 E1', 'U2 U3 E2', 'p1 T1 U1 p2', 'p2 U1 E1', 'H1 H2 W3 U3', 'H2 X4 W4 W3', 'H2 H3 X4') if fine else \
            ('T1 T2 E2 E1', 'T2 T3 U3 E2', 'T3 H1 U3', 'p1 T1 E1 p2', 'H1 H2 W4 U3', 'H2 H3 X4 W4'):
        c.face('seen', SKIN, corners)
    for corners in (('U3 W3 E3 E2', 'W3 W4 E4 E3') if fine else ('U3 W4 E4 E2',)) + ('W4 W5 E5 E4', 'W5 W6 E6 E5', 'W4 X4 X5 W5', 'W5 X5 X6 W6'):
        c.face('seen', GROOVE, corners)
    for corners in (('E2 E3 V3 V2', 'E3 E4 V4 V3') if fine else ('E2 E4 V3 V2', 'E4 V4 V3')) + ('E1 E2 V2 V1', 'E4 E5 V4', 'E5 E6 V5 V4', 'E6 E7 V6 V5', 'E7 E1 V1 V6'):
        c.face('seen', BLACK, corners)
    for corners in ('V1 V2 v2 v1', 'V2 V3 v2', 'V3 V4 v4 v2', 'V4 V5 v5 v4', 'V5 V6 v5', 'V6 V1 v1', 'V6 v1 v5', 'v1 v2 v4 v5') if fine else ('V1 V2 v4 v5', 'V2 V3 V4 v4', 'V4 V5 v5 v4', 'V5 V6 V1 v5'):
        c.face('seen', WHITE, corners)
    # Its nose
    on_front('N0 0 21.2 1.3, N1 1.7 21.2 1.0, N2 2.1 22.4 1.6, N3 0 22.4 2.4')
    if fine:
        on_front('N4 1.7 23.3 1.4, N5 0 23.4 1.8')
    for corners in ('p5 p4 N1 N0' if fine else 'p4 p3 N1 N0', 'N0 N1 N2 N3', 'N1 E6 W6 N2') + (('N3 N2 N4 N5', 'N5 N4 X7', 'N4 W6 X6 X7', 'N2 W6 N4') if fine else ('N3 N2 X6 X7', 'N2 W6 X6')):
        c.face('seen', GROOVE, corners)
    for corners in ('p2 E1 E7 p3', 'p3 E7 p4', 'p4 E7 E6 N1') if fine else ('p2 E1 E7', 'p2 E7 p3', 'p3 E7 E6 N1'):
        c.face('seen', SKIN, corners)
    # Its mouth, the lower lip around that, and its cheeks down to the slab
    on_front('Y5 9.0 25.6 -1.2, Y6 8.4 27.8 -1.2, Y7 0 28.0 -1.2')
    if fine:
        on_front('Z5 10.2 25.6 0.5, Z6 9.2 28.0 0.7, Z7 0 28.2 0.6')
    c.points(CHEEKS, free=True)
    c.face('seen', BLACK, 'X7 X6 Y6 Y7')
    c.face('seen', BLACK, 'X6 X5 Y5 Y6')
    for corners in ('X4 Z5 Y5 X5', 'Z5 Z6 Y6 Y5', 'Z6 Z7 Y7 Y6', 'X4 H3 Z5', 'H3 G3 G5 Z5', 'Z5 G5 G6 Z6', 'Z6 G6 G7 Z7') if fine else ('X4 H3 Y5 X5', 'H3 G3 G5', 'H3 G5 Y5', 'Y5 G5 G6 Y6', 'Y6 G6 G7 Y7'):
        c.face('seen', SKIN, corners)
    # Four teeth, which hang from its upper lip
    for name, x, row in (('i', 2.7, 24.4), ('o', 7.4, 24.2)):
        on_front(f'{name}0 {x - 1.8} {row} 1.15, {name}1 {x + 1.8} {row - 0.1} 1.2, {name}2 {x} {row + 0.7} 1.9, {name}3 {x} 28.0 1.5')
        for corners in ('0 2 3', '2 1 3', '0 1 2'):
            c.face('seen', WHITE, ' '.join(name + each for each in corners.split()))
        c.edge(f'{name}2 {name}3')
    # From its cheeks to its sides
    c.points(raised('b4 10.9 22.9 7.0, b5 11.0 26.2 11.6, d4 11.8 22.6 1.5'), free=True)
    for corners in ('T3 b5 H2 H1', 'b5 b4 H3 H2', 'b4 d4 G3 H3'):
        c.face('body', SKIN, corners)
    return c


CHEEKS = raised('G3 11.9 27.8 1.5, G5 11.0 29.1 1.5, G6 9.0 29.6 1.5, G7 0 29.7 1.5')


def slab(fine):
    c = Body({})
    c.points(CHEEKS, free=True)
    c.points(raised('d8 0 5.2 1.5, d9 5.2 5.3 1.5, d1 9.4 7.2 1.5, d2 11.4 11.0 1.5, d3 11.7 16.0 1.5, d4 11.8 22.6 1.5'), free=True)
    # The sand of its rooms lies in waves, and they do not reach its edge.
    c.points(f'a0 0 1.8 {TOP}, a1 14.4 1.8 {TOP}, a4 14.4 17.0 {TOP}, a2 14.4 30.95 {TOP}, a3 0 30.95 {TOP}', free=True)
    c.points('b0 0 0.9 2.0, b1 15.3 0.9 2.0, b2 15.3 31.7 2.0, b3 0 31.7 2.0, c0 0 0.9 0, c1 15.3 0.9 0, c2 15.3 31.7 0, c3 0 31.7 0', free=True)
    for corners in ('a0 d9 d8', 'a0 a1 d1 d9', 'a1 d2 d1', 'a1 a4 d3 d2', 'a4 d4 d3', 'a4 G3 d4', 'a4 a2 G5 G3', 'a2 a3 G6 G5', 'a3 G7 G6', 'b3 b2 c2 c3', 'b1 c1 c2 b2', 'b0 c0 c1 b1'):
        c.face('slab', SLAB, corners)
    for corners in ('a3 a2 b2 b3', 'a1 b1 b2 a4', 'a4 b2 a2', 'a0 b0 b1 a1'):  # worn edges catch the light, far away no more than the slab does
        c.face('slab', EDGE if fine else SLAB, corners)
    c.edge('a0 a1 a4 a2 a3')
    c.edge('b0 b1 b2 b3')
    return c


FOLD = [(11.3, 17.2), (9.9, 19.2), (8.9, 21.4), (7.1, 22.9), (2.8, 23.3)]


def tone(p, normal, light, out, paint):
    """Light lies on the round edges of its plates, on the fold around its eyes, and on these and its teeth."""
    pale, dark = pale_and_dark(normal)
    front = (p[:, 1] > FACE - 2.5) & (p[:, 2] < 20 + TOP)
    row = CHIN - (p[:, 2] - TOP - UP / OUT * (p[:, 1] - FACE)) / RISE  # of its face
    fold = swell(near_line(np.column_stack([np.abs(p[:, 0]), row, 0 * row]), [(x, y, 0, 1) for x, y in FOLD])[0], 0.7) * front
    eyes = np.where(row < 23, 0.6 * ease(21.3, 21.9, row), 0.3 * dark)
    slab_ = np.select([normal[:, 2] > 0.95, normal[:, 2] > 0.5], [0.2, 0.0], 0.55)
    edge = 0.5 - 0.3 * (p[:, 1] > 29) - 0.2 * ease(9.5, 12.5, np.abs(p[:, 0])) * ease(27, 30, p[:, 1])  # and its corners in front are white
    # Its cheeks, its chin and its brow lie in the shade, the middle of its face does not.
    x = np.abs(p[:, 0])
    skin = np.where(front, 0.1 + 0.9 * np.maximum(np.maximum(ease(9.4, 11.0, x), ease(26.8, 28.4, row)), ease(18.0, 17.0, row) * ease(2.6, 3.4, x)), 0.95 - 0.4 * pale)
    return np.select([paint == SLAB, paint == EDGE, paint == BLACK, paint == WHITE, paint == RIM, paint == GROOVE, paint == SKIN], [slab_, edge, 1.0, eyes, 0.2 - 0.2 * pale + 0.5 * dark, 1.0 - fold, skin],
                     np.where(front, 0.1, 0.45 - 0.35 * pale + 0.35 * dark))


def parts(fine):
    return [slab(fine).begin(), shell(fine).begin(), face(fine).begin()]


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    tortoise = Figure('tortoise')
    near, far = parts(True), parts(False)
    tortoise.build(near, tone)
    tortoise.build(far, tone)
    size = write(out / 'lanmola/tortoise.glb', tortoise.grades, tortoise.views, __file__)
    tortoise.say(f'{size} bytes')
