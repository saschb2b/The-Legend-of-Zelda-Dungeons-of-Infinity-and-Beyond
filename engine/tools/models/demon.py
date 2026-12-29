"""The statue of the boar demon in the fortress (12:51): it sits on its plinth with its fists on its knees, in a dark robe with the sign of three triangles on its lap,
and red wings are folded behind it. The drawing lies at the columns 124 to 127 and the rows 70 to 73 of the original's sheet. One sees something at the place y and
the height z in its row 5.5 + 0.829 y - 0.559 z, and all proportions are measured that way.

  blender -b --factory-startup -t 4 -P engine/tools/models/demon.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

STONE, BONE, RED, EYE, PLATE, MOUTH, DEEP, SMOOTH, SIGNED, HORNS = range(10)  # what is smooth is its stone where hands and rain have polished it, its horns most of all

# The plinth: half its width, its two ends, and the heights of its two steps
SIDE, BACK, FRONT, STEP, TOP = 15.5, 4.8, 32.0, 2.0, 3.0
# The head looks up to whoever comes: it is turned back by so much around its neck, and it is so much lower than wide. All that belongs to it is given as if it
# looked straight ahead and were not.
NECK, LOOKS_UP, LOW = (17.8, 17.5), 0.40, 0.82
TEMPLES, FROM, FULL = 0.79, 18.5, 24.0  # above its cheeks it gets narrower, down to this part of its width, or its horns would not lie where they are drawn, one pixel outside of the cheeks
SKULL, SKULL_SIZE = (0, 15.2, 23.0), (7.0, 6.4, 6.6)
FACE, FACE_SIZE = (0, 18.8, 17.9), (5.7, 4.1, 4.2)
JAW = [(6.2, 16.8, 17.2, 1.6), (5.2, 19.9, 14.3, 1.6), (2.9, 22.3, 12.9, 1.5), (0, 22.8, 12.7, 1.5)]
CHEEK, CHEEK_SIZE = (5.3, 18.9, 19.5), (2.35, 2.7, 2.0)
BROW = [(7.2, 16.6, 26.0, 0.6), (4.9, 20.4, 25.0, 1.0), (2.3, 22.2, 22.7, 1.15), (0, 22.6, 21.6, 1.1)]
EYES, EYE_WAY, EYE_DOWN, EYE_SIZE = (3.75, 20.5, 21.2), (0.30, 0.90, 0.25), (0.50, 0, -1), (2.75, 1.75, 1.1)
INNER_END = (2.7, 4.0)  # of each eye, aside from the middle: as drawn, only its outer half is red
MOUTH_LINE = [(0, 24.2, 14.5, 1), (3.0, 23.4, 14.3, 1), (5.2, 21.4, 15.2, 1), (6.9, 18.8, 16.9, 1)]
# Its snout: how it comes out of the face, and the disc at its end: where, how far it looks up, half its width and height, that of its flat front, and how thick its rim is
SNOUT, SNOUT_WIDE = [(0, 20.6, 21.6, 1.3), (0, 21.9, 18.5, 1.95), (0, 23.6, 16.75, 2.2), (0, 25.4, 16.25, 2.25)], 1.2
FOLD = [(2.2, 22.4, 17.2, 1), (1.3, 23.2, 18.5, 1), (0, 23.5, 18.9, 1)]
DISC, DISC_WAY, DISC_SIZE, FLAT, RIM = (0, 26.1, 16.35), 0.30, (2.85, 2.55), (2.42, 2.1), 1.0
NOSTRIL, NOSTRIL_SIZE, NOSTRIL_LEANS = (1.4, 0.05), (0.52, 1.2), 0.12
TUSK = [(4.3, 22.9, 12.2, 0.88), (5.15, 24.6, 13.0, 1.0), (5.75, 25.3, 15.5, 0.9), (6.05, 24.9, 18.9, 0.1)]
# Its teeth hang in the hollow of its mouth between its snout and each tusk: from where to where at the lip and at their ends, and how far down these are. For whoever looks from
# above the inner one is behind its snout, and the drawing has one.
TEETH, ENDS = [(2.0, 2.9, 2.25, 2.7), (3.15, 4.2, 3.4, 3.95)], 13.6
HORN = [(4.4, 16.2, 27.5, 1.75), (7.4, 15.0, 29.1, 1.9), (9.75, 15.6, 27.4, 1.75), (10.2, 17.7, 24.4, 1.35), (9.55, 19.8, 21.4, 0.15)]
# Its body
SHOULDER, ELBOW, WRIST = (12.0, 16.8, 9.9), (13.3, 19.6, 6.0), (10.0, 23.2, 7.4)
HIP, KNEE, ANKLE = (4.0, 15.0, 6.5), (8.8, 23.0, 6.6), (8.8, 24.0, 4.0)
# Three fingers grip its knee, each with a knuckle, a joint and an end. A thumb lies beside them.
DIGITS = [[(a + 0.15, 23.6, 9.4, 0.9), (a, 24.8 + far, 10.35, 1.16), (a, 26.0 + far, 10.1, 0.84), (to, 27.1 + far, 9.2, 1.06), (to, 27.35 + far, 7.6, 0.84), (to, 26.3 + far, 6.5, 0.6)]
          for a, to, far in ((7.6, 7.3, 0), (9.45, 9.2, 0.3), (11.2, 11.1, -0.1))]
THUMB = [(7.7, 23.4, 8.8, 0.95), (6.3, 24.4, 8.8, 0.95), (6.0, 25.7, 8.2, 0.8), (6.35, 26.5, 7.3, 0.5)]
# Three broad toes stand out from under them.
TOES = [[(x, 27.4, 4.5, 1.25), (x, 28.0, 4.6, 1.3), (to, 28.7 + far, 4.0, 1.15)] for x, to, far in ((7.0, 6.75, 0), (9.05, 9.05, 0.3), (11.1, 11.35, -0.1))]
INSTEP, INSTEP_SIZE = (9.05, 26.2, 4.4), (3.3, 2.8, 2.3)
# Where hands have worn it light: on its shoulders, its lower arms, and the knuckles and joints of its fingers
WORN = [((12.7, 19.4, 12.0), 2.1), ((13.1, 21.4, 8.6), 1.6)] + [((x, y + 0.45 * thick, z + 0.85 * thick), 1.15) for path in DIGITS for x, y, z, thick in (path[1], path[3])]
# Its lap falls from below the chin to the edge over its feet. On it lies the sign: the rows of its tip, its middle and its base, and half its width there
LAP = [(22.4, 14.6), (24.5, 12.8), (26.1, 10.6), (27.0, 8.4), (27.35, 6.6), (27.8, 5.6), (27.5, 4.6), (26.4, 4.0), (26.1, 3.0)]
SIGN, SIGN_WIDE = (12.1, 15.3, 18.5), 5.65
# Each wing hangs in two folds from its long fingers: how far aside they are, and the height of their tips and how far forward these are
FINGERS = [(11.1, 24.5, 9.0), (14.5, 24.1, 8.6)]
# The way to the viewer
UP, OUT = 0.82912, 0.55906


def narrower(z):
    """What is left of its width at this height"""
    return 1 - (1 - TEMPLES) * ease(FROM, FULL, z)


def of_head(p):
    c, s = np.cos(LOOKS_UP), np.sin(LOOKS_UP)
    y, z = p[:, 1] - NECK[0], p[:, 2] - NECK[1]
    up = NECK[1] + (z * c - y * s) / LOW
    return np.column_stack([p[:, 0] / narrower(up), NECK[0] + (y * c + z * s) / LOW, up])


def from_head(h):
    c, s = np.cos(LOOKS_UP), np.sin(LOOKS_UP)
    y, z = (h[:, 1] - NECK[0]) * LOW, (h[:, 2] - NECK[1]) * LOW
    return np.column_stack([h[:, 0] * narrower(h[:, 2]), NECK[0] + y * c - z * s, NECK[1] + y * s + z * c])


# Three drawings: its head from its own front, all of it as the game sees it, and its wings straight from the front. In each a place is aside, down, and out to the viewer.
def head_there(q):
    return from_head(np.column_stack([q[:, 0], q[:, 2], -q[:, 1]]))


def head_back(p):
    h = of_head(p)
    return np.column_stack([h[:, 0], -h[:, 2], h[:, 1]])


def there(q):
    return np.column_stack([q[:, 0], UP * q[:, 1] + OUT * q[:, 2], UP * q[:, 2] - OUT * q[:, 1]])


def back(p):
    return np.column_stack([p[:, 0], UP * p[:, 1] - OUT * p[:, 2], OUT * p[:, 1] + UP * p[:, 2]])


def wing_there(q):
    return np.column_stack([q[:, 0], q[:, 2], -q[:, 1]])


def wing_back(p):
    return np.column_stack([p[:, 0], -p[:, 2], p[:, 1]])


# Its forms are drawn as if it leaned back to whoever looks from above. In the end it sits upright: each place goes along that line of sight, so one sees it where it was. Its face comes to
# stand, its lap lies level under the sign, and its wings hang straight down. How far a place goes, from row to row: in its face, at its arms, at the cloth on its lap, which goes on below
# its chin, and at its wings. At the floor nothing moves.
HEAD_GOES = [(-9, 2.6), (-2, 2.2), (5, 1.5), (11.3, -2.5), (13, -2.9), (30, -2.9)]
ARMS_GO = [(-9, 2.6), (-2, 2.2), (4.3, 1.5), (7.5, 0.5), (10, 0), (30, 0)]
CLOTH_GOES = [(-9, -3.9), (13.2, -3.9), (15.7, -2.7), (17.7, -0.5), (19.0, 0), (30, 0)]
WINGS_GO = [(-9, 5.6), (-7.1, 3.85), (-5, 2.0), (-2.8, 0.3), (0.5, -1.5), (3.1, -2.1), (5, -1.8), (6.6, -0.6), (30, 0)]
TALLER = 0.26  # and all of it goes on along that line the further, the higher it lies: what is higher for the same picture stands more upright
HALF = [(-9, 8.0), (11.0, 8.0), (13.5, 4.7), (30, 4.7)]  # how far the middle reaches to each side
DISC_ROW, DISC_GOES, DISC_TURNS = 9.45, 0.45, -0.55  # the disc of its snout goes as one
ROWS = np.arange(-12, 32, 0.1)


def softly(knots):
    """A line through these knots without corners"""
    line, weight = np.interp(ROWS, *zip(*knots)), np.exp(-0.5 * (np.arange(-30, 31) / 7) ** 2)
    return np.convolve(np.pad(line, 30, mode='edge'), weight / weight.sum(), mode='valid')


HEAD_LINE, ARMS_LINE, CLOTH_LINE, WINGS_LINE, HALF_LINE = map(softly, (HEAD_GOES, ARMS_GO, CLOTH_GOES, WINGS_GO, HALF))


def way_up(p, of):
    """How far a place of its 'head', its 'body' or its 'wings' goes along the line of sight, if it is well above the floor. What they share goes the same way in both."""
    x, row = np.abs(p[:, 0]), UP * p[:, 1] - OUT * p[:, 2]
    middle, arms, cloth, wings, half = (np.interp(row, ROWS, line) for line in (HEAD_LINE, ARMS_LINE, CLOTH_LINE, WINGS_LINE, HALF_LINE))
    if of != 'head':
        middle = middle + (cloth - middle) * ease(8.8, 10.4, row)
    out = arms + (middle - arms) * ease(half + 2.2, half, x)
    if of == 'head':
        disc = ease(1.8, 0.95, np.hypot(x / 3.1, (row - DISC_ROW) / 2.05))
        out = out + (DISC_GOES + DISC_TURNS * (row - DISC_ROW) - out) * disc
    return out + (wings - out) * ease(6.8, 9.2, x) if of == 'wings' else out


def taller(p, of):
    """How much further each place goes for every unit that it lies above the plinth. Its wings hang straight down as they are."""
    return TALLER * (1 - ease(6.8, 9.2, np.abs(p[:, 0]))) if of == 'wings' else np.full(len(p), TALLER)


def upright(p, of):
    p = p + (way_up(p, of) * ease(TOP, TOP + 11, p[:, 2]))[:, None] * (0, OUT, UP)
    return p + (taller(p, of) * np.maximum(p[:, 2] - TOP, 0))[:, None] * (0, OUT, UP)


def leaning(p, of):
    """The other way"""
    more = taller(p, of)
    p = p - (more * np.maximum(p[:, 2] - TOP, 0) / (1 + more * UP))[:, None] * (0, OUT, UP)
    way, z = way_up(p, of), p[:, 2]
    for _ in range(40):
        z = p[:, 2] - UP * way * ease(TOP, TOP + 11, z)
    return p + ((z - p[:, 2]) / UP)[:, None] * (0, OUT, UP)


# --- Its form --------------------------------------------------------------------------------------------------------

def of_disc(h):
    """Aside, up along the disc of its snout, and out of it"""
    c, s = np.cos(DISC_WAY), np.sin(DISC_WAY)
    y, z = h[:, 1] - DISC[1], h[:, 2] - DISC[2]
    return h[:, 0], z * c - y * s, y * c + z * s


def on_disc(around, out, wide, high, lean=0.0):
    """A place drawn on the disc: so many degrees around from its top, so far out of it, on an ellipse of this size"""
    c, s = math.cos(DISC_WAY), math.sin(DISC_WAY)
    up = high * math.cos(math.radians(around))
    return wide * math.sin(math.radians(around)) + lean * up, -(DISC[2] + up * c + out * s), DISC[1] - up * s + out * c


def behind_rim(around, wide=2.54, high=2.22):
    """A place where the snout goes over into the rim of its disc"""
    x, row, y = on_disc(around, -RIM - 0.2, wide, high)
    return x, row - 0.1 * math.cos(DISC_WAY), y - 0.1 * math.sin(DISC_WAY)


def snout(h):
    x, up, out = of_disc(h)
    bridge = only(rod(h * (1 / SNOUT_WIDE, 1, 1), SNOUT), out, 0.2)
    disc = only((np.hypot(x / DISC_SIZE[0], up / DISC_SIZE[1]) - 1) * 2.6, np.abs(out + RIM / 2) - RIM / 2, 0.3)
    return melt(bridge, disc, 0.35) + 0.3 * swell(near_line(h, FOLD)[0], 0.4)


def face(h):
    out = melt(ball(h, SKULL, SKULL_SIZE), ball(h, FACE, FACE_SIZE), 2.2)
    out = melt(out, ball(h, CHEEK, CHEEK_SIZE), 0.9)
    out = melt(out, rod(h, JAW), 0.8)
    out = melt(out, rod(h, BROW), 1.0)
    return out + 0.5 * swell(near_line(h, MOUTH_LINE)[0], 0.4)


def head(h):
    return melt(face(h), snout(h), 0.6)


def of_eye(h):
    """Along the eye, down, and out of it"""
    return turned(h, EYES, frame(EYE_WAY, EYE_DOWN))


def eyeball(h):
    return ball(of_eye(h), (0, 0, 0.3), EYE_SIZE)


def fist(p):
    out = ball(p, (9.4, 23.9, 8.6), (2.6, 2.1, 1.5))
    for path in DIGITS:
        out = melt(out, rod(p, path, 5), 0.12)
    return melt(out, rod(p, THUMB, 5), 0.12)


def arm(p):
    """The trunk, the shoulders and the arms down to the wrists"""
    trunk = melt(ball(p, (0, 13.6, 10.0), (8.4, 5.4, 7.4)), rod(p, [(3.5, 13.0, 15.0, 3.4), (8.0, 14.6, 13.0, 2.7), (*SHOULDER, 2.6)]), 1.5)
    shoulder = turned(p, SHOULDER, frame((0.35, 0.75, 0.55), (0.35, 0.2, -1)))
    out = melt(ball(shoulder, (0, 0, 0), (3.1, 3.7, 3.3)), rod(p, [(*SHOULDER, 2.2), (13.4, 18.0, 8.0, 2.2), (*ELBOW, 1.7)]), 0.7)
    out = melt(out, rod(p, [(*ELBOW, 1.7), (12.4, 21.6, 6.9, 2.15), (*WRIST, 1.45)]), 0.35)
    return melt(trunk, out, 0.8)


def stone(p):
    return melt(arm(p), fist(p), 0.35)


def lap(p):
    """Its belly bulges below the cloth, which ends in a hem over its feet."""
    line = curve([(*at, 0, 0) for at in LAP], 6)
    return (p[:, 1] - np.interp(-p[:, 2], -line[:, 1], line[:, 0]) + 0.045 * p[:, 0] ** 2) * 0.7


def robe(p):
    """Over chest and legs, down to the plinth, and flat over its lap"""
    out = melt(ball(p, (0, 16.0, 9.4), (8.8, 6.6, 7.4)), box(p, (0, 21.0, 3.6), (6.2, 6.2, 2.6), 1.0), 1.5)
    out = melt(out, box(p, (6.0, 15.4, 3.4), (6.8, 4.4, 1.6), 1.2), 0.8)
    leg = melt(rod(p, [(*HIP, 3.8), (*KNEE, 2.8)]), rod(p, [(*KNEE, 2.4), (*ANKLE, 1.9)]), 0.8)
    front = only(only(lap(p), np.abs(p[:, 0]) - 6.4, 2.0), only(p[:, 2] - 14.2, 17.0 - p[:, 1]))
    return melt(melt(out, leg, 1.0), front, 1.6)


def toes(p):
    """A broad foot with three toes"""
    return melt(np.min([rod(p, path, 4) for path in TOES], axis=0), ball(p, INSTEP, INSTEP_SIZE), 0.5)


def ridge_of_wing(x):
    """1 on the ridges of the wing's two folds, 0 between them and at its edges"""
    return np.clip(1 - np.min([np.abs(x - finger[0]) for finger in FINGERS], axis=0) / 1.75, 0, 1)


