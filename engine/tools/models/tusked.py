"""The mask with the tusks on the walls of the fortress (12:39 and 12:40): the face of a boar, carved out of the wall's own rock. A heavy brow lies over slanting eyes of polished stone, and its
snout stands out furthest. The wall frames it: its lip swings over it in a heavy wave, which rests on two blocks on each side. The drawing lies at the columns 142 to 145 and the rows 70 to 72 of the
original's sheet, 32 pixels wide and 24 high.

  blender -b --factory-startup -t 4 -P engine/tools/models/tusked.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

STONE, SMOOTH, FRAME, EYE, DARK, BONE, WAVE = range(7)

# It looks up to the viewer by so much. The places of its face are aside from its middle, down from its top and out of it, as somebody sees it who stands before it.
LOOKS_UP, VIEWER = 0.48, (0, -0.26, 0.965)


def at(x, row, z, *more):
    """A place by the row of the drawing in which one sees it"""
    return (x, 1.107 * row - 0.273 * z - 0.21, z, *more)


SKULL, SKULL_SIZE = at(0, 15.4, -1.8), (10.7, 7.8, 7.4)
HUMP, HUMP_SIZE = at(6.2, 9.3, 0.4), (4.9, 3.9, 3.9)
BROW = [at(10.5, 14.2, -0.6, 0.6), at(9.8, 10.5, 3.0, 1.5), at(6.4, 8.1, 6.0, 2.0), at(3.3, 9.8, 7.0, 2.0), at(1.4, 11.7, 7.5, 1.8), at(0, 12.4, 7.6, 1.7)]
EYES, EYE_WAY, EYE_DOWN, EYE_SIZE = at(5.6, 13.0, 4.1), (0.24, -0.10, 1), (0.66, 1, 0), (3.05, 1.8, 1.05)
CHEEK, CHEEK_SIZE = at(8.2, 16.9, 2.9), (3.0, 3.6, 3.0)
JAW = [at(8.9, 17.9, 0.2, 1.6), at(6.9, 20.9, 2.6, 1.7), at(3.4, 22.3, 4.4, 1.75), at(0, 22.6, 4.8, 1.8)]
MOUTH, MOUTH_SIZE = at(5.9, 19.6, 6.2), (2.3, 2.9, 2.6)
# Its snout: how it comes out of the face, and the disc at its end: where, how far it looks up, half its width and height, that of its flat front, and how thick its rim is. Below that a fold across it
SNOUT, SNOUT_WIDE = [at(0, 13.6, 6.4, 1.5), at(0, 16.2, 7.6, 2.0), at(0, 19.0, 9.4, 2.35), at(0, 20.0, 11.2, 2.3)], 1.2
DISC, DISC_WAY, DISC_SIZE, FLAT, RIM = at(0, 20.1, 11.8), 0.10, (4.1, 3.15), (3.5, 2.6), 1.2
NOSTRIL, NOSTRIL_SIZE, NOSTRIL_LEANS = (1.6, -0.1), (0.62, 1.35), 0.15
FOLD = [at(0, 16.1, 9.6, 1), at(1.7, 16.3, 8.8, 1), at(2.9, 16.9, 6.6, 1)]
def on_wall(x, row, z):
    """A place aside, down the wall and out of it, by the row of the drawing in which one sees it"""
    return x, 1.455 * row - 0.925 * z, z


# The lip of the wall swings over it: the middle of its round edge, and how thick that is. On it lie the columns of the frame
LIP = [at(0, 5.9, 6.4, 2.7), at(3.4, 4.75, 6.2, 2.65), at(7.5, 2.4, 5.6, 2.5), at(10.2, 3.5, 5.5, 2.45), at(12.3, 4.7, 5.6, 2.45), at(14.4, 3.5, 5.4, 2.4), at(16.3, 2.7, 5.2, 2.35)]
# The blocks beside it: how far each stands out, and its outline
BLOCKS = [(3.9, [(12.0, 5.0), (16.2, 5.0), (16.2, 15.1), (12.0, 15.1)]), (4.6, [(12.0, 16.2), (16.2, 16.2), (16.2, 23.5), (9.4, 23.5), (10.8, 21.0), (12.0, 18.0)])]
NICHE, THORNS, BELOW_THEM = 2.4, 3.35, 10.0  # how far its dark ground stands out: further than the thorns of the wall, which are thick at their root and thin from this height on
TUSK = [at(4.8, 22.1, 5.2, 1.2), at(6.15, 21.8, 7.4, 1.42), at(7.05, 20.0, 8.5, 1.12), at(7.4, 17.5, 8.3, 0.14)]


def of_lip(x):
    """The middle of its round edge there, and how thick it is"""
    line = curve(LIP, 6)
    return [np.interp(x, line[:, 0], line[:, k]) for k in (1, 2, 3)]


def there(q):
    return from_looking_up(q, LOOKS_UP)


def back(p):
    return looking_up(p, LOOKS_UP)


# --- Its form --------------------------------------------------------------------------------------------------------

def of_disc(q):
    """Aside, down along the disc of its snout, and out of it"""
    c, s = np.cos(DISC_WAY), np.sin(DISC_WAY)
    y, z = q[:, 1] - DISC[1], q[:, 2] - DISC[2]
    return q[:, 0], y * c + z * s, z * c - y * s


def on_disc(around, out, wide, high, lean=0.0, down=0.0):
    """A place drawn on the disc: so many degrees around from its top, so far out of it, on an ellipse of this size"""
    c, s = math.cos(DISC_WAY), math.sin(DISC_WAY)
    up = high * math.cos(math.radians(around))
    down = down - up
    return wide * math.sin(math.radians(around)) + lean * up, DISC[1] + down * c - out * s, DISC[2] + down * s + out * c


def snout(q):
    x, down, out = of_disc(q)
    bridge = only(rod(q * (1 / SNOUT_WIDE, 1, 1), SNOUT), out, 0.2)
    disc = only((np.hypot(x / DISC_SIZE[0], down / DISC_SIZE[1]) - 1) * 3.2, np.abs(out + RIM / 2) - RIM / 2, 0.45)
    return melt(bridge, disc, 0.4) + 0.45 * swell(near_line(q, FOLD)[0], 0.5)


def face(q):
    out = melt(ball(q, SKULL, SKULL_SIZE), ball(q, HUMP, HUMP_SIZE), 1.6)
    out = melt(out, ball(q, CHEEK, CHEEK_SIZE), 1.4)
    out = melt(out, rod(q, JAW), 1.0)
    out = melt(out, ball(there(q), (0, 17.9, 0), (9.2, 7.5, 4.0)), 1.0)  # its neck goes to the wall
    return melt(melt(out, beside_eye(q), 0.8), rod(q, BROW), 1.2)


def of_eye(q):
    """Along the eye, down, and out of it"""
    return turned(q, EYES, frame(EYE_WAY, EYE_DOWN))


def eyeball(q):
    return ball(of_eye(q), (0, 0, 0.1), EYE_SIZE)


def mouth(q):
    """The open corner of its mouth, out of which the tusk stands"""
    return ball(q, MOUTH, MOUTH_SIZE)


def beside_eye(q):
    """The lids, a soft swelling around the eye"""
    return ball(of_eye(q), (0, 0, -0.6), (3.5, 2.25, 1.1))


def lip(q):
    down, out, thick = of_lip(np.abs(q[:, 0]))
    return (np.hypot(q[:, 1] - down, q[:, 2] - out) - thick) * 0.8


FORMS = {'head': lambda q: melt(face(q), snout(q), 0.8), 'face': face, 'snout': snout, 'disc': lambda q: of_disc(q)[2], 'tusk': lambda q: rod(q, TUSK, 5), '=eye': eyeball,
         '=mouth': lambda q: without(face(q), mouth(q)), '=wall': lambda q: there(q)[:, 2] - NICHE - 0.1}


# --- Its surface -----------------------------------------------------------------------------------------------------

def face_cage():
    c = Cage(FORMS, there, back)
    # The top of its head, from the brow to the wall, and the wall all around
    for name, x, y in (('W0', 0, 10.4), ('W1', 3.2, 10.9), ('W2', 6.6, 12.6), ('W3', 8.7, 15.2), ('W4', 9.2, 18.0), ('W5', 8.2, 21.2), ('W6', 5.4, 23.9), ('W7', 0, 25.4)):
        c.point(name, *back(np.array([(x, y, NICHE + 0.1)]))[0], on='face =wall')
    # Its brow: the top, the ridge, the lower edge, and where its lower side goes in to the eye. Its end runs out at the temple.
    c.points('U0 0 9.3 7.2, U1 1.6 7.7 7.2, U2 3.8 5.9 6.9, U3 6.9 5.2 5.9, U4 9.5 7.3 4.2, U5 11.2 10.3 3.0', on='face')
    c.points('V0 0 11.2, V1 2.1 9.9, V2 4.4 7.9, V3 6.9 7.1, V4 9.1 8.7, V5 10.3 11.1', on='face')
    c.points('A0 0 13.2 8.5, A1 1.8 13.1 7.2', on='head')
    c.points('L1 2.7 12.0 7.6, L2 4.6 10.2 7.0, L3 6.9 9.3 6.1, L4 8.3 11.2, L5 9.0 13.1', on='face')
    c.points('T 10.8 15.5 -0.5', on='face')
    c.grid('face', WAVE, 'U0 U1 U2 U3 U4 U5', 'V0 V1 V2 V3 V4 V5')
    for corners in ('V0 V1 A1 A0', 'V1 L1 A1', 'V1 V2 L2 L1', 'V2 V3 L3 L2', 'V3 V4 L4 L3', 'V4 V5 L5 L4', 'U5 T V5', 'V5 T L5'):
        c.face('face', WAVE, corners)
    for corners in ('W0 W1 U1 U0', 'W1 U2 U1', 'W1 W2 U3 U2', 'W2 W3 U4 U3', 'W3 U5 U4', 'W3 W4 T U5'):
        c.face('face', STONE, corners)
    # Its eye lies deep under it.
    c.points('t0 2.25 13.9 5.2', on='head')
    c.points('t1 3.15 13.2 4.9, t2 4.65 11.5 4.4, t3 6.6 10.95 4.1, e1 3.3 14.7 5.0, e2 4.7 15.25 4.7, e3 6.7 14.5 4.0, e4 8.0 13.0 3.7', on='=eye')
    for corners in ('A1 L1 t1 t0', 'L1 L2 t2 t1', 'L2 L3 t3 t2', 'L3 L4 t3'):
        c.face('=under', DARK, corners)
    c.points('r1 2.85 15.1', on='head')
    c.points('r2 4.6 16.05, r3 7.15 15.25, r4 8.75 13.2', on='face')
    for corners in ('t1 e1 r1 t0', 'e1 e2 r2 r1', 'e2 e3 r3 r2', 'e3 e4 r4 r3', 'e4 L4 r4'):
        c.face('=under', DARK, corners)
    for corners in ('t1 t2 e2 e1', 't2 t3 e3 e2', 't3 L4 e4 e3'):
        c.face('=eye', EYE, corners)
    c.line('A0 A1 L1 L2 L3 L4 L5 T')
    c.line('t1 t2 t3 L4 e4 e3 e2 e1', closed=True)
    c.line('r1 r2 r3 r4')
    # Its snout: out of the face, a rim that stands free, and a disc with two nostrils
    c.points('A2 2.45 15.0 5.4, A3 1.9 17.0 5.8, J0 0 17.4 5.8', on='head')
    middle = 'A0 A1 A2 A3 J0'.split()
    c.face('snout', SMOOTH, 'A1 t0 A2')
    for i, around in enumerate((0, 45, 90, 135, 180)):
        c.point(f'B{i}', *on_disc(around, -RIM - 0.05, 2.75, 2.25), free=True)
        c.point(f'D{i}', *on_disc(around, -0.5, *DISC_SIZE), free=True)
        c.point(f'd{i}', *on_disc(around, 0, *FLAT), free=True)
    for i in range(4):
        c.face('snout', SMOOTH, (middle[i], middle[i + 1], f'B{i + 1}', f'B{i}'))
        c.face('snout', SMOOTH, (f'B{i}', f'B{i + 1}', f'D{i + 1}', f'D{i}'))
        c.near_by(on_disc(45 * i + 22.5, -RIM - 0.05, 2.75, 2.25), *c.row((f'B{i}', f'B{i + 1}')))
        c.near_by(on_disc(45 * i + 22.5, -0.5, *DISC_SIZE), *c.row((f'D{i}', f'D{i + 1}')))
        c.near_by(on_disc(45 * i + 22.5, 0, *FLAT), *c.row((f'd{i}', f'd{i + 1}')))
        c.face('snout', SMOOTH, (f'D{i}', f'D{i + 1}', f'd{i + 1}', f'd{i}'))
    for i in range(5):
        c.whole(f'B{i} D{i}', f'D{i} d{i}')
    c.edge('A0 A1 t0 A2 A3 J0')
    c.nearly('A0-B0 0 14.95 9.0, A0-A1-B0-B1 0.95 15.0 8.75, A1-B1 1.7 15.1 7.9, A1-A2-B1-B2 2.2 15.6 7.2, A2-B2 2.45 16.4 6.9', on='snout')
    c.near_edge('A0-B0 A0-A1-B0-B1 A1-B1 A1-A2-B1-B2 A2-B2')
    n, m = NOSTRIL, NOSTRIL_SIZE

    def on_nostril(around):
        x, y, z = on_disc(around, 0, *m, NOSTRIL_LEANS)
        return x + n[0], y - n[1], z
    for i in range(4):
        c.point(f'n{i}', *on_nostril(90 * i), free=True)
    for i in range(8):
        c.nearly(f'=o{i} ' + ' '.join(map(str, on_nostril(45 * i))))
    flat = ['d0 d0-d1 =o0', 'd0-d1 d1 =o1 =o0', 'd1 d1-d2 =o2 =o1', 'd1-d2 d2 =o2', 'd2 d2-d3 =o2', 'd2-d3 d3 =o3 =o2', 'd3 d3-d4 =o4 =o3', 'd3-d4 d4 =o4', 'd4 =o5 =o4', 'd0 =o6 =o5 d4', 'd0 =o7 =o6', 'd0 =o0 =o7']
    c.face('disc', SMOOTH, 'd0 d1 n0', cut=[('disc', SMOOTH, corners) for corners in flat])
    for corners in ('d1 d2 n1 n0', 'd2 d3 n2 n1', 'd3 d4 n2', 'd4 n3 n2', 'd0 n0 n3', 'd0 n3 d4'):
        c.face('disc', SMOOTH, corners, cut=[])
    c.face('disc', DARK, 'n0 n1 n2 n3', cut=[('disc', DARK, corners) for corners in ('=o7 =o0 =o1', '=o7 =o1 =o2 =o6', '=o6 =o2 =o3 =o5', '=o5 =o3 =o4')])
    # Its cheek between the eye and the open corner of its mouth
    c.points('c1 8.5 14.9, C2 11.05 17.2 3.4', on='face')
    c.points('m1 4.1 18.7, m2 6.0 17.1, m3 7.95 18.2, m4 7.95 20.4, m6 4.2 20.7', on='face')
    c.points('h1 5.3 19.0, h2 6.7 18.7, h3 6.9 20.2, h4 5.4 20.5', on='=mouth')
    for corners in ('t0 r1 A2', 'L4 L5 r4', 'r3 r4 L5 c1', 'L5 T C2 c1', 'r2 r3 m2', 'r3 c1 m3 m2', 'c1 C2 m3', 'r1 r2 m2 A2', 'A2 m2 m1 A3', 'A3 m1 m6'):
        c.face('face', STONE, corners)
    # Its jaw with the tusks
    c.points('gu 5.3 21.6 4.6, gl 3.8 22.6 5.9, gd 4.9 23.9 5.5, gr 6.1 22.8 5.2', on='face tusk')
    c.points('Q0 0 21.2, J1 0 23.2', on='face')
    c.points('O0 0 25.2 4.9, O1 3.5 25.0 4.6, O2 7.2 23.9 2.6, O3 10.2 20.5 1.4', on='face')
    for corners in ('J0 A3 m6 Q0', 'Q0 m6 gl J1', 'm6 gu gl', 'J1 gl O1 O0', 'gl gd O1', 'gd gr O2 O1', 'gu m4 gr', 'm4 O3 O2 gr', 'C2 O3 m4 m3', 'W4 C2 T', 'W4 W5 O3 C2', 'W5 W6 O2 O3', 'W6 O1 O2', 'W6 W7 O0 O1'):
        c.face('face', STONE, corners)
    for corners in ('m1 m2 h2 h1', 'm2 m3 h2', 'm3 m4 h3 h2', 'm4 gu h4 h3', 'gu m6 h4', 'm6 m1 h1 h4', 'h1 h2 h3 h4'):
        c.face('=mouth', DARK, corners)
    c.edge('m1 m2 m3 m4 gu m6', closed=True)
    c.points('gt 7.4 17.0 8.3', free=True)
    c.tube('tusk', BONE, 'G', TUSK, (1.0, 2.0), 'gu gl gd gr', 'gt', 0.35, (-0.7, 0, 0.7))
    return c


def frame_cage(fine):
    """What the wall has around it: its lip, which swings over it with a round edge, and two blocks on each side that carry that"""
    c = Cage({'lip': lip, 'niche': lambda q: q[:, 2] - NICHE}, there, back)
    knots = [x for x, *_ in LIP]
    inside = BLOCKS[0][1][0][0]  # here the dark ground of the niche ends, at the blocks
    columns = sorted(knots + [inside] + ([(a + b) / 2 for a, b in zip(knots, knots[1:]) if b < inside or a > inside] if fine else []))
    angles = (-115, -70, -25, 20, 65, 110) if fine else (-105, -35, 30, 100)
    rows = [[] for _ in range(len(angles) + 2)]
    for i, x in enumerate(columns):
        down, out, thick = of_lip(x)
        for k, angle in enumerate(angles):
            a = math.radians(angle)
            c.point(f'w{k}_{i}', x, down + thick * (VIEWER[1] * math.cos(a) + VIEWER[2] * math.sin(a)), out + thick * (VIEWER[2] * math.cos(a) - VIEWER[1] * math.sin(a)), free=True)
            rows[k + 1].append(f'w{k}_{i}')
        low = there(np.array([c.at[c.names[f'w{len(angles) - 1}_{i}']]]))[0]
        c.place(f'T{i} {x} 0 0, R{i} {x} {low[1] + 0.5} {THORNS + 0.05}', free=True)
        rows[0].append(f'T{i}'), rows[-1].append(f'R{i}')
    names = [' '.join(row) for row in rows]
    c.grid('top', FRAME, *names[:2])
    c.grid('lip', WAVE, *names[1:-1])
    c.grid('under', FRAME, *names[-2:])
    end, many = len(columns) - 1, len(angles)
    c.place(f'S {columns[-1]} 0 {THORNS}', free=True)
    c.face('end', FRAME, f'T{end} w0_{end} w{many - 1}_{end} S'), c.face('end', FRAME, f'S w{many - 1}_{end} R{end}')
    for k in range(many // 2 - 1):
        c.face('end', WAVE, f'w{k}_{end} w{k + 1}_{end} w{many - 2 - k}_{end} w{many - 1 - k}_{end}')
    # The dark ground of the niche between them, and below that what closes it to the wall
    under = [there(np.array([c.at[c.names[f'R{i}']]]))[0][1] for i in range(len(columns))]
    side = [(x, 1.455 * row - 0.925 * BLOCKS[1][0]) for x, row in BLOCKS[1][1][:3:-1]]
    c.place(f'M0 0 {BELOW_THEM} {NICHE}, M1 {inside / 2} {BELOW_THEM} {NICHE}, M2 {inside} {BELOW_THEM} {NICHE}, N1 0 27.0 {NICHE}, n1 0 27.0 0, '
            + ', '.join(f'B{i} {x} {y} {NICHE}' for i, (x, y) in enumerate(side, 1)) + f', b2 {side[1][0]} {side[1][1]} 0', free=True)
    last = columns.index(inside)
    turns = last // 3, last - last // 3  # it hangs from the lip
    for i in range(last):
        c.face('niche', DARK, f'R{i} R{i + 1} M{sum(i >= turn for turn in turns)}')
    for corners in (f'R{turns[0]} M1 M0', f'R{turns[1]} M2 M1', 'M0 M1 B2 N1', 'M1 M2 B1 B2', 'N1 B2 b2 n1'):
        c.face('niche', DARK, corners)

    for b, (out, corners_) in enumerate(BLOCKS):
        around = np.array([(x, 1.455 * row - 0.925 * out) for x, row in corners_])
        if b == 0:  # it reaches up to the lip
            around[:2, 1] = np.interp(around[:2, 0], columns, under) + ((0.25, 0.1) if fine else (0.5, 0.25))
        before, after = np.roll(around, 1, axis=0) - around, np.roll(around, -1, axis=0) - around
        before, after = before / np.hypot(*before.T)[:, None], after / np.hypot(*after.T)[:, None]
        inside = around + 0.6 * (before + after) / np.abs(before[:, 0] * after[:, 1] - before[:, 1] * after[:, 0])[:, None]
        rows = []
        for letter, line, z in (('a', around, 0), ('b', around, out - 0.6), ('c', inside, out)) if fine else (('a', around, 0), ('b', around, out)):  # the near level has a narrow edge around its front
            rows.append([f'{letter}{b}_{i}' for i in range(len(line))])
            for name, (x, y) in zip(rows[-1], line):
                c.place(f'{name} {x} {y} {z}', free=True)
        c.grid(f'stone{b}', FRAME, *(row + row[:1] for row in rows))
        c.edge(rows[1], closed=True)
        front = rows[-1]
        for corners in ((0, 1, 2, 3),) if len(front) == 4 else ((0, 1, 2, 5), (5, 2, 4), (4, 2, 3)):
            c.face(f'stone{b}', FRAME, [front[i] for i in corners])
    return c


def on_lip(q):
    return lip(q) < 0.6


def tone(p, normal, light, out, paint):
    """What looks up is pale, most of all the round edge of the lip and the brow below it, and what looks down is dark. The blocks beside its face are darker than that."""
    worn, sunk = np.maximum(out, 0), np.maximum(-out, 0)
    above = (paint == FRAME) & (p[:, 1] < 8) & (p[:, 2] < 5.5) & (np.abs(p[:, 0]) < 11.9)
    q = back(p)
    brow = np.interp(np.abs(q[:, 0]), [0, 1.6, 3.8, 6.9, 9.5, 11.2], [9.3, 7.7, 5.9, 5.2, 7.3, 10.3])
    shaded = (paint == STONE) * ease(0.3, -0.5, q[:, 1] - brow) * (np.abs(q[:, 0]) < 11.4)
    base = np.select([(paint == STONE) | (paint == SMOOTH), (paint == WAVE) & (q[:, 1] > 5) & (q[:, 2] < 9) & (np.abs(q[:, 1] - brow) < 9) & (np.abs(q[:, 0]) < 11.6) & ~on_lip(q), paint == WAVE, above, paint == FRAME, paint == BONE], [0.70, 0.04, 0.05, 0.42, 0.60, 0.0], 0.0) + 0.3 * shaded
    # Its snout comes forward into the light, most of all the fold on top of it.
    x, down, before = of_disc(q)
    nose = (paint == STONE) * np.maximum(ease(-2.2, -1.2, before) * (np.hypot(x / DISC_SIZE[0], down / DISC_SIZE[1]) < 1.1), 0.9 * ease(2.6, 1.4, np.abs(q[:, 0])) * ease(4.5, 6.0, q[:, 2]) * ease(12.6, 14.0, q[:, 1]) * ease(22.0, 20.5, q[:, 1]))
    fold = (paint == STONE) * swell(np.hypot(q[:, 0] / 1.7, (q[:, 1] + 0.273 * q[:, 2] + 0.21) / 1.107 - 16.9), 0.9) * (q[:, 2] > 6)
    base = base - 0.36 * nose - 0.3 * fold
    joint = (paint == FRAME) & (p[:, 1] > 1.455 * 15.0 - 0.925 * 3.9) & (p[:, 1] < 1.455 * 16.4 - 0.925 * 3) & (np.abs(p[:, 0]) > 11.9) & (np.abs(normal[:, 1]) > 0.8)
    pale, dark = pale_and_dark(normal, True)
    much = np.select([paint == WAVE, above, paint <= FRAME], [0.36, 0.0, 0.5], 0.0)
    out = base - much * pale + 0.36 * dark * ((paint <= FRAME) | (paint == WAVE)) - 0.8 * worn + 1.0 * sunk + 0.08 * rough(p, 2.5, 1)
    return np.where(joint, 1.0, out)


def light_on_eye(p, light):
    """The brow keeps the light from the upper half of the eye."""
    return 0.5 + 0.5 * ease(-1.4, 1.0, of_eye(back(p))[:, 1])


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    mask, far = Figure('tusked', on_wall=True), face_cage().begin()
    mask.build([far.divided(), frame_cage(True).begin()], tone, same={SMOOTH: STONE}, lit={EYE: light_on_eye})
    mask.build([far, frame_cage(False).begin()], tone, same={SMOOTH: STONE}, lit={EYE: light_on_eye})
    size = write(out / 'fortress/tusked.glb', mask.grades, mask.views, __file__)
    mask.say(f'{size} bytes')
