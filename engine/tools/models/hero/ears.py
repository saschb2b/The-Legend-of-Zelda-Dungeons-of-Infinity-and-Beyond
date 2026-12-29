"""An ear: a hook round it, a dot below, a Y inside (.claude/skills/characters/references/ears.md). Built flat in a frame of its own, u to the back, v up, n out of it to who looks at it, and then set
on the head: it leans back, and the bowl in its middle pushes it off the head, behind and not in front."""
import math

import numpy as np

from sculpt import ball, both, chain, limb, moved, near, without
from ways import between, vec

AT = (.352, .030, .405)  # where its front edge is grown to the head, at the height of the bowl
STANDS, LEANS, FLARES = 25, 17, 13  # degrees: off the head, back, and outwards at its top, as the head below it does
RIM = ((.030, .004), (.006, .030), (.002, .072), (.022, .112), (.064, .132), (.110, .120), (.138, .078), (.140, .026), (.122, -.022), (.094, -.060), (.074, -.090))  # begins in the bowl, ends in the lobe
FOLD = ((.060, -.058), (.088, -.034), (.103, .008), (.098, .044), (.084, .078), (.070, .100))  # the stem of the Y and its broad upper arm
DEEP = [*RIM[2:9], (.080, -.050), (.050, -.046), (.026, -.040), (.022, -.004), (.004, .034)]  # within this edge the ear is hollow, but for rim and Y
ARM = ((.099, .040), (.080, .060), (.052, .066), (.030, .064))  # the thin lower one


def frame(stands=STANDS, leans=LEANS, flares=FLARES):
    s, l, f = (math.radians(a) for a in (stands, leans, flares))
    back, up = vec(math.sin(s), math.cos(s), 0), vec(math.cos(s) * math.sin(f), -math.sin(s) * math.sin(f), math.cos(f))
    back, up = back * math.cos(l) - up * math.sin(l), up * math.cos(l) + back * math.sin(l)
    return np.stack([back, up, np.cross(back, up)], axis=1)


def line(points, high, thick, count=64):
    """A round ridge along a way on the ear. `high`: how far it stands out of it, `thick`: half as thick as it is, both from its beginning to its end."""
    flat, k = between([vec(u, v, 0) for u, v in points], count), np.linspace(0, 1, count)
    flat[:, 2] = np.interp(k, np.linspace(0, 1, len(high)), high)
    return chain(flat, np.interp(k, np.linspace(0, 1, len(thick)), thick), .010)


def place(u, v, n, fine=0.0):
    """Where a point of the ear lies on the head: something hangs there."""
    return vec(*AT) - vec(.014 * fine, 0, 0) + frame() @ vec(u, v, n)


def away(p, points, count=48):
    """How far places on the ear, seen from its front, are from a way on it."""
    way = between([vec(u, v, 0) for u, v in points], count)[:, :2]
    return np.linalg.norm(p[:, None] - way[None], axis=2).min(axis=1)


def inside(p, edge):
    """Whether places on the ear, seen from its front, lie within an edge."""
    out = np.zeros(len(p), bool)
    for (a, b), (c, d) in zip(edge, edge[1:] + edge[:1]):
        cross = (b > p[:, 1]) != (d > p[:, 1])
        out ^= cross & (p[:, 0] < a + (c - a) * (p[:, 1] - b) / (d - b if d != b else 1))
    return out


def drawn(q, out, sides=(1, -1), size=1.0, fine=0.0):
    """What is drawn on an ear, in the head's own measures (`out`: the way of the surface there): which places are ear, and which of them are hollow: the bowl, the triangle between the arms of the Y
    and the groove below the rim. That is one dark form with a firm edge. Worked out by rays it was three greys without a form."""
    over = np.where(q[:, :1] < 0, -1, 1) * (1, 0, 0) + (0, 1, 1)
    p, faces = (q * over - place(0, 0, 0, fine)) @ frame() / size, (out * over) @ frame()[:, 2]
    is_ear = np.isin(np.where(q[:, 0] < 0, -1, 1), sides) & (np.hypot((p[:, 0] - .068) / .100, (p[:, 1] - .002) / .160) < 1) & (p[:, 2] > -.075) & (p[:, 2] < .06)
    on, hollow = np.flatnonzero(is_ear), np.zeros(len(q), bool)
    flat = p[on, :2]
    rim = away(flat, RIM[2:])  # without its root: that cut the bowl in two and looked like a hole
    front = (faces[on] > -.35) & (p[on, 2] > -.060 + .044 * np.clip((flat[:, 0] - .076) / .024, 0, 1))  # not the head behind it
    hollow[on] = inside(flat, DEEP) & front & (rim > .0125) & ((rim < .021) & (flat[:, 1] > .02) | (away(flat, FOLD) > .0095) & (away(flat, ARM) > .006))  # the rim throws a shade on the ends of the Y
    return is_ear, hollow


def ear(size=1.0, fine=0.0, side=1):
    """`side`: 1 is the figure's left ear, -1 its right one."""
    at = place(0, 0, 0, fine)
    rim = line(RIM, (-.026, -.004, .006, .011, .013, .015, .016, .014, .010, .003, -.004), (.008, .010, .013, .015, .017, .018, .018, .017, .015, .014, .013))
    fold = line(FOLD, (-.002, .004, .010, .009, .003, -.004), (.013, .014, .015, .016, .016, .013))
    arm = line(ARM, (.006, .002, -.004, -.010), (.011, .010, .009, .007))
    plate = ball((.072, .034, -.012), (.070, .098, .016))
    bowl = both(.02, ball((.056, -.004, -.034), (.052, .060, .034)), limb((.040, .010, -.050), (-.010, .010, -.060), .050, .060))  # seen from behind
    lobe = both(.024, ball((.046, -.106, -.002), (.030, .034, .014)), limb((.038, -.090, -.006), (.006, -.070, -.030), .016, .024))  # it hangs, and grows out of the cheek
    whole = both(.022, both(.020, plate, bowl), lobe)
    whole = without(.014, whole, ball((.052, -.004, .000), (.036, .047, .032)), ball((.046, .042, .008), (.030, .024, .018)))  # the bowl, and above the root of the rim the smaller half of it
    whole = both(.008, whole, both(.008, fold, arm))
    whole = both(.010, whole, rim)
    flap = both(.016, limb((.012, -.012, -.010), (-.040, -.006, -.046), .017, .028), limb((.015, -.030, .000), (-.040, -.028, -.046), .017, .028))  # before the canal, a ramp up from the cheek
    whole = both(.012, whole, flap, ball((.056, -.060, .002), (.014, .012, .012)))  # and its smaller neighbour across the notch
    whole = near(moved(whole, at, frame(), size), at + frame() @ vec(.07, 0, 0) * size, .24 * size)
    return whole if side > 0 else lambda p: whole(p * (-1, 1, 1))