def sheet(x, z):
    return 8.6 + 2.6 * ridge_of_wing(x) - 0.018 * (z - 11) ** 2


def wing(p):
    """A sheet that hangs in folds from its fingers"""
    x, y, z = p.T
    out = np.maximum(np.abs(y - sheet(x, z)) - 0.75, 6.4 - x) * 0.6
    for across, high, forward in FINGERS:
        out = melt(out, rod(p, [(across, forward, high, 0.15), (across + 0.1, forward + 1.7, high - 3.4, 0.75), (across, forward + 2.9, 12.0, 0.85), (across - 0.2, forward + 2.4, 3.4, 0.7)]), 0.3)
    return out


def plinth(p):
    return np.minimum(box(p, (0, (BACK + FRONT) / 2, STEP / 2 - 1), (SIDE, (FRONT - BACK) / 2, STEP / 2 + 1), 0.3),
                      box(p, (0, (BACK + FRONT) / 2, TOP / 2 - 1), (SIDE - 1.5, (FRONT - BACK) / 2 - 1.5, TOP / 2 + 1), 0.3))


def in_head(form):
    return lambda q: form(np.column_stack([q[:, 0], q[:, 2], -q[:, 1]]))


def in_body(form):
    return lambda q: form(there(q))


HEAD = {'head': in_head(head), 'face': in_head(face), 'snout': in_head(snout), 'disc': in_head(lambda h: of_disc(h)[2]), 'horn': in_head(lambda h: rod(h, HORN, 5)), '=rim': in_head(lambda h: rod(h, HORN, 5) - 0.55), '=pit': in_head(lambda h: face(h) + 0.45),
        'tusk': in_head(lambda h: rod(h, TUSK, 5)), '=eye': in_head(eyeball), '=socket': in_head(lambda h: face(h) + 0.25), '=mouth': in_head(lambda h: face(h) + 0.9),
        '=body': lambda q: np.minimum(arm(head_there(q)), robe(head_there(q)))}
