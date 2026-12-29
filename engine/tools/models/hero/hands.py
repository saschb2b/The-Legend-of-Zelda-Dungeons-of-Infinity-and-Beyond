"""Hands that open and close. Built open, hanging as an empty hand hangs, because a closed one cannot be opened by bones: its fingers are one skin with the palm (skeleton.md).

A hand is given as it is held: x from the wrist to the knuckles, y out of its back, z to the side of the thumb; what it holds goes through 0, 0, 0 along z. `closed`: 0 flat, LOOSE as it hangs, 1 a fist,
below 0 spread. Two joints for all fingers and one for the thumb: at the size of the game nobody counts more."""
import math

import numpy as np

from sculpt import ball, both, chain, limb
from ways import turn, vec

LOOSE = .35
BENT = ((-.3, -14, -8, -24), (0, 2, 6, -13), (LOOSE, 24, 34, 0), (1, 76, 92, 38))  # closed, and how many degrees both joints of the fingers and that of the thumb are bent then
# Of each finger: how far to the thumb's side, how thick, how long, how far it stands off to that side (degrees), and how much more than the others it is bent: a hand at rest closes from the little finger on
BARE = dict(knuckle=(.56, .42), long=(.80, .74), palm=.27,
            fingers=((.63, .235, .96, 7, -7), (.22, .24, 1.06, 1.5, 0), (-.20, .235, 1.0, -3, 5), (-.58, .21, .84, -9, 11)),
            thumb=((-.55, .20, .44), (-.20, .0, .90), (.26, -.20, 1.12), (.62, -.34, 1.12)), thick=(.33, .30, .26, .205), root=(-.42, .10, .60), to=(.56, -.78, .60))
GLOVE = dict(knuckle=(.50, .46), long=(.74, .64), palm=.40,
             fingers=((.60, .335, 1.0, 5, -5), (-.02, .345, 1.06, 0, 0), (-.62, .32, .94, -6, 7)),
             thumb=((-.58, .14, .50), (-.26, -.10, .96), (.20, -.34, 1.18), (.54, -.48, 1.16)), thick=(.41, .38, .345, .28), root=(-.46, .08, .60), to=(.46, -.98, .56))
KINDS = {-1: GLOVE, 1: BARE}


def bent(closed):
    rows = np.array(BENT, float)
    return [float(np.interp(closed, rows[:, 0], rows[:, i])) for i in (1, 2, 3)]


def curl(degrees):
    """From the knuckles towards the palm."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return np.array(((c, s, 0), (-s, c, 0), (0, 0, 1)))


def thumb_turn(kind, degrees):
    root = vec(*kind['root'])
    return turn(np.cross(vec(*kind['thumb'][-1]) - root, vec(*kind['to']) - root), degrees)


def finger(kind, i, closed):
    """The line of a finger: out of the palm, knuckle, middle joint, tip."""
    high, thick, long, off, more = kind['fingers'][i]
    one, two, _ = bent(closed)
    x, y = kind['knuckle']
    aside = vec(math.cos(math.radians(off)), 0, math.sin(math.radians(off)))
    root = vec(x + .10 * (long - 1), y, high)
    first, second = curl(one + more), curl(one + two + 1.5 * more)
    middle = root + first @ aside * kind['long'][0] * long
    return [root - vec(.30, .03, 0), root, middle, middle + second @ aside * kind['long'][1] * long]


def thumb(kind, closed):
    ways, root = thumb_turn(kind, bent(closed)[2]), vec(*kind['root'])
    first, *others = (vec(*p) for p in kind['thumb'])
    return [first, *[root + ways @ (p - root) for p in others]]


def joints(kind, closed):
    """Place and directions of the bones, as the hand has them: fingers, their ends, thumb."""
    one, two, three = bent(closed)
    root = vec(*kind['knuckle'], 0)
    return [(root, curl(one)), (root + curl(one) @ vec(kind['long'][0], 0, 0), curl(one + two)), (vec(*kind['root']), thumb_turn(kind, three))]


def shape(kind, closed):
    """Bones of the palm that spread from the wrist to the knuckles, two balls of flesh, and the fingers."""
    x, y = kind['knuckle']
    wide = kind['palm']
    palm = both(.12, *[limb(vec(-.80, .28, high * .52), vec(x - .10, y - .02, high), wide * 1.05, thick * 1.06) for high, thick, *_ in kind['fingers']],
                ball((-.42, .10, .46), (.50, wide * 1.25, .36)), ball((-.40, .12, -.46), (.52, wide * 1.15, .34)))
    lines = [chain(finger(kind, i, closed), (f[1] * 1.02, f[1] * 1.05, f[1], f[1] * .82), .06) for i, f in enumerate(kind['fingers'])]
    return both(.04, both(.12, palm, chain(thumb(kind, closed), kind['thick'], .06)), both(.02, *lines))


def holds(p):
    """How far each hand of a pose is closed, if the pose does not say so (`fingers`): around the knife, on its grip and on its sheath, and as much as it hangs where it is `loose`."""
    out = {}
    for name, s in (('right', -1), ('left', 1)):
        hangs = p.get('loose', {}).get(name, 0)
        if name == 'right' and p.get('knife') == 'hand':
            out[s] = 1.0
        elif isinstance(p[name], str):
            out[s] = {'grip': .86, 'sheath': .95}.get(p[name], .7)
        else:
            out[s] = .75 + (LOOSE - .75) * hangs
    out.update(p.get('fingers', {}))
    return out


def shares(kind, q, closed=LOOSE):
    """Of places on a hand (as the hand has them, open as it was built) how much goes with the fingers, their ends and the thumb."""
    def along(line):
        """How far on it, and how far from it."""
        best, at, gone = np.full(len(q), 99.0), np.zeros(len(q)), 0.0
        for a, b in zip(line[:-1], line[1:]):
            long = np.linalg.norm(b - a)
            t = np.clip((q - a) @ (b - a) / long ** 2, 0, 1)
            far = np.linalg.norm(q - a - t[:, None] * (b - a), axis=1)
            at = np.where(far < best, gone + t * long, at)
            best, gone = np.minimum(best, far), gone + long
        return at, best
    soft = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
    near, first, second = np.full(len(q), 99.0), np.zeros(len(q)), np.zeros(len(q))
    for i, f in enumerate(kind['fingers']):
        at, far = along(finger(kind, i, closed))
        root = np.linalg.norm(vec(.30, .03, 0))
        middle = root + kind['long'][0] * f[2]
        one, two = soft(root - .20, root + .26, at), soft(middle - .20, middle + .20, at)
        first, second = np.where(far < near, one, first), np.where(far < near, two, second)
        near = np.minimum(near, far)
    at, far = along(thumb(kind, closed))
    long = np.linalg.norm(vec(*kind['thumb'][1]) - vec(*kind['thumb'][0]))
    of_thumb = soft(.10, long * .95, at) * soft(.06, -.06, far - near)
    return (first - second) * (1 - of_thumb), second * (1 - of_thumb), of_thumb
