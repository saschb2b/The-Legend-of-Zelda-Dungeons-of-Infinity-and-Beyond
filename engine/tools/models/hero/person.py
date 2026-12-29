"""Grown people of flat planes: head, hands, boots, limbs, and a spine that carries what they wear."""
import numpy as np

from ways import angles, frame, reach, smooth, unit, vec

# Half a head, its chin at 0 and its top at 1. He looks to -y. What lies at x = 0 is the middle. Large above, small below, and yet a grown one.
HEAD = {
    'top': (0, .04, 1.0), 'hair': (0, -.35, .88), 'brow': (0, -.470, .545), 'root': (0, -.435, .47), 'bridge': (0, -.490, .39), 'tip': (0, -.560, .305),
    'under': (0, -.470, .265), 'lip': (0, -.478, .212), 'mouth': (0, -.450, .180), 'lower': (0, -.462, .148), 'dent': (0, -.430, .105), 'chin': (0, -.452, .045),
    'below': (0, -.36, .0), 'throat': (0, -.06, .06),
    'hair1': (.30, -.28, .88), 'brow1': (.20, -.478, .545), 'brow2': (.415, -.33, .565), 'temple': (.49, -.08, .62), 'top1': (.36, .02, .94),
    'eye1': (.080, -.428, .405), 'eye2': (.395, -.318, .43), 'bag': (.10, -.448, .32), 'bone': (.43, -.285, .33), 'wing': (.078, -.472, .285),
    'cheek': (.24, -.405, .205), 'corner': (.125, -.432, .178), 'jaw': (.37, -.03, .20), 'jaw1': (.25, -.27, .07), 'chin1': (.10, -.425, .035),
    'ear': (.485, .05, .42), 'back': (0, .40, .90), 'back1': (.31, .32, .88), 'far': (0, .50, .60), 'far1': (.40, .34, .58), 'nape': (0, .30, .16),
    'nape1': (.24, .22, .15)}
PLANES = [
    ('hair', 'hair1', 'brow1', 'brow', 'skin'), ('hair1', 'temple', 'brow2', 'brow1', 'skin'), ('top', 'top1', 'hair1', 'hair', 'skin'), ('top1', 'temple', 'hair1', 'skin'),
    ('brow', 'brow1', 'eye1', 'root', 'shade'), ('brow1', 'brow2', 'eye2', 'eye1', 'shade'), ('eye1', 'eye2', 'bone', 'bag', 'skin'), ('root', 'eye1', 'bag', 'bridge', 'skin'),
    ('bridge', 'bag', 'wing', 'tip', 'skin'), ('tip', 'wing', 'under', 'shade'), ('bag', 'bone', 'cheek', 'wing', 'skin'), ('under', 'wing', 'cheek', 'corner', 'lip', 'skin'),
    ('lip', 'corner', 'mouth', 'mouth'), ('mouth', 'corner', 'lower', 'lip'), ('lower', 'corner', 'chin1', 'dent', 'skin'), ('dent', 'chin1', 'chin', 'skin'),
    ('cheek', 'bone', 'jaw', 'jaw1', 'skin'), ('cheek', 'jaw1', 'chin1', 'corner', 'skin'), ('chin', 'chin1', 'below', 'shade'), ('below', 'chin1', 'jaw1', 'throat', 'shade'),
    ('throat', 'jaw1', 'jaw', 'shade'), ('brow2', 'temple', 'ear', 'bone', 'eye2', 'skin'), ('bone', 'ear', 'jaw', 'skin'), ('top1', 'back1', 'far1', 'ear', 'temple', 'skin'),
    ('top', 'back', 'back1', 'top1', 'skin'), ('back', 'far', 'far1', 'back1', 'skin'), ('far', 'nape', 'nape1', 'far1', 'skin'), ('ear', 'far1', 'nape1', 'jaw', 'skin'),
    ('throat', 'jaw', 'nape1', 'nape', 'shade')]