BODY = {'stone': in_body(stone), 'robe': in_body(robe), 'foot': in_body(toes), '=floor': in_body(lambda p: p[:, 2] - TOP), '=sign': in_body(lambda p: robe(p) - 0.45)}
WING = {'wing': lambda q: wing(wing_there(q))}
HORN_DRAWN, TUSK_DRAWN = [[(x, -z, y, thick) for x, y, z, thick in path] for path in (HORN, TUSK)]
VIEWER = (0, -0.545, 0.838)
RING = 'R0 R1 R2 R3 R4 R5'


# --- Its surface -----------------------------------------------------------------------------------------------------

def head_cage(fine):
    c = Cage(HEAD, head_there, head_back)
    # Its skull, with the roots of its horns
    c.points('K0 0 -29.4 13.6, K1 0 -26 9.6, K2 0 -22.5 8.9, S1 7.0 -23.4 15.4, S3 6.2 -23.0 11.7')
    c.points('P0 0 -27.0, P2 2.7 -27.1', on='head')
    c.points('R0 0 -13.0 19.0, R1 3.2 -13.8 18.0, R2 4.0 -16.2 16.0, R3 5.5 -19.3 13.6, R4 2.8 -20.8 9.8, R5 0 -19.6 9.7', on='face =body')
    c.points('Gu 3.4 -28.9 15.9, Gf 4.7 -27.2 18.1, Gd 6.1 -25.9 16.5, Gb 4.9 -27.6 14.2', on='face =rim')
    c.points('Hu 4.0 -29.0 16.0, Hf 4.9 -27.6 17.7, Hd 5.8 -26.5 16.4, Hb 4.9 -27.9 14.7', on='horn =pit')  # in a groove around it
    # Its brow: the crease above it, its ridge, and its lower edge over the eye. Its end stands out beside the head.
    c.points('U0 0 -23.3, U1 2.95 -24.8, V0 0 -22.2, V1 3.3 -23.4, L1 1.62 -21.1, L2 4.3 -23.2', on='head')
    c.points('A0 0 -20.55 22.8', on='face snout')
    c.points('T1 7.65 -26.2 16.9, T2 7.65 -25.3 16.8', free=True)
    c.nearly('U0-U1 1.5 -23.65, U1-Gd 4.5 -25.75, V0-V1 1.7 -22.5, V1-T1 5.5 -25.5, L1-L2 2.9 -21.95, L2-T2 6.0 -24.9, V1-T1-T2-L2 5.8 -25.1', on='head')
    c.nearly('A0-L1 0.85 -20.8 22.8', on='face snout')
    c.nearly('T1-T2 7.88 -25.75 17.1, Gd-T1 6.95 -26.25 16.45, Gd-S1-T1-T2 6.9 -25.2 15.7')
    c.nearly('U0-V0 0 -22.95, U0-U1-V0-V1 1.6 -23.2, U1-V1 3.1 -24.35, U1-Gd-T1-V1 5.1 -25.5', on='head')
    for corners in ('K0 P0 P2 Gu', 'P2 Gf Gu', 'P0 U0 U1 P2', 'P2 U1 Gd Gf'):  # its bare crown, which many hands have touched
        c.face('head', SMOOTH, corners)
    for corners in ('K1 K0 Gu Gb', 'K1 Gb S3 K2', 'Gb Gd S1 S3', 'K2 S3 R4 R5', 'S3 S1 R3 R4', 'Gd S1 T2 T1'):
        c.face('head', STONE, corners)
    for corners in ('U0 U1 V1 V0', 'U1 Gd T1 V1', 'V0 V1 L2 L1', 'V1 T1 T2 L2', 'V0 L1 A0'):
        c.face('head', SMOOTH, corners)
    c.edge('U0 U1 Gd')
    c.grid('pit', STONE, 'Gu Gf Gd Gb Gu', 'Hu Hf Hd Hb Hu', still='across')
    c.line('Gu Gf Gd Gb', closed=True)
    c.line('V0 V1 T1')
    c.edge('L1 L2 T2')
    # Its eye. In the near level it lies under the brow, whose lower side goes in to it.
    c.points('e4 6.2 -21.95, e6 5.3 -20.05, e5 3.05 -19.4', on='face')
    c.nearly('L1-e5 1.95 -20.5 21.9, e5 2.95 -19.43 21.8, e5-e6 4.05 -19.45 21.4, e6 5.15 -20.1 21.1, e4-e6 5.9 -20.9 20.5', on='=eye face')
    c.nearly('e4 6.25 -21.8 20.0, L2-e4 5.4 -22.8 20.15, =t2 3.95 -22.65 21.0, =t1 2.75 -22.1 21.6')
    c.nearly('=c1 2.85 -20.7, =c2 3.95 -21.0, =c3 5.1 -21.4', on='=eye')
    c.nearly('L2-T2-S1-e4 6.15 -23.3', on='head')
    c.face('=eye', EYE, 'L1 L2 e6 e5', cut=[('head', STONE, corners) for corners in ('L1 L1-L2 =t1 L1-e5', 'L1-L2 L2 =t2 =t1', 'L2 L2-e4 =t2')] + [('=eye', EYE, corners) for corners in (
        'L1-e5 =t1 =c1', '=t1 =t2 =c2 =c1', '=t2 L2-e4 =c3 =c2', 'L1-e5 =c1 e5', '=c1 =c2 e5-e6 e5', '=c2 =c3 e6 e5-e6', '=c3 e4-e6 e6', '=c3 e4 e4-e6', 'L2-e4 e4 =c3')])
    c.face('=eye', EYE, 'L2 e4 e6', cut=[])
    # Its snout: out of the face, a rim, and a disc with two nostrils
    c.points('A2 2.35 -18.2 22.4, A3 2.0 -15.2 22.6, J0 0 -14.45 23.0', on='face snout')
    middle = 'A0 L1 A2 A3 J0'.split()
    for i, around in enumerate((0, 45, 90, 135, 180)):
        c.point(f'B{i}', *behind_rim(around), free=True)
        c.point(f'D{i}', *on_disc(around, -0.4, *DISC_SIZE), free=True)
        c.point(f'd{i}', *on_disc(around, 0, *FLAT), free=True)
    for i in range(4):
        c.face('snout', SMOOTH, (middle[i], middle[i + 1], f'B{i + 1}', f'B{i}'))
        c.face('snout', SMOOTH, (f'B{i}', f'B{i + 1}', f'D{i + 1}', f'D{i}'))
        c.near_by(behind_rim(45 * i + 22.5), *c.row((f'B{i}', f'B{i + 1}')))
        c.near_by(on_disc(45 * i + 22.5, -0.4, *DISC_SIZE), *c.row((f'D{i}', f'D{i + 1}')))
        c.near_by(on_disc(45 * i + 22.5, 0, *FLAT), *c.row((f'd{i}', f'd{i + 1}')))
        c.face('snout', SMOOTH, (f'D{i}', f'D{i + 1}', f'd{i + 1}', f'd{i}'))
        if i > 1:
            c.nearly(f'{middle[i]}-{middle[i + 1]}-B{i}-B{i + 1} ' + ('1.9 -15.6 23.7' if i == 2 else '0.95 -14.6 23.9'), on='snout')
    for i in range(5):
        c.whole(f'B{i} D{i}', f'D{i} d{i}')
    c.edge('A0 L1 A2 A3 J0')
    c.nearly('A0-B0 0 -19.35 23.3, A0-L1-B0-B1 0.9 -19.35 23.2, L1-B1 1.7 -19.0 23.0, L1-A2-B1-B2 2.15 -18.35 22.9, A2-B2 2.45 -17.3 23.1', on='snout')
    c.near_edge('A0-B0 A0-L1-B0-B1 L1-B1 L1-A2-B1-B2 A2-B2')
    n, m = NOSTRIL, NOSTRIL_SIZE

    def on_nostril(around, more=0.0):
        x, row, y = on_disc(around, 0, m[0] + more, m[1] + more, NOSTRIL_LEANS)
        return x + n[0], row - n[1], y
    for i in range(4):
        c.point(f'n{i}', *on_nostril(90 * i), free=True)
    for i in range(8):
        c.nearly(f'=o{i} ' + ' '.join(map(str, on_nostril(45 * i))))
    flat = ['d0 d0-d1 =o0', 'd0-d1 d1 =o1 =o0', 'd1 d1-d2 =o2 =o1', 'd1-d2 d2 =o2', 'd2 d2-d3 =o2', 'd2-d3 d3 =o3 =o2', 'd3 d3-d4 =o4 =o3', 'd3-d4 d4 =o4', 'd4 =o5 =o4', 'd0 =o6 =o5 d4', 'd0 =o7 =o6', 'd0 =o0 =o7']
    c.face('disc', SMOOTH, 'd0 d1 n0', cut=[('disc', SMOOTH, corners) for corners in flat])
    for corners in ('d1 d2 n1 n0', 'd2 d3 n2 n1', 'd3 d4 n2', 'd4 n3 n2', 'd0 n0 n3', 'd0 n3 d4'):
        c.face('disc', SMOOTH, corners, cut=[])
    c.face('disc', MOUTH, 'n0 n1 n2 n3', cut=[('disc', MOUTH, corners) for corners in ('=o7 =o0 =o1', '=o7 =o1 =o2 =o6', '=o6 =o2 =o3 =o5', '=o5 =o3 =o4')])
    # Its cheeks, and the line of its mouth below them
    c.points('Ck 5.4 -19.3, C1 7.55 -19.8, m2 4.95 -15.3, m3 6.45 -16.8, Q4 7.6 -16.6, Q0 0 -11.7, Q2 6.5 -14.0', on='head')
    c.nearly('m3-C1 7.1 -18.5, m2-m3 5.6 -15.95', on='head')
    c.points(f'ta {TEETH[1][0]} -15.2, tb {TEETH[1][1]} -15.2' + f', sb {TEETH[0][1]} -15.2' * fine, on='head')
    for corners in ('L1 e5 A2', 'e5 e6 Ck', 'e6 e4 C1 Ck', 'e4 S1 C1', 'L2 T2 S1 e4', 'e5 Ck m2 A2', 'A2 m2 tb ta', 'A2 ta sb A3' if fine else 'A2 ta A3', 'Ck m3 m2', 'Ck C1 m3'):
        c.face('head', STONE, corners)
    c.edge('A3 sb ta tb m2 m3 C1' if fine else 'A3 ta tb m2 m3 C1')
    # Its jaw, out of which the tusks come
    c.points('gu 4.4 -13.5 23.0, gl 3.2 -12.3 23.3, gd 4.5 -11.0 22.2, gr 5.9 -12.8 21.2', on='face tusk')
    # The dark between its snout and its tusks, in which its teeth hang from its lip
    teeth = 'st'[not fine:]
    for name, (_, _, left, right) in zip('st', TEETH):
        if name in teeth:
            c.points(f'{name}c {left} {-ENDS}, {name}d {right} {-ENDS}', on='=mouth')
            c.points(f'{name}e {left} {-ENDS} 23.2, {name}f {right} {-ENDS} 23.15', free=True)
    dark = [('J0 A3 sc', 'J0 A3-J0 sc', 'A3-J0 A3 sc'), ('J0 sc gl',) * 2, ('sb ta tc sd',) * 2, ('sc sd tc gl',) * 2] if fine else [('J0 A3 ta tc', 'J0 A3-J0 tc', 'A3-J0 A3 ta tc'), ('J0 tc gl',) * 2]
    for corners, *pieces in dark + [('tc td gu gl', 'tc td gu gu-gl', 'tc gu-gl gl'), ('tb m2 gu td',) * 2]:
        c.face('=mouth', MOUTH, corners, cut=[('=mouth', MOUTH, piece) for piece in pieces])
    c.whole('J0 gl', 'm2 gu', 'tb m2', *(('A3 sb', 'sb ta') if fine else ('A3 ta',)))
    for name in teeth:
        a = 'A3' if name == 's' else 'ta'
        for corners in (f'{a} {name}b {name}f {name}e', f'{a} {name}e {name}c', f'{name}b {name}d {name}f', f'{name}e {name}f {name}d {name}c'):
            c.face('tooth', BONE, corners, cut=[('tooth', BONE, corners)])
            c.whole(*zip(corners.split(), corners.split()[1:] + corners.split()[:1]))
    for corners in ('J0 gl Q0', 'm2 gr gu', 'm2 m3 Q2 gr', 'm3 C1 Q4', 'm3 Q4 Q2', 'Q0 gl R1 R0', 'gl gd R1', 'gd gr R2 R1', 'gr Q2 R2', 'Q2 Q4 R3 R2', 'Q4 C1 S1 R3'):
        c.face('head', STONE, corners)
    c.points('gt 6.1 -18.6 25.0', free=True)
    c.tube('tusk', BONE, 'G', TUSK_DRAWN, (1.0, 2.0), 'gu gl gd gr', 'gt', 0.35, (-0.7, 0, 0.7))
    # A horn on each side
    c.points('Ht 9.55 -21.4 19.8', free=True)
    c.tube('horn', HORNS, 'H', HORN_DRAWN, (1.0, 2.0, 3.0), 'Hu Hf Hd Hb', 'Ht', 0.1, VIEWER)
    ring = RING.split()
    c.whole(*zip(ring, ring[1:]))
    return c


