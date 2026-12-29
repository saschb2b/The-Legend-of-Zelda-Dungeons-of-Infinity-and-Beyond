"""Bodies, sculpted: ribs, waist, hips, arms and legs that bend, hands with fingers. Units of the game, places as in person.Body (whose spine and poses they use)."""
import math

import numpy as np

import hands
from person import Body
from sculpt import ball, both, chain, limb, moved, near, side, skin, thicker, within, without, worked
from ways import between, frame, knee_up, reach, smooth, softly, turn, unit, vec

HERS = dict(hips=8.7, neck=14.5, head=7.2, joint=1.30, thigh=(1.26, 0.84), calf=0.88, ankle=0.58, leg=(3.75, 3.50), shoulder=2.35, arm=(3.05, 2.80), upper=(0.62, 0.50), fore=(0.62, 0.41), hand=1.14, deltoid=0.80,
            pelvis=(1.92, 1.34, 1.42), hip=(1.12, 1.24, 1.45), seat=1.00, waist=(1.12, 0.88, 1.25), ribs=(1.62, 1.18, 1.72), bust=0.80, girdle=(0.62, 0.52), slope=(.46, .44, .36, .30), bones=1.0, neck_thick=0.094, foot=(4.3, 1.20))
HIS = dict(HERS, hips=8.5, neck=14.6, head=7.1, joint=1.34, thigh=(1.36, 1.00), calf=1.02, ankle=0.74, leg=(3.65, 3.40), shoulder=2.90, arm=(3.25, 3.05), upper=(0.88, 0.72), fore=(0.90, 0.58), hand=1.38, deltoid=1.08,
           pelvis=(1.86, 1.42, 1.45), hip=(1.06, 1.30, 1.45), seat=0.95, waist=(1.60, 1.20, 1.40), ribs=(2.20, 1.48, 1.90), bust=0.0, girdle=(0.90, 0.80), slope=(.62, .62, .52, .42), bones=1.15, neck_thick=0.134, foot=(4.9, 1.38))


def fist(at, grip, out, turned, size, closed=1.0):
    """A hand around something that goes along `grip`, to the thumb's side, or an empty one that is as far `closed`. `out`: from the wrist to the knuckles. The shape, and where its wrist is."""
    g = unit(grip)
    k = unit(np.asarray(out) - g * np.dot(out, g))
    ways = np.stack([k, np.cross(g, k) * turned, g], axis=1)
    return near(moved(hands.shape(hands.BARE, closed), at, ways, size), at, 2.7 * size), vec(*at) + ways @ vec(-.98, .30, -.02) * size, ways


def girdle(turned, upper, stretched):
    """How far the collarbone goes up and to the front with an arm, in degrees. `upper`: where the upper arm goes, as the chest has it, `stretched`: 1 if the hand is as far away as it can be.
    With people it hardly moves until the arm is 30 degrees out, and then goes with it: 10 to 30 degrees up and 20 back for an arm above the head (McClure 2001, Inman 1944), to the front for a
    hand that reaches out. Small figures need all of that. Nothing in the neutral pose, whose arms are 47 degrees out."""
    out = math.degrees(math.acos(np.clip(-upper[2], -1, 1)))
    ahead, across = -upper[1], max(-turned * upper[0], 0)
    up = 30 * smooth(47, 155, out) if out > 47 else -7 * (1 - out / 47)
    front = (22 * ahead + 8 * across) * (1 + .3 * smooth(.85, 1.0, stretched)) if ahead > 0 else 18 * ahead + 8 * across
    return float(up), float(front - 14 * smooth(70, 150, out) * (1 - max(ahead, 0)))


def apart(a, b):
    """Degrees between directions in rows."""
    return np.degrees(np.arccos(np.clip((a * b).sum(axis=-1), -1, 1)))


ROUND = np.arange(-90, 91, 5)
TOE, HEEL = 3.3, 1.6  # how far a sole goes to the front and to the back
KNEE = 2.0  # no knee is lower


def wringing(turned, upper, hinge, collar):
    """How far each of these upper arms is turned round itself in its shoulder, in degrees: from the neutral pose the shortest way to where it points, and what is left then."""
    rest = unit(vec(turned * 2.2, 1.1, -1.8))
    axis = unit(np.cross(rest, vec(turned * 1.9, -1.7, -1.3)))
    u, h = upper @ collar, hinge @ collar
    v = np.cross(rest, u)
    there = axis + np.cross(v, axis) + np.cross(v, np.cross(v, axis)) / np.maximum(1 + u @ rest, 1e-3)[:, None]
    return np.degrees(np.arctan2((np.cross(there, h) * u).sum(axis=1), (there * h).sum(axis=1)))