class Head:
    """`size`: its width, depth and height for the values above. `change`: other places for some of them; ('eye2', -1) means his right one only."""

    def __init__(self, cut, at, ways, size, change=None):
        self.cut, self.at, self.ways, self.size = cut, np.asarray(at, dtype=np.float64), ways, np.asarray(size, dtype=np.float64)
        self.points = {}
        for name, place in HEAD.items():
            for side in (1, -1):
                self.points[name, side] = vec(*place) * (side, 1, 1)
        for name, place in (change or {}).items():
            for side in (1, -1) if isinstance(name, str) else (name[1],):
                key = (name if isinstance(name, str) else name[0], side)
                self.points[key] = vec(*place) * ((side, 1, 1) if isinstance(name, str) else (1, 1, 1))

    def on(self, p):
        """Places given in parts of the head."""
        return (np.asarray(p, dtype=np.float64) * self.size) @ self.ways.T + self.at

    def draw(self, eye=.115, iris='iris', lids=(.2, .2), looks=0.0, slant=.06, brows='hair', angry=.05, thick=.07, raised=(0, 0), soot=None, ear=True):
        """`eye`: how high it is when it is open. `lids`: how much of his left and right one the lid hides. `slant`: how much higher its outer end is. `angry`:
        how much the brows fall to the nose, `raised`: how much one of them goes up. `soot`: what lies around the eyes."""
        cut, p = self.cut, self.points
        cut.begin('head')
        for *names, matter in PLANES:
            for side in (1, -1):
                cut.plane(self.on([p[name, side] for name in names]), soot if soot and names[0] in ('brow', 'brow1') and matter == 'shade' else matter)
        for side in (1, -1):
            inner, outer = p['eye1', side], p['eye2', side]
            along, out = outer - inner, vec(side * .26, -.96, 0)
            at = lambda u, v, lift: inner + along * u + vec(0, 0, v * eye + slant * (u - .5)) + out * lift
            many = lambda points, lift: self.on([at(u, v, lift) for u, v in points])
            if soot:
                cut.plane(many([(-.16, .35), (-.16, -.30), (.25, -.95), (.80, -.85), (1.22, -.10), (1.20, .55), (1, .2), (0, .0)], .006), soot)
            open_to = 1 - lids[0 if side > 0 else 1]
            top = lambda u: open_to * np.interp(u, (0, .22, .60, .96, 1.1), (.05, .70, 1.0, .80, .60))
            cut.plane(many([(.02, -.05), (.22, top(.22)), (.60, top(.60)), (.96, top(.96)), (1.0, .28), (.74, -.24), (.32, -.30)], .014), 'white')
            u = .50 + looks * side
            cut.plane(many([(u - .23, .25), (u - .17, top(u - .17)), (u + .17, top(u + .17)), (u + .23, .25), (u + .13, -.27), (u - .13, -.27)], .020), iris)
            cut.plane(many([(u - .10, .22), (u - .06, top(u) * .98), (u + .06, top(u) * .98), (u + .10, .22), (u, -.10)], .026), 'line')
            cut.plane(many([(u - .17 * side - .05, .42), (u - .17 * side + .05, .42), (u - .17 * side + .05, .62), (u - .17 * side - .05, .62)], .030) if open_to > .6 else many([(u - .14, .20), (u - .06, .20), (u - .06, .36), (u - .14, .36)], .030), 'white')
            lash = [(-.10, -.18), (.22, top(.22)), (.60, top(.60)), (.96, top(.96)), (1.04, .10)]
            upper = [(1.24, .92), (.98, top(.96) + .36), (.60, top(.60) + .34), (.20, top(.22) + .26), (-.10, .10)]
            cut.plane(many(lash + upper, .034), 'line')
            # Brows are wedges that stand out of the ridge.
            up = raised[0 if side > 0 else 1]
            x, y = p['brow1', side], p['brow2', side]
            r = p['brow', side] + vec(side * .055, -.012, -angry)
            upper = [r + (0, 0, thick * .95), x + (0, -.020, thick * 1.05 + up), y + (side * .02, -.018, thick * .55 + up * .8)]
            lower = [r, x + (0, -.024, -.012 + up), y + (side * .035, -.012, -.010 + up * .8)]
            behind = [[q + vec(0, .06, 0) for q in row] for row in (upper, lower)]
            for i in (0, 1):
                cut.plane(self.on([lower[i], lower[i + 1], upper[i + 1], upper[i]]), brows)
                cut.plane(self.on([lower[i], lower[i + 1], behind[1][i + 1], behind[1][i]]), brows)
                cut.plane(self.on([upper[i], upper[i + 1], behind[0][i + 1], behind[0][i]]), brows)
            if ear:
                e = p['ear', side]
                shape = [e + vec(0, -.06, .07), e + vec(side * .075, .03, .11), e + vec(side * .07, .07, .0), e + vec(0, -.03, -.11)]
                cut.plane(self.on(shape), 'skin')
                cut.plane(self.on([shape[1], shape[2], shape[3], e + vec(0, .09, 0)]), 'shade')