def body_cage(top):
    c = Cage(BODY, there, back)
    c.take(top, RING)
    ring = RING.split()
    c.whole(*zip(ring, ring[1:]))
    # Its shoulder, its arm down to the crease of its elbow, and its lower arm
    c.points('W1 6.6 6.1, W2 8.75 9.2, g2 10.75 12.0, h3 10.45 13.0', on='stone robe')
    c.points('F1 8.4 4.1, F2 11.2 7.6, Cr 13.2 11.95, O1 9.2 2.55, O2 12.9 5.45, O3 15.5 10.2, O4 15.0 13.1, O5 13.7 15.65, O6 12.15 16.25, M 13.3 14.0, V3 12.0 13.3, V4 12.5 14.8', on='stone')
    c.place('B1 6.2 11.2 15.0, B2 12.6 14.0 9.6, B3 14.2 16.0 6.6, U1 13.2 19.6 4.25, y2 4.9 9.8 13.6, y3 2.3 9.1 14.2, bm0 0 8.2 10.5, bm1 5.5 9.5 10.3', on='stone')
    for corners in ('R2 R3 F1 W1', 'R3 O1 F1', 'R3 R4 B1 O1', 'W1 F1 F2 W2', 'F1 O1 O2 F2', 'O1 B1 B2 O2', 'W2 F2 Cr g2', 'F2 O2 O3 Cr', 'Cr O3 O4', 'O2 B2 B3 O3', 'g2 Cr M h3', 'M V3 h3',
                    'Cr O4 O5 M', 'M O5 O6 V4', 'M V4 V3', 'O3 B3 U1 O4', 'O4 U1 O5', 'O5 U1 O6', 'R5 R4 y3 bm0', 'y3 y2 bm1 bm0', 'B1 B2 bm1 y2'):
        c.face('stone', STONE, corners)
    c.line('W2 g2')
    c.whole('R4 B1', 'B1 y2', 'y2 y3', 'y3 R4')
    c.edge('g2 Cr O4')
    c.place('bf0 0 9.6 3, bf1 6.5 10.6 3, s2 12.6 13.2 3, s1 12.6 19.6 3, fb 12.2 24.4 3', free=True)
    for corners in ('bm0 bm1 bf1 bf0', 'bm1 B2 s2 bf1', 'B2 B3 s2'):
        c.face('stone', STONE, corners)
    for corners in ('O6 U1 s1 fb', 'U1 B3 s2 s1'):
        c.face('wall', DEEP, corners)
    # Its robe between its arms, down to its fists
    c.points('t0 0 10.7, t1 3.2 10.8, v0 6.75 9.6, v1 6.3 12.8, q1 8.7 10.7', on='robe')
    c.points('h0 6.35 14.1, h1 7.35 13.35, h2 9.0 13.0', on='stone robe')
    for corners in ('R0 R1 t1 t0', 'R1 R2 v0 t1', 'R2 W1 v0', 'W1 W2 q1 v0', 'W2 g2 h3 q1', 'q1 h3 h2', 'q1 h2 h1 v0', 'v0 h1 h0 v1'):
        c.face('robe', DEEP, corners)
    c.whole('h0 h1', 'h1 h2', 'h2 h3', 'h3 V3', 'V3 V4', 'V4 O6', 't0 t1', 't1 v0', 'v0 v1', 'v1 h0', 'O6 fb')
    return c