def comfort(turned, shoulder, wrist, long, pole, ways, chest, collar):
    """What it costs to have the elbow so many degrees (ROUND) around the line from shoulder to hand from where `pole` has it. With both ends held an elbow can still go round in a circle, and people
    have it where shoulder, wrist and forearm are bent and wrung least, and where it hangs. `ways`: of the hand."""
    ahead = unit(wrist - shoulder)
    far = softly(np.linalg.norm(wrist - shoulder), sum(long))
    x = (long[0] ** 2 - long[1] ** 2 + far ** 2) / (2 * far)
    high = math.sqrt(max(long[0] ** 2 - x * x, 0))
    one = unit(np.asarray(pole, float) - ahead * (np.asarray(pole, float) @ ahead))
    two, round_ = np.cross(ahead, one), np.radians(ROUND)
    out = np.cos(round_)[:, None] * one + np.sin(round_)[:, None] * two
    elbow = ahead * x + out * high
    u, f = elbow / long[0], (ahead * far - elbow) / long[1]
    hinge = np.cross(u, f)
    hinge /= np.maximum(np.linalg.norm(hinge, axis=1, keepdims=True), 1e-6)
    bent = apart(f, ways[:, 0])
    wrung = np.degrees(np.arctan2(-(hinge @ ways[:, 1]), np.cross(f, hinge) @ ways[:, 1])) - 90 * turned  # nothing where the thumb looks to where the elbow bends
    wrung = np.abs((wrung + 180) % 360 - 180)
    at = elbow @ chest  # from the shoulder, as the chest has it
    inside = np.maximum(.5 - turned * at[:, 0], 0) * (np.abs(at[:, 1]) < 1.6)
    at_shoulder = (np.maximum(np.abs(wringing(turned, u, hinge, collar)) - 65, 0) / 40) ** 2
    return at_shoulder + (np.maximum(bent - 25, 0) / 60) ** 2 + .6 * (np.maximum(wrung - 45, 0) / 60) ** 2 + 1.2 * (1 - np.cos(round_)) + .45 * (out @ chest[:, 2]) + .5 * inside


def best(costs):
    """The cheapest place, also between two of ROUND."""
    i = int(np.clip(costs.argmin(), 1, len(costs) - 2))
    a, b, c = costs[i - 1:i + 2]
    return float(ROUND[i] + 5 * np.clip((a - c) / max(2 * (a - 2 * b + c), 1e-6), -.5, .5))


def relaxed(turned, upper, fore, drag=(0, 0, 0)):
    """How a hand hangs from its forearm if nobody holds it: straight on, a little closed, its thumb where the elbow bends. `drag`: where it is still pulled to, because it comes last."""
    hinge = unit(np.cross(upper, fore))
    back = -turned * hinge
    drag = np.asarray(drag, float)
    drag = drag - fore * (drag @ fore)
    k = unit(fore - back * .28 + drag * min(1, .45 / max(np.linalg.norm(drag), 1e-6)))
    thumb = unit(np.cross(hinge, fore))
    thumb = unit(thumb - k * (thumb @ k))
    return np.stack([k, np.cross(thumb, k) * turned, thumb], axis=1)


def nearer(ways, to, part, most=None):
    """Directions turned towards others: by a part of the way, and until they are no more than `most` degrees apart."""
    by = ways @ to.T
    v = np.array((by[2, 1] - by[1, 2], by[0, 2] - by[2, 0], by[1, 0] - by[0, 1]))
    angle = math.degrees(math.atan2(np.linalg.norm(v), np.trace(by) - 1))
    if angle < 1e-3 or np.linalg.norm(v) < 1e-6:
        return ways
    left = angle * (1 - part)
    if most:
        left = left if left < .75 * most else most - .25 * most * math.exp(-(left - .75 * most) / (.25 * most))
    return turn(v, left) @ to