def fist(cut, at, grip, out, skin, side, size=1.1, finger=None, part=None):
    """A closed hand around something that goes along `grip`, to the thumb's side. `out`: from the wrist to the knuckles."""
    g, k = unit(grip), unit(np.asarray(out) - unit(grip) * np.dot(out, unit(grip)))
    b = np.cross(g, k) * side  # to the back of the hand
    ways = np.stack([k, b, g], axis=1)
    at, finger = np.asarray(at, dtype=np.float64), finger or skin
    cut.begin(part or f'hand{side}')
    there = lambda *p: at + ways @ (np.array(p) * size)
    cut.box(there(.02, .52, 0), np.array([.80, .30, .92]) * size, np.stack([k, b, g], axis=1), skin, cut=.35)
    for i, high in enumerate((.68, .23, -.22, -.66)):
        long = (1.0, 1.06, 1.0, .86)[i]
        for a, c, thick in (((.72, .50), (.92 * long, -.28), .30), ((.90 * long, -.22), (.10, -.66), .27)):
            p, q = there(a[0], a[1], high), there(c[0], c[1], high)
            way = frame(q - p, g)
            cut.box((p + q) / 2, (thick * size, .20 * size, np.linalg.norm(q - p) / 2 + .08 * size), np.stack([way[:, 0], way[:, 1], way[:, 2]], axis=1), finger, taper=.9)
    p, q, r = there(-.55, .20, .80), there(.10, -.42, 1.02), there(.62, -.62, .74)
    cut.bone(p, q, ((0, .30 * size, .32 * size), (1, .25 * size, .25 * size)), g, skin, cut=.4)
    cut.bone(q, r, ((-.1, .24 * size, .24 * size), (1, .20 * size, .19 * size)), g, skin, cut=.4)
    return there(-.95, .28, 0)  # the wrist


def boot(cut, foot, toes, matter, sole, long=5.0, wide=1.15, high=1.9, part='foot', heel=.0):
    """A heavy boot. `foot`: the middle of the heel on the floor, `toes`: where they look, a direction."""
    cut.begin(part)
    way = unit(toes)
    up = unit(vec(0, 0, 1) - way * way[2]) if abs(way[2]) < .95 else vec(0, -1, 0)
    beside = np.cross(way, up)
    foot = np.asarray(foot, dtype=np.float64)
    there = lambda x, y, z: foot + beside * x + way * y + up * z
    shape = lambda y, half, top, inner, low=.5: [there(-half, y, low), there(half, y, low), there(half * .98, y, low + (top - low) * .55), there(inner, y, top), there(-inner, y, top), there(-half * .98, y, low + (top - low) * .55)]
    b = long * .26
    cut.loft([shape(-b, wide * .72, high * 1.12, wide * .5), shape(-b * .35, wide * .92, high * 1.25, wide * .62), shape(long * .20, wide * .92, high * 1.02, wide * .55),
              shape(long * .45, wide * 1.12, high * .74, wide * .72), shape(long * .66, wide * 1.02, high * .60, wide * .62), shape(long * .76, wide * .62, high * .40, wide * .4)], matter)
    outline = [(-.74, -.28), (.74, -.28), (.97, -.05), (.95, .2), (1.18, .46), (1.06, .68), (.6, .80), (-.6, .80), (-1.06, .68), (-1.18, .46), (-.95, .2), (-.97, -.05)]
    cut.slab([(x * wide, y * long) for x, y in outline], .55, np.stack([beside, way, up], axis=1), there(0, 0, .27), sole)


class Body:
    """The spine goes from the hips to the neck and bends evenly between them. What he wears is made for somebody who stands straight, and `wear`
    takes it along. `below` and `above`: yaw, pitch and roll of hips and chest, `head` on top of the chest's."""

    def __init__(self, hips_high, neck_high, hips=(0, 0, 0), below=(0, 0, 0), above=(0, 0, 0), head=(0, 0, 0), neck=(0, 0, 0), drawn=None, wide=1.0):
        """`drawn`: the heights of hips and neck in which his clothes are given, if he is shorter than that."""
        self.low, self.high = hips_high, neck_high
        self.drawn, self.wide = drawn or (hips_high, neck_high), wide
        below, above, steps = np.asarray(below, dtype=np.float64), np.asarray(above, dtype=np.float64), 24
        self.frames = [angles(*(below + (above - below) * smooth(0, 1, t))) for t in np.linspace(0, 1, steps + 1)]
        self.places = [vec(0, 0, self.low) + np.asarray(hips, dtype=np.float64)]
        for i in range(steps):
            self.places.append(self.places[-1] + (self.frames[i] + self.frames[i + 1]) @ vec(0, 0, (self.high - self.low) / steps) / 2)
        self.head_ways = self.frames[-1] @ angles(*head)
        self.head_at = self.places[-1] + self.frames[-1] @ vec(*neck)

    def lower(self, z):
        """A height on somebody tall, on him."""
        low, high = self.drawn
        z = np.asarray(z, dtype=np.float64)
        return np.where(z < low, z * self.low / low, self.low + (z - low) * (self.high - self.low) / (high - low))

    def wear(self, p):
        p = np.asarray(p, dtype=np.float64)
        flat = p.reshape(-1, 3)
        flat = np.column_stack([flat[:, 0] * self.wide, flat[:, 1] * self.wide, self.lower(flat[:, 2])])
        t = np.clip((flat[:, 2] - self.low) / (self.high - self.low), 0, 1) * (len(self.frames) - 1)
        i = np.clip(t.astype(int), 0, len(self.frames) - 2)
        f = (t - i)[:, None]
        off = np.column_stack([flat[:, 0], flat[:, 1], flat[:, 2] - self.low - (self.high - self.low) * t / (len(self.frames) - 1)])
        ways, places = np.array(self.frames), np.array(self.places)
        one = places[i] + np.einsum('nij,nj->ni', ways[i], off)
        two = places[i + 1] + np.einsum('nij,nj->ni', ways[i + 1], off)
        return (one * (1 - f) + two * f).reshape(p.shape)

    def ways(self, high):
        """How the spine is turned there."""
        high = float(self.lower(high))
        t = np.clip((high - self.low) / (self.high - self.low), 0, 1) * (len(self.frames) - 1)
        return self.frames[int(round(float(t)))]