def lap_cage(rest, fists, fine):
    """The cloth over its lap: it bulges over its belly and ends in a hem between its feet. The sign on it is raised, in the near level with a bevel around each of its triangles."""
    c = Cage(BODY, there, back)
    c.take(rest, 't0 t1 v0 v1 h0')
    c.take(fists, 's1 s2 s3 u0 g0 b0')
    top, middle, low = SIGN
    wide = SIGN_WIDE
    c.points(f'a0 0 {top}, a4 0 {middle}, a3 0 {low}, a1 {wide / 2} {middle}, a2 {wide} {low}', on='robe')
    c.points('n1 4.9 13.6, k0 0 19.45, k1 2.9 19.4, k2 5.35 19.3', on='robe')
    c.place('l0 0 27.45 4.5, l1 2.9 27.1 4.5, l2 5.15 26.4 4.5', on='robe')
    c.place('f0 0 26.2 3, f1 2.9 25.9 3, f2 5.2 25.3 3', free=True)
    for corners in ('t0 t1 a0', 't1 v0 v1', 't1 n1 a1 a0', 't1 v1 n1', 'v1 h0 n1', 'h0 s1 n1', 's1 s2 a1 n1', 's2 s3 a2 a1', 's3 k2 a2', 's3 u0 k2'):
        c.face('robe', DEEP, corners)
    c.face('robe', DEEP, 'a4 a1 a3')
    c.grid('robe', DEEP, 'k0 k1 k2', 'l0 l1 l2')
    c.grid('under', DEEP, 'l0 l1 l2', 'f0 f1 f2')
    for corners in ('a3 a2 k1 k0', 'a2 k2 k1'):
        c.face('robe', DEEP, corners)
    for corners in ('u0 g0 l2 k2', 'g0 b0 f2 l2'):
        c.face('under', DEEP, corners)
    if fine:
        c.points(f'i0 0 {top + 0.45}, i1 {wide / 2 - 0.6} {middle - 0.27}, i4 0 {middle - 0.27}, j1 {wide / 2} {middle + 0.45}, j2 {wide - 0.6} {low - 0.27}, j3 0.6 {low - 0.27}', on='=sign')
        for corners in ('a0 a1 i1 i0', 'a1 a4 i4 i1', 'a1 a2 j2 j1', 'a2 a3 j3 j2', 'a3 a1 j1 j3', 'i0 i1 i4', 'j1 j2 j3'):
            c.face('sign', SIGNED, corners)
    else:
        c.face('robe', SIGNED, 'a0 a1 a4')
        c.face('robe', SIGNED, 'a1 a2 a3')
    return c