class Person(Body):
    def __init__(self, pose, build=HERS):
        self.b = b = dict(build)
        super().__init__(b['hips'], b['neck'], pose['hips'], pose['below'], pose['above'], pose['head'], pose.get('neck', (0, -.50, .30)), drawn=(14.0, 21.2), wide=1.0)
        self.pose = pose
        low = self.ways(14.0)
        self.legs, self.arms = {}, {}
        for turned, foot, toes, pole in zip((1, -1), pose['feet'], pose['toes'], pose['knees']):
            hip = self.places[0] + low @ vec(turned * b['joint'], .10, -.35)
            way = unit(toes)
            up = unit(vec(0, 0, 1) - way * way[2]) if abs(way[2]) < .95 else vec(0, -1, 0)
            foot = vec(*foot) + vec(0, 0, max(0, -.05 - foot[2] - min(way[2] * TOE, -way[2] * HEEL)))  # Neither end of a boot goes into the floor
            ankle = vec(*foot) + up * 1.55 + way * -.05
            knee, ankle = reach(hip, ankle, *b['leg'], pole)
            if knee[2] < KNEE:
                knee = knee_up(hip, knee, ankle, KNEE)
                pole = knee - (hip + ankle) / 2
            self.legs[turned] = dict(hip=hip, knee=knee, ankle=ankle, way=way, up=up, foot=ankle - up * 1.55 + way * .05, pole=unit(pole))
        closed = hands.holds(pose)
        for turned, name in ((-1, 'right'), (1, 'left')):
            at, grip, out, pole = pose[name]
            shoulder, root, chest = self.wear(vec(turned * b['shoulder'], .10, 19.75)), self.wear(vec(turned * .42, -.70, 20.2)), self.ways(19.75)
            big = b.get('hand_' + name, b['hand'])
            hand, wrist, ways = fist(at, grip, out, turned, big)
            # The collarbone goes with the arm: as `collar` says (moves.py lets it lead), or as this pose needs it, and `shrug` more than that, both up and to the front
            up, front = pose.get('collar', {}).get(turned) or girdle(turned, chest.T @ unit(reach(shoulder, wrist, *b['arm'], pole, True)[0] - shoulder), np.linalg.norm(wrist - shoulder) / sum(b['arm']))
            more = pose.get('shrug', {}).get(turned, (0, 0))
            carried = chest @ turn((0, 0, 1), -turned * (front + more[1])) @ turn((0, 1, 0), -turned * (up + more[0]))
            shoulder = root + carried @ chest.T @ (shoulder - root)
            costs = comfort(turned, shoulder, wrist, b['arm'], pole, ways, chest, carried)
            swivel = pose.get('swivel', {}).get(turned)  # moves.py finds a smooth way through all moments
            swivel = best(costs) if swivel is None else swivel
            elbow, far = reach(shoulder, wrist, *b['arm'], turn(wrist - shoulder, swivel) @ unit(pole), True)
            # An empty hand is the last link of a chain, and no wrist bends further than a wrist can. Only a blade has its own way, whatever the hand thinks of it.
            is_held = name == 'right' and pose.get('knife') == 'hand'
            loose = 0 if is_held else pose.get('loose', {}).get(name, 0)
            u, f = unit(elbow - shoulder), unit(far - elbow)
            hangs = nearer(ways, relaxed(turned, u, f, np.asarray(pose.get('drag', {}).get(turned, (0, 0, 0)), float) * loose), loose, None if is_held else 95)
            at = far - hangs @ vec(-.98, .30, -.02) * big
            hand, wrist, ways = fist(at, hangs[:, 2], hangs[:, 0], turned, big, closed[turned])
            self.arms[turned] = dict(root=root, collar=carried, goes=(up, front), costs=costs, swivel=swivel, fore=f, shoulder=shoulder, elbow=elbow, wrist=wrist, hand=hand, at=vec(*at), ways=ways, grip=ways[:, 2], closed=closed[turned], big=big)

    # The parts

    def lump(self, p, radii):
        return ball(self.wear(vec(*p)), radii, self.ways(p[2]))

    def pairs(self, p, radii):
        return [self.lump((s * p[0], p[1], p[2]), radii) for s in (1, -1)]

    def on_head(self, x, y, z):
        """A place given as the head has it: 1 high, chin at 0."""
        return self.head_at + self.head_ways @ (vec(x, y, z) * self.b['head'])

    def trunk(self):
        """Ribs, waist and hips, the bust, the collarbones and the muscle that slopes from the neck to the shoulders: one form."""
        b, t = self.b, lambda x, y, z: self.wear(vec(x, y, z))
        sh, two = b['shoulder'], (1, -1)
        low = both(0.7, self.lump((0, .12, 14.45), b['pelvis']), *self.pairs((b['joint'], .16, 13.3), b['hip']), *self.pairs((.86, .86, 13.7), (b['seat'],) * 3))
        r = vec(*b['ribs'])
        high = both(0.9, self.lump((0, .02, 16.2), b['waist']), both(0.7, self.lump((0, .20, 18.5), r), self.lump((0, .06, 17.25), r * (.84, .88, .62)), self.lump((0, .30, 19.55), r * (.95, .98, .54))))
        girdle = [limb(t(0, .20, 20.10), t(s * sh * .84, .14, 20.02), *b['girdle']) for s in two]
        out = both(0.8, low, high, *girdle)
        # From the side of the neck down to the end of the shoulder, hollow in the middle
        slope = [chain(between([self.on_head(s * .055, .150, .20), t(s * .50, .66, 21.25), t(s * sh * .56, .28, 20.70), t(s * sh * .90, .14, 20.36)], 7), np.interp(np.linspace(0, 1, 7), (0, .35, .7, 1), b['slope']), .02) for s in two]
        out = both(0.55, out, *slope)
        out = both(0.6, out, *[limb(t(s * .95, 1.16, 18.6), t(s * 1.0, 1.12, 19.7), .42, .36) for s in two])  # shoulder blades
        out = without(0.45, out, limb(t(0, 1.86, 19.6), t(0, 1.28, 15.6), .14, .20))  # the furrow of the spine
        if b['bust']:
            c = b['bust']
            for s in two:  # full below, and running out to the shoulder above
                out = both(0.34, out, both(0.40, ball(t(s * .84, -.98, 18.25), (c * 1.02, c * .92, c * .98), self.ways(18.25) @ turn((0, 0, 1), s * 14)), limb(t(s * 1.18, -.62, 19.75), t(s * .92, -.98, 18.65), c * .42, c * .74)))
            out = without(0.30, out, limb(t(0, -1.72, 18.9), t(0, -1.62, 17.9), .14, .10))
            out = without(0.40, out, limb(t(0, -1.22, 17.1), t(0, -1.42, 15.3), .10, .06))  # the line down her belly
        else:
            out = both(0.40, out, *[ball(t(s * 1.02, -.92, 18.95), (1.12, .66, .86), self.ways(18.95) @ turn((0, 0, 1), s * 12)) for s in two])
            out = without(0.32, out, limb(t(0, -1.80, 19.8), t(0, -1.74, 18.0), .12, .12))
            out = without(0.40, out, limb(t(0, -1.52, 17.3), t(0, -1.62, 15.4), .10, .06))
        out = both(0.16, out, *[self.collarbone(s) for s in two])
        out = without(0.30, out, *[ball(t(s * sh * .44, -.30, 21.02), vec(.44, .26, .24) * (.8 + .2 * sh / 2.35)) for s in two])  # the hollows above them
        return without(0.14, out, ball(t(0, -.94, 21.02), (.15, .17, .20)))  # the pit of the throat

    def collarbone(self, s):
        sh = self.b['shoulder']
        t = lambda x, y, z: self.wear(vec(x, y, z))
        line = between([t(s * .20, -.74, 20.66), t(s * sh * .36, -.92, 20.60), t(s * sh * .64, -.64, 20.68), t(s * sh * .90, -.14, 20.62)], 9)
        return chain(line, np.interp(np.linspace(0, 1, 9), (0, .2, .6, 1), np.array((.20, .15, .13, .19)) * self.b['bones']), .02)

    def neck_shape(self):
        """Slim. It starts far back, between the shoulder blades, and leans forward to the skull: low in front, high behind. Two muscles run from behind the ears to the pit of the throat."""
        thick, t, h = self.b['neck_thick'] * self.b['head'], (lambda x, y, z: self.wear(vec(x, y, z))), self.on_head
        two = (1, -1)
        pillar = both(0.40, limb(h(0, .020, .20), t(0, -.20, 20.75), thick * .90, thick * .96), limb(h(0, .118, .34), t(0, .84, 20.45), thick * .96, thick * 1.06), *[limb(h(s * .108, .090, .28), t(s * .16, .46, 20.8), thick * .60, thick * .62) for s in two])
        throat = limb(h(0, -.055, .120), t(0, -.50, 20.80), thick * .42, thick * .34)
        cords = [both(0.16, chain(between([h(s * .190, .125, .30), h(s * .114, .052, .08), t(s * .30, -.36, 21.1), t(s * .15, -.68, 20.66)], 11), np.interp(np.linspace(0, 1, 11), (0, .5, 1), (.36, .27, .17)) * thick, .02),
                      limb(h(s * .118, .078, .07), t(s * self.b['shoulder'] * .27, -.58, 20.70), thick * .21, thick * .12)) for s in two]
        return both(0.22, both(0.25, pillar, throat), *cords)

    def bare(self):
        """Trunk and neck as one."""
        return both(0.42, self.trunk(), self.neck_shape())

    def neck_in_head(self):
        """The same neck as the head has it, for `Head(neck_form=...)`: so both run into each other."""
        shape, size = self.bare(), self.b['head']  # its rim goes in below the skin of the chest: two skins in one place are one skin with dirt on it
        return lambda p: shape(self.head_at + (p * size) @ self.head_ways.T) / size + .018 * smooth(-.045, -.10, p[:, 2])

    def arm(self, turned):
        """The upper arm with its shoulder, and the lower one with its hand."""
        b, a = self.b, self.arms[turned]
        s, e, w = a['shoulder'], a['elbow'], a['wrist']
        u, f = b['upper'], b['fore']
        out = unit(e - s)
        bend = unit((s + w) / 2 - e + 1e-6)
        ways = frame(out, bend)
        fore = frame(unit(w - e), a['ways'][:, 1])
        chest = self.ways(19.75)
        beside = unit(chest @ vec(turned, 0, 0) - out * (chest @ vec(turned, 0, 0) @ out) + chest @ vec(turned * .05, 0, .02))
        cap = b['deltoid']
        shoulder = both(0.30, ball(s + beside * cap * .16 + chest @ vec(0, 0, 1) * cap * .10, (cap,) * 3), limb(s + beside * cap * .30 + out * cap * .3, s + (e - s) * .54 + beside * u[0] * .22, cap * .80, u[0] * .42))
        upper = both(0.40, shoulder, limb(s, e, u[0] * .98, u[1]), ball(s + (e - s) * .56 + bend * u[0] * .30, (u[0] * .78, u[0] * .80, u[0] * 1.35), ways), ball(s + (e - s) * .50 - bend * u[0] * .30, (u[0] * .72, u[0] * .72, u[0] * 1.30), ways))
        # The folds that close the armpit in front and behind
        t = lambda x, y, z: self.wear(vec(x, y, z))
        front = limb(t(turned * 1.10, -.78, 19.35), s + out * cap * .55 - chest @ vec(0, cap * .34, 0), .46, .30)
        back = limb(t(turned * 1.25, .52, 18.2), s + out * cap * .60 + chest @ vec(0, cap * .36, 0), .46, .30)
        upper = both(0.45, upper, front, back)
        lower = both(0.45, limb(e, w, f[0] * .92, f[1]), ball(e + (w - e) * .30, (f[0] * 1.10, f[0] * .98, f[0] * 1.75), fore))
        middle = (e + w) / 2
        return near(upper, (s + e) / 2, np.linalg.norm(e - s) / 2 + cap * 2.2), both(0.30, near(lower, middle, np.linalg.norm(w - e) / 2 + f[0] * 1.6), a['hand'])

    def on_arm(self, turned, t, lower=True):
        """A place on the axis of an arm and the way it runs there. `t`: 0 at the near end, 1 at the far one."""
        a = self.arms[turned]
        p, q = (a['elbow'], a['wrist']) if lower else (a['shoulder'], a['elbow'])
        return p + (q - p) * t, unit(q - p)

    def on_leg(self, turned, t, lower=True):
        l = self.legs[turned]
        p, q = (l['knee'], l['ankle']) if lower else (l['hip'], l['knee'])
        return p + (q - p) * t, unit(q - p)

    def leg(self, turned):
        b, l = self.b, self.legs[turned]
        h, k, a = l['hip'], l['knee'], l['ankle']
        ahead = unit(l['pole'] - unit(k - h) * (l['pole'] @ unit(k - h)))
        shin = frame(unit(a - k), ahead)
        thigh = frame(unit(k - h), ahead)
        t = b['thigh']
        return both(0.6, limb(h, k, t[0], t[1] * .94), ball(h + (k - h) * .36 + ahead * .20, (t[0] * .98, t[0] * 1.0, t[0] * 1.45), thigh), ball(k + ahead * .10, (t[1] * .98,) * 3),
                    limb(k, a, b['calf'] * .92, b['ankle']), ball(k + (a - k) * .34 - ahead * .30, (b['calf'] * 1.05, b['calf'] * 1.02, b['calf'] * 1.75), shin))

    def boot(self, turned, high=0.62, wide=1.0):
        """The shape of a heavy boot up to `high` of the shin, and its sole."""
        b, l = self.b, self.legs[turned]
        long, half = b['foot']
        half *= wide
        way, up = l['way'], l['up']
        beside = np.cross(way, up)
        ways = np.stack([beside, way, up], axis=1)
        there = lambda x, y, z: l['foot'] + ways @ vec(x, y, z)
        top = l['ankle'] + (l['knee'] - l['ankle']) * high
        r = b['ankle']
        foot = both(0.9, ball(there(0, -.10, 1.05), (half * .84, long * .27, 1.02), ways), ball(there(0, long * .30, .98), (half * .90, long * .30, .86), ways), ball(there(0, long * .46, .80), (half * 1.10, long * .26, .74), ways))
        shaft = both(0.7, limb(l['ankle'] + up * -.3, l['ankle'] + (top - l['ankle']) * .35, r + .42, r + .36), limb(l['ankle'], top, r + .34, b['calf'] + .40))
        shape = within(0.10, both(0.6, foot, shaft), side(there(0, 0, .42), -up), side(top, top - l['ankle']))
        sole = within(0.10, thicker(foot, .14), side(there(0, 0, .02), -up), side(there(0, 0, .56), up))
        arch = ball(there(0, long * .13, -.05), (half * 2, long * .10, .22), ways)
        return shape, without(0.08, sole, arch), top


