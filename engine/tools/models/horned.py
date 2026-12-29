"""The mask of a demon on the walls of the fortress (12:39 and 12:40): two heavy horns swing out from the middle of its forehead and curl down at both of its sides. Below them its brows are thick
crescents, which go on as the wings of its nose. It has a wide dark mouth over a heavy lower lip, a red fang below each cheek, and a dark mane beside it on the wall. The drawing lies at the columns
132 to 135 and the rows 70 to 72 of the original's sheet, 32 pixels wide and 24 high.

  blender -b --factory-startup -t 4 -P engine/tools/models/horned.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

STONE, SMOOTH, MANE, EYE, DARK, FANG = range(6)

# It looks up to the viewer by so much. The places of its face are aside from its middle, down from its top and out of it, as somebody sees it who stands before it.
LOOKS_UP, VIEWER = 0.48, (0, -0.26, 0.965)


def there(q):
    return from_looking_up(q, LOOKS_UP)


def back(p):
    return looking_up(p, LOOKS_UP)


def on_wall(x, row, out):
    """A place aside, down the wall and out of it, by the row of the drawing in which one sees it"""
    return x, 1.455 * row - 0.925 * out, out


def at(x, row, z, *more):
    """A place of its face by the row of the drawing in which one sees it"""
    return (x, 1.107 * row - 0.273 * z - 0.21, z, *more)


def hung(x, row, out, *more):
    """The same as a place of its face"""
    return (*back(np.array([on_wall(x, row, out)]))[0], *more)


# Its horns lie along the wall: thick at the middle of its forehead, up and aside, and down again to their points.
HORN = [hung(0, 5.4, 6.4, 2.25), hung(3.6, 3.6, 5.8, 2.5), hung(8.2, 2.1, 4.6, 2.5), hung(12.4, 2.65, 4.1, 2.2), hung(15.2, 5.5, 4.2, 1.75), hung(15.5, 8.9, 4.0, 1.2), hung(13.6, 11.7, 3.3, 0.1)]
# Its brow from the temple over the eye and down to the wing of its nose
BROW = [(11.0, 8.4, 2.6, 0.95), (8.5, 6.8, 5.8, 1.9), (5.2, 8.4, 7.5, 2.25), (3.1, 11.2, 7.9, 1.8), (2.1, 13.8, 7.8, 1.2), (2.6, 15.7, 7.3, 1.05)]
SKULL, SKULL_SIZE = (0, 12.6, -1.8), (11.6, 12.0, 7.0)
CHEEK, CHEEK_SIZE = (8.4, 14.8, 1.8), (3.2, 5.0, 3.0)
MUZZLE, MUZZLE_SIZE = (0, 20.4, 2.6), (7.6, 5.0, 4.6)
CHIN, CHIN_SIZE = (0, 24.0, 2.2), (6.8, 2.6, 4.4)
EYES, EYE_WAY, EYE_DOWN, EYE_SIZE = (6.3, 12.3, 4.5), (0.26, -0.12, 1), (0.42, 1, 0), (3.4, 2.0, 1.2)
BRIDGE = [(0, 8.0, 5.2, 1.2), (0, 12.6, 6.3, 1.4), (0, 15.2, 7.4, 1.7)]
TIP, TIP_SIZE = (0, 16.3, 8.6), (1.9, 1.6, 1.8)
FANGS = [(9.3, 19.5, 1.4, 1.05), (9.7, 21.1, 3.1, 1.65), (10.45, 23.6, 3.7, 1.3), (11.1, 26.2, 3.0, 0.12)]
LOCKS = [[hung(12.6, 6.0, 0.3, 1.6), hung(13.1, 11.0, 0.5, 1.6), hung(13.1, 15.5, 0.4, 1.5), hung(11.9, 21.2, 0.1, 0.2)],
         [hung(15.2, 8.0, 0.3, 1.4), hung(15.4, 12.4, 0.5, 1.5), hung(15.3, 17.0, 0.4, 1.4), hung(13.9, 22.8, 0.1, 0.2)]]


# --- Its form --------------------------------------------------------------------------------------------------------

def of_eye(q):
    """Along the eye, down, and out of it"""
    return turned(q, EYES, frame(EYE_WAY, EYE_DOWN))


def eyeball(q):
    return ball(of_eye(q), (0, 0, 0.1), EYE_SIZE)


def face(q):
    out = melt(ball(q, SKULL, SKULL_SIZE), ball(q, CHEEK, CHEEK_SIZE), 2.0)
    out = melt(out, melt(ball(q, MUZZLE, MUZZLE_SIZE), ball(q, CHIN, CHIN_SIZE), 0.8), 1.4)
    return melt(out, ball(there(q), (0, 12.0, 0), (9.4, 9.6, 5.0)), 1.0)


def brow(q):
    return rod(q, BROW, 5)


def nose(q):
    return melt(rod(q, BRIDGE), ball(q, TIP, TIP_SIZE), 0.6)


FORMS = {'face': face, 'brow': brow, 'nose': lambda q: melt(face(q), nose(q), 0.9), 'horn': lambda q: rod(q, HORN, 5), 'mane': lambda q: np.min([rod(q, lock, 5) for lock in LOCKS], axis=0), 'fang': lambda q: rod(q, FANGS, 5),
         '=eye': eyeball}


# --- Its surface -----------------------------------------------------------------------------------------------------

def around(path, station, angles):
    """Places around a bent rod, from the side of the viewer around. In the middle of its forehead the two horns meet, so there it is cut across."""
    if station == 0 and path[0][0] == 0:
        x, y, z, thick = path[0]
        wide = thick / 0.9
        return [(0, y + thick * VIEWER[1] * math.cos(math.radians(a)) + wide * VIEWER[2] * math.sin(math.radians(a)), z + thick * VIEWER[2] * math.cos(math.radians(a)) - wide * VIEWER[1] * math.sin(math.radians(a))) for a in angles]
    return rings(path, (station,), angles, VIEWER)[0]


def strips(c, form, paint, name, path, stations, angles):
    """A bent rod as far as one sees it: a row of corners for each angle, NAME(row)_(station). The near level gets its own between them on the same rod."""
    rows = [[f'{name}{k}_{i}' for i in range(len(stations))] for k in range(len(angles))]
    for i, station in enumerate(stations):
        for k, place in enumerate(around(path, station, angles)):
            c.point(rows[k][i], *place, free=True)
    middles = [(a + b) / 2 for a, b in zip(angles, angles[1:])]
    for i, station in enumerate(stations):
        for k, place in enumerate(around(path, station, middles)):
            c.near_by(place, *c.row((rows[k][i], rows[k + 1][i])))
        if i + 1 < len(stations):
            half = (station + stations[i + 1]) / 2
            for k, place in enumerate(around(path, half, angles)):
                c.near_by(place, *c.row((rows[k][i], rows[k][i + 1])))
            for k, place in enumerate(around(path, half, middles)):
                c.near_by(place, *c.row((rows[k][i], rows[k][i + 1], rows[k + 1][i + 1], rows[k + 1][i])))
    c.grid(form, paint, *rows)
    return rows


def lying(text):
    """'name x row out' as 'name x y z' for `Cage.place`"""
    out = []
    for each in text.replace('\n', ' ').split(','):
        name, *numbers = each.split()
        out.append(' '.join([name, *(f'{number:.4f}' for number in on_wall(*map(float, numbers)))]))
    return ', '.join(out)


def seen(text):
    """'name x row z' as 'name x y z': places of its face by the row in which one sees them"""
    out = []
    for each in text.replace('\n', ' ').split(','):
        name, *numbers = each.split()
        out.append(' '.join([name, *(f'{number:.4f}' for number in at(*map(float, numbers)))]))
    return ', '.join(out)


def mask_cage():
    c = Cage(FORMS, there, back)
    # Its horns, from their upper side on the wall over the round front to the groove below them
    rows = strips(c, 'horn', SMOOTH, 'h', HORN, (0, 1, 2, 3, 4, 5), (-100, -35, 30, 95))
    c.place(lying('R3 11.2 5.0 2.9, R4 13.3 6.5 2.3, R5 14.1 8.8 1.8, I 13.6 12.0 1.3'), free=True)
    c.points('H {:.4f} {:.4f} {:.4f}'.format(*HORN[-1][:3]), free=True)
    c.face('horn', SMOOTH, ('h0_5', 'h1_5', 'H')), c.face('horn', SMOOTH, ('h1_5', 'h2_5', 'H')), c.face('horn', SMOOTH, ('h2_5', 'h3_5', 'H'))
    for i, (x, row) in enumerate(((0, 3.2), (2.9, 1.7), (8.0, 0.4), (12.9, 1.2), (16.1, 5.2), (16.0, 8.9))):
        c.place(lying(f'T{i} {x} {row} 0'), free=True)
    c.grid('top', MANE, 'T0 T1 T2 T3 T4 T5', ' '.join(rows[0]))
    c.face('top', MANE, 'T5 h0_5 H I')
    c.points('R0 0 7.5, R1 4.6 5.5', on='face')
    c.point('R2', *hung(8.5, 4.3, 3.2), free=True)  # further out than the stone fangs of the wall behind it
    c.grid('under', MANE, ' '.join(rows[3]), 'R0 R1 R2 R3 R4 R5')
    c.face('under', MANE, 'h3_5 R5 I H')
    # Its mane on the wall
    c.place(lying('a1 11.0 7.0 1.9, a2 11.6 11.2 0.6, a4 10.8 18.3 0.2'), free=True)
    c.place(lying('r1 12.5 8.2 1.9, r2 13.0 12.2 2.1, r3 13.05 15.2 1.9, r4 12.4 18.4 1.4, p2 15.4 13.4 1.9, p3 15.35 15.8 1.9, p4 14.7 19.4 1.3'), on='mane')
    c.place(lying('B 11.9 21.3 0.1, D 13.9 22.9 0.1, c3 14.2 15.4 0.7, c4 13.5 18.9 0.1, f2 16.75 11.4 0, f3 16.6 15.8 0, f4 15.9 19.4 0'), free=True)
    for corners in ('R3 R4 r1 a1', 'R4 R5 I r1', 'a1 r1 r2 a2', 'r1 I r2', 'a2 r2 r3 a4', 'r2 I c3 r3', 'r3 r4 a4', 'r3 c3 c4 r4', 'a4 r4 B', 'r4 c4 B', 'T5 I p2 f2', 'I c3 p3 p2', 'f2 p2 p3 f3', 'c3 p3 p4 c4', 'p3 f3 f4 p4', 'c4 p4 D', 'p4 f4 D'):
        c.face('mane', MANE, corners)
    # Its brow, which goes on as the wing of its nose: the groove above it, its crest, and its lower edge over the eye
    c.points('G4 1.0 13.6 7.4', on='nose brow')
    for i in range(5):
        for name, angle in (('G', 96), ('V', 15), ('L', -88)):
            if name + str(i) != 'G4':
                c.point(f'{name}{i}', *around(BROW, i, (angle,))[0], free=True)
    c.point('E', 11.9, 9.0, 1.4, free=True)
    c.grid('brow', SMOOTH, 'G0 G1 G2 G3 G4', 'V0 V1 V2 V3 V4', 'L0 L1 L2 L3 L4')
    for i in range(4):  # round between them, too
        half = around(BROW, i + 0.5, (96, 55, 15, -35, -88))
        for a, b, place in zip('GVL', 'GVL', half[::2]):
            c.near_by(place, *c.row((f'{a}{i}', f'{b}{i + 1}')))
        for a, b, place in zip('GV', 'VL', half[1::2]):
            c.near_by(place, *c.row((f'{a}{i}', f'{a}{i + 1}', f'{b}{i + 1}', f'{b}{i}')))
        for a, b, angle in (('G', 'V', 55), ('V', 'L', -35)):
            c.near_by(around(BROW, i, (angle,))[0], *c.row((f'{a}{i}', f'{b}{i}')))
    c.face('brow', SMOOTH, 'E G0 V0'), c.face('brow', SMOOTH, 'E V0 L0')
    c.edge('E G0 G1 G2 G3 G4')
    # Its forehead
    c.points('M0 0 9.7, M1 0 12.2', on='nose'), c.point('M2', 0, 14.2, 8.1, free=True)
    c.face('face', STONE, 'R0 R1 G2 M0'), c.face('hollow', STONE, 'R1 R2 G1 G2'), c.face('hollow', STONE, 'R2 R3 G0 G1'), c.face('hollow', STONE, 'R3 a1 E G0')
    c.face('nose', STONE, 'M0 G2 G3 M1'), c.face('nose', STONE, 'M1 G3 G4 M2')
    # The end of its nose: its brows run down to a pale edge like a V over two nostrils
    c.points(seen('Q0 0 16.6 8.6, Qg 0.95 16.4 8.6, Q1 1.75 16.1 8.2, Q2 3.75 15.7 6.5, J0 0 18.7 10.0, J1 1.7 17.6 9.3, J2 4.05 16.9 7.2'), free=True)
    c.points(seen('P0 0 20.0 6.9, P1 1.5 20.1 7.1, P2 3.1 19.6 6.7, P3 4.4 18.0 5.4, n0 1.2 18.7 8.8, n1 2.95 17.5 7.7'), free=True)
    for corners in ('M2 G4 Qg Q0', 'G4 V4 Q1 Qg', 'V4 L4 Q2 Q1'):
        c.face('brow', SMOOTH, corners)
    for corners in ('Q0 Qg J1 J0', 'Qg Q1 J1', 'Q1 Q2 J2 J1'):
        c.face('tip', SMOOTH, corners)
    c.edge('J0 J1 J2')
    c.line('V0 V1 V2 V3 V4 Q1'), c.line('L0 L1 L2 L3 L4 Q2')
    for i, place in enumerate(((1.15, 19.0, 8.6), (1.6, 18.05, 8.9), (2.4, 17.5, 8.4), (3.05, 17.65, 7.6), (3.0, 18.4, 7.0), (1.55, 19.6, 7.3))):
        c.nearly(f'=o{i} ' + ' '.join(map(str, at(*place))))
    for corners in ('J0 J1 n0', 'J1 J2 n1 n0', 'J2 P3 P2 n1', 'J0 n0 P1 P0'):
        c.face('under', STONE, corners, cut=[])
    c.face('under', DARK, 'n0 n1 P2 P1', cut=[('under', DARK, corners) for corners in ('=o0 =o1 =o2 =o3', '=o0 =o3 =o4 =o5')] + [('under', STONE, corners) for corners in (
        'J0 J0-J1 =o0', 'J0-J1 J1 =o1 =o0', 'J1 J1-J2 =o2 =o1', 'J1-J2 J2 =o3 =o2', 'J2 P3 =o4 =o3', 'P3 P2-P3 =o4', 'P2-P3 P2 =o4', 'P2 P1 =o5 =o4', 'P0 =o5 P1', 'J0 =o0 =o5 P0')])
    c.whole('P1 P2', 'P0 P1', 'J0 P0', 'J2 P3')
    # Its eye, and the dark socket around it
    c.points('t0 3.6 11.95 4.8, t1 5.55 10.5 4.8, t2 7.95 10.1 4.3, e4 9.43 11.0 3.5, e3 9.0 12.7 3.8, e2 7.05 14.1 4.6, e1 4.7 14.6 5.2, e0 3.2 13.6 5.1', on='=eye')
    c.points('y4 10.25 10.9, y3 9.45 13.15, y2 7.15 14.65, y1 4.65 15.05', on='face')
    for corners in ('t0 t1 e1 e0', 't1 t2 e2 e1', 't2 e4 e3 e2'):
        c.face('=eye', EYE, corners)
    for corners in ('L0 L1 e4 y4', 'L1 t2 e4', 'L1 L2 t1 t2', 'L2 L3 t0 t1', 'L3 L4 e0 t0', 'y4 e4 e3 y3', 'y3 e3 e2 y2', 'y2 e2 e1 y1', 'y1 e1 e0 L4'):
        c.face('=under', DARK, corners)
    c.line('t0 t1 t2 e4 e3 e2 e1 e0', closed=True), c.line('L0 y4 y3 y2 y1 L4')
    # Its cheek: a heavy lid below the eye, and what hangs below that
    c.points('K1 12.0 12.4 0.7, K3 11.0 18.2 2.0', on='face')
    c.points('m3 10.9 14.5, m2 8.4 16.8, m1 5.5 17.1, c1 9.3 19.0 3.2, u1 7.8 19.8 3.6', on='face')
    c.nearly('y4-K1 11.2 11.5 2.6, y3-m3 10.4 13.9 3.9, y2-m2 7.9 15.8 5.3, y1-m1 5.3 16.0 5.0, m2-m3 9.7 15.9 3.6, m1-m2 7.0 17.3 4.7', on='')
    for corners in ('E L0 y4 K1', 'y4 K1 m3 y3', 'K1 K3 m3', 'y3 m3 m2 y2', 'y2 m2 m1 y1', 'L4 Q2 y1', 'Q2 J2 P3 y1', 'y1 P3 m1', 'm3 K3 c1', 'm2 m3 c1 u1', 'P3 m1 m2 u1'):
        c.face('face', STONE, corners)
    # Its upper lip, its mouth, a dark slit whose ends turn up, and the lower lip
    c.points(seen('b0 0 22.0 6.9, b2 5.0 22.0 6.1, b3 6.4 21.7 4.9, mc 7.7 21.1 3.7, s0 0 22.7 5.5, s2 4.9 22.7 4.9, s3 6.6 22.1 3.7, d0 0 23.4 6.7, d2 4.6 23.4 6.2, d3 6.6 22.7 4.7'), free=True)
    c.points(seen('g0 0 24.4 7.5, g2 4.4 24.2 6.8, g3 7.0 23.2 4.4, h0 0 25.9 6.0, h2 4.0 25.6 5.3, h3 6.5 24.3 2.8'), free=True)
    for corners in ('P0 P1 b2 b0', 'P1 P2 b2', 'P2 P3 b3 b2', 'P3 u1 mc b3'):
        c.face('face', STONE, corners)
    for corners in ('b0 b2 s2 s0', 'b2 b3 s3 s2', 'b3 mc s3', 's0 s2 d2 d0', 's2 s3 d3 d2', 's3 mc d3'):
        c.face('mouth', DARK, corners)
    for corners in ('d0 d2 g2 g0', 'd2 d3 g3 g2', 'd3 mc g3', 'g0 g2 h2 h0', 'g2 g3 h3 h2'):
        c.face('lip', STONE, corners)
    for line in ('b0 b2 b3 mc', 'd0 d2 d3 mc', 'g0 g2 g3', 'h0 h2 h3'):
        c.line(line)
    # Below its cheek: the root of the fang, and what goes back to the wall
    c.place(lying('W6 10.2 16.6 0, W7 7.0 17.6 0, W8 5.4 19.8 0, W9 0 21.0 0'), free=True)
    ring = around(FANGS, 0.15, (-90, 0, 90, 180))
    for name, place in zip(('fu', 'ff', 'fd', 'fb'), ring):
        c.point(name, *place, free=True)
    for corners in ('K3 c1 ff fu', 'c1 u1 fd ff', 'u1 W7 fb fd', 'W7 W6 fb', 'W6 K3 fu fb', 'K3 a4 W6', 'E K1 a2 a1', 'K1 K3 a4 a2', 'u1 W7 mc', 'mc W7 h3 g3', 'h2 h3 W7 W8', 'h0 h2 W8 W9'):
        c.face('back', STONE, corners)
    c.point('ft', *FANGS[-1][:3], free=True)
    c.tube('fang', FANG, 'F', FANGS, (1.0, 2.0), 'fu ff fd fb', 'ft', 0.15, VIEWER)
    return c


def tone(p, normal, light, out, paint):
    """What looks up is pale, on its horns, its brows and the lip, and what looks down is dark. Its mane is darker than all the rest."""
    worn, sunk = np.maximum(out, 0), np.maximum(-out, 0)
    base = np.select([paint == STONE, paint == SMOOTH, paint == MANE, paint == FANG], [0.60, 0.02, 0.95, 0.25], 0.0)
    pale, dark = pale_and_dark(normal, True)
    q = back(p)
    much = np.select([paint == STONE, paint == SMOOTH, paint == MANE], [0.45 - 0.3 * ease(22.2, 23.2, q[:, 1]), 0.20, 0.25], 0.0)
    base = base + 0.35 * ease(12.5, 9.0, q[:, 1]) * (paint == STONE)  # in the shade of its horns
    return base - much * pale + 0.36 * dark * (paint <= MANE) - 0.8 * worn + 1.0 * sunk + 0.08 * rough(p, 2.5, 1)


def light_on_eye(p, light):
    """The brow keeps the light from the upper half of the eye."""
    return 0.5 + 0.5 * ease(-1.6, 0.4, of_eye(back(p))[:, 1])


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    mask, far = Figure('horned', on_wall=True), mask_cage().begin()
    mask.build([far.divided()], tone, lit={EYE: light_on_eye})
    mask.build([far], tone, lit={EYE: light_on_eye})
    size = write(out / 'fortress/horned.glb', mask.grades, mask.views, __file__)
    mask.say(f'{size} bytes')