def girth(high, wide, front, back, beside=0.0, cut=.42):
    """A ring of eleven corners around the body: flat before and behind, straight at the sides."""
    return [(beside - wide * .52, -front, high), (beside, -front * 1.06, high), (beside + wide * .52, -front, high), (beside + wide * .94, -front * cut, high), (beside + wide, back * .12, high),
            (beside + wide * .80, back * .72, high), (beside + wide * .36, back, high), (beside - wide * .36, back, high), (beside - wide * .80, back * .72, high), (beside - wide, back * .12, high),
            (beside - wide * .94, -front * cut, high)]


def leg(cut, side, hip, foot, toes, knee_way, long, thick, trousers, boots, sole, size=(5.0, 1.12, 1.9), high=.80, name='shaft'):
    """From the hip to the floor. `thick`: half as wide as the thigh, the knee and the calf. The shaft of the boot ends at `high` of the shin."""
    foot, toes = np.asarray(foot, dtype=np.float64), unit(toes)
    up = unit(vec(0, 0, 1) - toes * toes[2])
    knee, ankle = reach(hip, foot + up * size[2] + toes * .1, long[0], long[1], knee_way)
    front = unit(np.asarray(knee_way, dtype=np.float64))
    a, b, c = thick
    cut.begin(f'thigh{side}')
    cut.bone(hip, knee, ((-.05, a * .95, a), (.25, a, a * 1.05), (.7, b * 1.16, b * 1.2), (1.04, b, b * 1.05)), front, trousers)
    if high < .75:
        cut.begin(f'shin{side}')
        cut.bone(ankle, knee, ((.0, c * .8, c * .85), (.55, c, c * 1.05), (1.03, b * .95, b)), front, trousers)
    boot(cut, foot, toes, boots, sole, *size, part=f'foot{side}')
    cut.begin(f'{name}{side}')
    cut.bone(ankle, knee, ((-.22, c * .76, c * .82), (.10, c * .74, c * .78), (high * .62, c, c * 1.04, 0, -.12), (high, c * 1.05, c * 1.08)), front, boots)
    return ankle, knee, front


def arm(cut, side, shoulder, at, grip, out, pole, long, skin, size):
    """The hand and where the elbow and the wrist are. What covers them is the figure's own."""
    at, grip, out, pole = (np.asarray(v, dtype=np.float64) for v in (at, grip, out, pole))
    wrist = at - unit(out - unit(grip) * np.dot(out, unit(grip))) * 1.02 * size
    elbow, there = reach(shoulder, wrist, *long, pole)
    at = at + there - wrist
    return at, elbow, fist(cut, at, grip, out, skin, side, size), -pole


def scratches(cut, matters, seed=1, least=1.6, each=3.2, dark='line'):
    """Short marks on what has been used: on all planes of these matters that are large enough."""
    chance = np.random.default_rng(seed)
    for k in range(len(cut.triangles)):
        plane, matter, part = cut.of[k]
        if cut.names[matter] not in matters:
            continue
        a, b, c = (cut.corners[i] for i in cut.triangles[k])
        area = np.linalg.norm(np.cross(b - a, c - a)) / 2
        if area < least:
            continue
        normal = cut.normals[plane]
        for _ in range(chance.poisson(area / each)):
            s, r = sorted(chance.random(2))
            middle = a * (.12 + .64 * s) + b * (.12 + .64 * (r - s)) + c * (.12 + .64 * (1 - r))
            way = unit(np.cross(normal, chance.normal(size=3)))
            beside, long = np.cross(normal, way), chance.uniform(.10, .55)
            wide = chance.uniform(.05, .10) if long > .2 else .10
            for lift in (.035, -.035):
                cut.part = part
                cut.plane([middle + normal * lift + way * x * long + beside * y * wide for x, y in ((-1, 0), (.2, -1), (1, .3), (.1, 1))], dark)