def band(shape, more, at, way, high, k=0.07):
    """A ring around something, `high` along `way` and standing out by `more`."""
    at, way = vec(*at), unit(way)
    return within(k, thicker(shape, more), side(at + way * high / 2, way), side(at - way * high / 2, -way))


def beyond(shape, at, way, k=0.07):
    """What of it lies further along `way` than `at`."""
    return within(k, shape, side(at, -vec(*way)))


def wedge(q, half, low, high):
    """An open collar: a V in front of the chest, as wide as `half` for each unit of its height. `q`: places as the chest has them."""
    x, y, z = q.T
    return np.maximum(np.maximum((np.abs(x) - (z - low) * half) / math.sqrt(1 + half * half), z - high), y - .3)


def bounds(points, more):
    points = np.asarray(points)
    return points.min(axis=0) - more, points.max(axis=0) + more


def put(cut, part, shape, points, more, matter, each=0.15):
    """Sculpts something around these places into a figure: as soon as `settle` is called."""
    cut.begin(part)
    cut.later.append((cut.part, lambda: [piece(shape, points, more, each, matter)]))


def head_on(cut, w, face, hair=(), marks=(), low=-.10, each=.014, look=None, keep=None):
    """A head with its hair on a body. `keep(places)` says how far places lie outside of what may be seen."""
    size, ways = w.b['head'], w.head_ways
    jobs = [('head', lambda: face.pieces(each, look, low)), ('marks', lambda: list(marks))] + [(part, job) for part, job in hair]

    def set_on(job, trimmed):
        def done():
            out = []
            for places, triangles, normals, names in job():
                places = w.head_at + (places * size) @ ways.T
                if trimmed and keep is not None:
                    there = keep(places)[triangles].min(axis=1) < 0
                    triangles, names = triangles[there], names[there]
                out.append((places, triangles, normals @ ways.T, names))
            return out
        return done
    for part, job in jobs:
        cut.begin(part)
        cut.later.append((cut.part, set_on(job, part != 'marks')))


ONLY = ()  # what the parts begin with that are to be made; nothing: all (part_show.py)


def settle(cut):
    """Makes all that `put` has collected."""
    if ONLY:
        names = {i: name for name, i in cut.parts.items()}
        cut.later = [job for job in cut.later if names[job[0]].startswith(ONLY)]
    for (part, _), pieces in zip(cut.later, worked([job for _, job in cut.later])):
        cut.part = part
        for piece_ in pieces:
            cut.mesh(*piece_)
    cut.later = []


def piece(shape, points, more, each, matter):
    """The surface of a shape around some places of it: places, triangles, normals, matters. `matter` is a name, or a function that gives one for each place and the way it faces."""
    low, high = bounds(points, more)
    places, triangles, normals = skin(shape, low, high, each)
    return places, triangles, normals, matter(places[triangles].mean(axis=1), normals[triangles[:, 0]]) if callable(matter) else np.full(len(triangles), matter)