# Where the grooves between its fingers and the crests of these lie, from row to row, and the same for its toes
GROOVES = [[(13.6, 6.85), (14.6, 6.42), (15.6, 6.35), (16.6, 6.2), (17.6, 6.2), (18.8, 6.4)], [(13.6, 8.55), (15.5, 8.45), (17, 8.27), (18.8, 8.15)],
           [(13.6, 10.33), (15.5, 10.32), (17, 10.2), (18.8, 10.1)], [(13.6, 12.2), (14.4, 12.33), (15.6, 12.05), (16.8, 12.17), (18.8, 11.85)]]
CRESTS = [[(13.6, 7.6), (15.5, 7.55), (17, 7.3), (18.8, 7.25)], [(13.6, 9.45), (15.5, 9.4), (17, 9.22), (18.8, 9.15)], [(13.6, 11.25), (15.5, 11.2), (17, 11.15), (18.8, 11.05)]]
CLEFTS = [[(19.2, 5.95), (20.4, 5.62), (21.6, 5.62), (22.4, 5.85)], [(19.2, 8.1), (22.4, 7.9)], [(19.2, 10.1), (22.4, 10.2)], [(19.2, 12.15), (20.4, 12.42), (21.6, 12.48), (22.4, 12.2)]]
TOPS = [[(19.2, 7.05), (22.4, 6.75)], [(19.2, 9.1), (22.4, 9.05)], [(19.2, 11.1), (22.4, 11.35)]]


def at_row(line, row):
    return float(np.interp(row, *zip(*line)))


def fist_cage(rest, fine):
    """Its fist on its knee: three fingers and a thumb, and below it a broad foot with three toes. Both are strips from groove to groove, with two sides and a crest, or only a crest."""
    c = Cage(BODY, there, back)
    c.take(rest, 'h0 h1 h2 h3 V3 V4 O6 fb')
    two = (('l', -0.52), ('r', 0.52))
    apart = two if fine else (('m', 0.0),)

    def strips(letter, number, row, grooves, crests, on, apart, round_=0.0, longer=(0, 0, 0)):
        """A row of corners across all fingers or toes, and their names from the inner side outwards. Where these begin and end it is `round_`: so much further down in the grooves."""
        names = []
        for i in range(4):
            c.point(f'{letter}{i}{number}', at_row(grooves[i], row + round_), row + round_, on=on)
            names.append(f'{letter}{i}{number}')
            for side, aside in apart if i < 3 else ():
                c.point(f'{letter}{i}{side}{number}', at_row(crests[i], row) + aside, row + longer[i], on=on)
                names.append(f'{letter}{i}{side}{number}')
        return names
    down = ((13.5, 0.45), (14.5, 0), (15.55, 0), (16.1, 0), (17.1, 0), (18.2, 0), (19.0, -0.4)) if fine else ((13.6, 0.45), (15.6, 0), (17.0, 0), (18.95, -0.4))
    rows = [strips('c', n, row, GROOVES, CRESTS, 'stone', apart, round_, (0, 0.25, 0) if row > 18.5 else (0, 0, 0)) for n, (row, round_) in enumerate(down)]
    c.grid('stone', STONE, *map(' '.join, rows))
    # The back of its hand
    first = rows[0]
    if fine:
        back_of_hand = ('h0 {0} {1} h1', 'h1 {1} {2}', 'h1 {2} {3} h2', 'h2 {3} {4}', 'h2 {4} {5}', 'h2 {5} {6} h3', 'h3 {6} {7}', 'h3 {7} {8} V3', 'V3 {8} {9}')
    else:
        back_of_hand = ('h0 {0} {1} h1', 'h1 {1} {2} h2', 'h2 {2} {3}', 'h2 {3} {4} h3', 'h3 {4} {5} V3', 'V3 {5} {6}')
    for corners in back_of_hand:
        c.face('stone', STONE, corners.format(*first))
    # Its thumb, from its line against the cloth over its crest to the first finger
    last = len(rows) - 1
    c.points('s1 5.75 15.3, s2 5.28 16.5, s3 5.5 17.6, s4 6.2 18.45', on='stone')
    inner = [names[0] for names in rows]
    if fine:
        c.points('t1 6.1 15.35, t2 5.82 16.5, t3 5.9 17.6', on='stone')
        for corners in (f'h0 {inner[1]} {inner[0]}', f'h0 s1 t1 {inner[1]}', f't1 {inner[2]} {inner[1]}', 's1 s2 t2 t1', f't1 {inner[3]} {inner[2]}', f't1 t2 {inner[4]} {inner[3]}', 's2 s3 t3 t2', f't2 t3 {inner[5]} {inner[4]}', 's3 s4 t3', f't3 s4 {inner[6]} {inner[5]}'):
            c.face('stone', STONE, corners)
    else:
        for corners in (f'h0 s1 {inner[1]} {inner[0]}', f's1 s2 {inner[2]} {inner[1]}', f's2 s3 {inner[2]}', f's3 s4 {inner[3]} {inner[2]}'):
            c.face('stone', STONE, corners)
    # Its outer finger beside its arm
    outer = [names[-1] for names in rows]
    if fine:
        for corners in (f'V3 {outer[0]} {outer[1]} V4', f'V4 {outer[1]} {outer[2]}', f'V4 {outer[2]} {outer[3]} O6', f'O6 {outer[3]} {outer[4]}'):
            c.face('stone', STONE, corners)
    else:
        for corners in (f'V3 {outer[0]} {outer[1]} V4', f'V4 {outer[1]} {outer[2]} O6'):
            c.face('stone', STONE, corners)
    # Its foot
    below = [strips('d', n, row, CLEFTS, TOPS, 'foot', two) for n, row in enumerate((19.35, 20.5, 21.5, 22.25) if fine else (19.35, 21.0, 22.2))]
    c.grid('foot', RED, *map(' '.join, below))
    if fine:
        c.grid('under', STONE, ' '.join(rows[-1]), ' '.join(below[0]))
    else:
        for i in range(3):
            a, m, b = rows[-1][2 * i:2 * i + 3]
            for corners in (f'{a} {m} d{i}l0 d{i}0', f'{m} d{i}r0 d{i}l0', f'{m} {b} d{i + 1}0 d{i}r0'):
                c.face('under', STONE, corners)
    ground = []
    for i in range(4):
        y = (28.0, 28.4, 28.4, 27.8)[i]
        ground.append(f'e{i}')
        c.place(f'e{i} {(6.0, 7.9, 10.2, 12.15)[i]} {y} 3', on='foot =floor')
        for side, aside in two if i < 3 else ():
            ground.append(f'e{i}{side}')
            c.place(f'e{i}{side} {(6.75, 9.05, 11.35)[i] + 1.1 * aside} {(29.6, 29.9, 29.5)[i]} 3', on='foot =floor')
    c.grid('foot', RED, ' '.join(below[-1]), ' '.join(ground))
    # What closes it on both sides
    c.place('u0 5.95 26.4 5.6, g0 5.8 26.2 4.4', on='foot')
    c.place('b0 5.95 25.2 3', free=True)
    first_of = [names[0] for names in below] + [ground[0]]
    for corners in (f's4 {first_of[0]} {rows[-1][0]}', f's3 u0 {first_of[0]} s4', f'u0 g0 {first_of[1]} {first_of[0]}'):
        c.face('foot', RED, corners)
    for a, b in zip(first_of[1:], first_of[2:]):
        c.face('foot', RED, f'g0 {a} {b}')
    c.face('foot', RED, f'g0 {first_of[-1]} b0')
    last_of = [names[-1] for names in below] + [ground[-1]]
    for a, b in zip(outer[4 if fine else 2:], outer[5 if fine else 3:]):
        c.face('stone', STONE, f'O6 {a} {b}')
    c.face('under', DEEP, f'O6 {outer[-1]} {last_of[0]} fb')
    for a, b in zip(last_of, last_of[1:]):
        c.face('foot', RED, f'fb {a} {b}')
    return c


def wing_cage(rest, fine):
    """A sheet in two folds. Its front is drawn, its back lies behind it, and an arm from its back carries it."""
    c = Cage(WING, wing_there, wing_back)
    c.take(rest, 'R4 B1 y2 y3')
    c.whole('R4 B1', 'B1 y2', 'y2 y3', 'y3 R4')
    if fine:
        columns = [(7.0, 20.4, 17.9), (9.35, 21.3, 18.6), (10.3, 22.9, 20.0), (11.1, 25.2, 21.4), (11.98, 23.05, 20.0), (12.8, 21.8, 18.6), (13.75, 23.0, 20.0), (14.5, 24.8, 21.2), (15.35, 22.6, 19.8), (15.95, 21.6, 18.6)]
        behind = [0, 1, 3, 5, 7, 9]
    else:
        columns = [(7.0, 20.4, 17.9), (9.35, 21.3, 13), (11.1, 25.0, 13), (12.8, 21.8, 13), (14.5, 24.6, 13), (15.95, 21.6, 13)]
        behind = range(6)
    tips = {finger[0]: finger[2] for finger in FINGERS}
    last = len(columns) - 1
    for i, (x, high, below) in enumerate(columns):
        y = sheet(np.array([x]), np.array([high]))[0]
        c.point(f'a{i}', x, -high, tips.get(x, y + 0.72), free=True)
        c.point(f'b{i}', x, -below, on='wing')
        if fine or i == 0:
            c.point(f'c{i}', x, -12.5, on='wing')
        c.point(f'd{i}', x, -3.0, on='wing')
        if i in behind:
            for row, z in (('A', min(high, 24.0)), ('C', 12.5), ('D', 3.0)) if i else (('A', high), ('B', below), ('C', 12.5), ('D', 3.0)):
                c.point(f'{row}{i}', x, -z, sheet(np.array([x]), np.array([z]))[0] - 0.75, free=True)
    if fine:
        c.grid('wing', RED, *(' '.join(f'{row}{i}' for i in range(10)) for row in 'abcd'))
    else:
        for i in range(1, last):
            c.face('wing', RED, f'a{i} a{i + 1} b{i + 1} b{i}')
            c.face('wing', RED, f'b{i} b{i + 1} d{i + 1} d{i}')
        for corners in ('a0 a1 b1 b0', 'b0 b1 c0', 'c0 b1 d1 d0'):
            c.face('wing', RED, corners)
    for i, k in zip(behind, list(behind)[1:]):
        c.face('wing', RED, f'A{k} A{i} C{i} C{k}')
        c.face('wing', RED, f'C{k} C{i} D{i} D{k}')
        between = [f'a{n}' for n in range(i, k + 1)]
        c.face('edge', RED, (between[0], between[1], f'A{k}', f'A{i}') if len(between) == 2 else (between[0], between[1], f'A{i}'))
        if len(between) == 3:
            c.face('edge', RED, (between[1], between[2], f'A{k}', f'A{i}'))
    for corners in ((f'a{last} b{last} A{last}', f'b{last} c{last} C{last} A{last}', f'c{last} d{last} D{last} C{last}') if fine else (f'a{last} b{last} C{last} A{last}', f'b{last} d{last} D{last} C{last}')):
        c.face('edge', RED, corners)
    for corners in ('b0 c0 C0 B0', 'c0 d0 D0 C0', 'R4 B1 b0 a0', 'B1 y2 B0 b0', 'y2 y3 A0 B0', 'y3 R4 a0 A0'):
        c.face('edge', RED, corners)
    return c


def plinth_cage(fine):
    """Two steps, in the near level with a narrow bevel around each. The upper one ends where the demon begins."""
    c = Cage({'plinth': plinth})
    rows = []
    for row, less, height in (('p', 1.5 + 0.45 * fine, TOP), *((('P', 1.5, TOP - 0.25),) if fine else ()), ('q', 1.5, STEP), *((('w', 0.45, STEP),) if fine else ()), ('o', 0, STEP - 0.45 * fine), ('u', 0, 0)):
        c.points(f'{row}0 0 {FRONT - less} {height}, {row}1 {SIDE - less} {FRONT - less} {height}, {row}2 {SIDE - less} {BACK + less} {height}, {row}3 0 {BACK + less} {height}', free=True)
        rows.append(f'{row}0 {row}1 {row}2 {row}3')
    c.points('b0 0 25.4 3, x1 12.2 24.4 3, s1 12.6 19.6 3, s2 12.6 13.2 3, bf1 6.5 10.6 3, bf0 0 9.6 3', free=True)
    for corners in ('p0 p1 x1 b0', 'p1 p2 s2 s1', 'p1 s1 x1', 'p2 p3 bf0 bf1', 'p2 bf1 s2'):
        c.face('step', PLATE, corners)
    c.grid('step', PLATE, *rows)
    return c


def gap(p):
    """One in the grooves between its fingers and between its toes, and nothing beside them"""
    x, row = np.abs(p[:, 0]), UP * p[:, 1] - OUT * p[:, 2]
    hand, foot = (row > 14.2) & (row < 19.2), (row > 20.2) & (row < 23.6)
    out = np.zeros(len(p))
    for lines, there_ in ((GROOVES[:3], hand), (CLEFTS[1:3], foot)):
        for line in lines:
            out = np.maximum(out, there_ * swell(x - np.interp(row, *zip(*line)), 0.5))
    return out * (p[:, 1] > 23.2)


def is_below(p):
    """Whether a place lies under its fingers"""
    return (UP * p[:, 1] - OUT * p[:, 2] > 18.85) & (p[:, 1] > 25)


def around_horn(p):
    """One in the groove around the root of its horns"""
    h = of_head(np.column_stack([np.abs(p[:, 0]), p[:, 1:]]))
    return ease(0.55, 0.3, rod(h, HORN, 5)) * ease(1.3, 0.4, face(h)) * (h[:, 1] < 19.5) * (h[:, 2] > 25)


def tone(p, normal, light, out, paint, far=False):
    """Its middle tone is that of the drawing. What bulges to the light is paler, its horns most of all, and what turns away is darker."""
    wing = (paint == RED) & (p[:, 1] < 15.5)
    at_head, p = leaning(p, 'head'), leaning(p, 'body')
    worn, sunk = np.maximum(out, 0), np.maximum(-out, 0)
    row = UP * p[:, 1] - OUT * p[:, 2]
    sign = (paint == DEEP) & (np.abs(p[:, 0]) < SIGN_WIDE / 2) & (row > SIGN[1]) & (row < SIGN[2]) & (p[:, 1] > 20)
    down = of_eye(of_head(at_head))[:, 1]
    base = np.select([paint == STONE, paint == HORNS, sign, wing, paint == RED, paint == PLATE, paint == DEEP, paint == BONE, paint == EYE],
                     [0.75, 0.05, 0.62, 0.70 - 0.95 * ridge_of_wing(np.abs(p[:, 0])), 0.05, 0.15, 0.68, 0.0, 0.0 if far else 0.7 * (1 - ease(-0.1, 0.95, down))], 0.0)
    pale, dark = pale_and_dark(normal)
    head_at = of_head(np.column_stack([np.abs(p[:, 0]), at_head[:, 1:]]))
    crown = ease(-0.2, 0.6, head_at[:, 2] - 23.4 - 0.42 * head_at[:, 0]) * ease(5.2, 1.2, np.hypot(head_at[:, 0], (head_at[:, 2] - 26.9) * 1.2)) * (head_at[:, 1] > 15.0)
    # Its snout comes forward into the light, its bridge most of all.
    nose = ease(3.5, 2.5, head_at[:, 0]) * ease(21.2, 22.8, head_at[:, 1]) * ease(13.2, 14.4, head_at[:, 2])
    bridge = ease(1.9, 0.9, head_at[:, 0]) * ease(20.0, 21.4, head_at[:, 1]) * ease(16.6, 18.0, head_at[:, 2]) * ease(23.0, 21.6, head_at[:, 2])
    base = base - np.maximum(0.62 * crown, np.maximum(0.30 * nose, 0.45 * bridge)) * (paint == STONE)
    # Its plinth: the edge between the steps is pale, what stands upright is dark
    upright = np.abs(normal[:, 2]) < 0.5
    base = np.where(paint == PLATE, np.where(upright, 0.75, np.where(p[:, 2] < STEP + 0.1, 0.0, 0.28)), base)
    below = (paint == STONE) & is_below(p)
    pale, dark = np.where(below, 0, pale), np.where(below, 1, dark)
    out = base - np.select([paint == STONE, paint == HORNS], [0.50, 0.25], 0.08) * pale + np.where(paint == STONE, 0.15, 0) * dark - 1.3 * worn + 1.5 * sunk + 0.08 * rough(p, 2.5, 1)
    grooves = np.maximum(gap(p) * ((paint == STONE) | (paint == RED)), around_horn(at_head) * ((paint == STONE) | (paint == HORNS)))
    here = np.column_stack([np.abs(p[:, 0]), p[:, 1:]])
    for at, wide in WORN:
        out = out - 0.45 * (paint == STONE) * swell(length(here - at), wide)
    return out + 0.6 * grooves


def light_on_eye(p, light, far=False):
    """The brow keeps the light from the upper half of the eye, and from its inner end."""
    p = leaning(p, 'head')
    return (1 if far else 0.15 + 0.85 * ease(-0.4, 1.1, of_eye(of_head(p))[:, 1])) * (0.04 + 0.96 * ease(*INNER_END, np.abs(p[:, 0])))


def light_on_stone(p, light):
    horns, p = around_horn(leaning(p, 'head')), leaning(p, 'body')
    light = np.where((p[:, 1] > 23) & (p[:, 2] < 12), np.maximum(light, 0.8), light)  # its hands lie in front of it
    return light * (1 - 0.7 * np.maximum(gap(p), horns)) * np.where(is_below(p), 0.4, 1)


def light_on_bone(p, light):
    """Its tusks and teeth are pale before the dark, and in the shade where they come out of it."""
    h = of_head(leaning(p, 'head'))
    teeth = (np.abs(h[:, 0]) < TEETH[1][1] + 0.05) & (h[:, 2] > ENDS - 0.1) & (h[:, 1] < 23.6)
    return np.where(teeth, 0.42 + 0.36 * ease(15.2, 14.2, h[:, 2]), np.maximum(light, 0.62) * (0.7 + 0.3 * ease(12.4, 14.0, h[:, 2])))


def light_on_red(p, light):
    # Its head and its horns stand before the inner edge of each wing and keep the light from that.
    x, at_wing = np.abs(p[:, 0]), leaning(p, 'wings')
    front = (at_wing[:, 1] < 15.5) & (at_wing[:, 1] > sheet(x, at_wing[:, 2]) - 0.4) & (at_wing[:, 2] > 13)
    return light * (1 - 0.6 * gap(leaning(p, 'body'))) * np.where(front, 0.06 + 0.94 * ease(9.5, 10.4, x), 1)


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    demon = Figure('demon')

    def level(fine):
        top = head_cage(fine).begin().keep(RING)
        if not fine:  # On a small screen its tusks are stouter and longer.
            for number in (1, 2):
                around = top.row(f'Gu{number} Gf{number} Gd{number} Gb{number}')
                top.at[around] += 0.45 * (top.at[around] - top.at[around].mean(axis=0))
            top.at[top.names['gt']] += (0.2, -1.3, 0)
        rest = body_cage(top).begin()
        fists = fist_cage(rest, fine).begin()
        others = [fists, lap_cage(rest, fists, fine).begin(), wing_cage(rest, fine).begin(), plinth_cage(fine).begin()]
        cages = [top.divided(), rest.divided(), *others] if fine else [top, rest, *others]
        for cage in cages:
            of = 'head' if cage.forms is HEAD else 'wings' if cage.forms is WING else 'body'
            cage.there, cage.back = (lambda q, there=cage.there, of=of: upright(there(q), of)), (lambda p, back=cage.back, of=of: back(leaning(p, of)))
        return cages
    far = level(False)
    lit = {EYE: light_on_eye, STONE: light_on_stone, RED: light_on_red, BONE: light_on_bone, HORNS: lambda p, light: np.maximum(light, 0.7) * (1 - 0.6 * around_horn(leaning(p, 'head')))}
    demon.build(level(True), tone, soft=('tooth',), same={SMOOTH: STONE}, lit=lit)
    demon.build(far, lambda *each: tone(*each, far=True), soft=('tooth',), same={SMOOTH: STONE}, lit={**lit, EYE: lambda p, light: light_on_eye(p, light, far=True)})
    size = write(out / 'fortress/demon.glb', demon.grades, demon.views, __file__)
    demon.say(f'{size} bytes')
