"""A head, sculpted: skull, cheeks, jaw, sockets with eyeballs and lids, nose, lips, ears, neck. Heads are 1 high (chin at 0, crown at 1), look to -y, and are set into a figure by `Head.into`."""
import math

import numpy as np

import ears
from sculpt import ball, borders, both, chain, first, inside, limb, mirrored, outward, sewn, skin, slopes, smoothed, without
from ways import between, turn, unit, vec

HER = dict(
    cheek=0.0, jaw=0.0, chin=0.0, brow=0.0,
    eye=(0.170, -0.205, 0.448), iris=0.66, open_up=0.56, open_down=0.44, slant=0.15, lid=0.018,
    nose_long=0.0, nose_wide=1.0, nose_out=0.0, brows=((0.062, 0.545, 0.013), (0.130, 0.566, 0.019), (0.215, 0.594, 0.015), (0.285, 0.580, 0.004)), lips=1.0, mouth_wide=0.092, smirk=0.0, smile=0.004, neck=0.104, neck_to=(0, 0.140, -0.32), ear=1.0, ears=(1, -1), lashes=1.0,
    pupil=0.42, fine=0.0, planes=False, neck_form=None, outline=None, chin_out=0.0, bone=0.0, cheek_up=0.0, full=0.0, bridge=0.0, tip=0.0, eye_scale=1.0, # What a face does: how far the lids are shut and where they meet (below 0 the line hangs, above it rises, as when somebody laughs), how flat the lower lid is, what each brow adds to its
    # height from the nose to the temple (left, right), and how the mouth is open: up, down, how square, how much of it are teeth
    # Seen from above, whatever lies further back seems higher: temples and outer corners rise, and every face scowls. `turn_out`: how far each eye looks outwards; `front`: how flat the face is there
    turn_out=16, front=0.0, veil=.475,
    gaze=(0.0, 0.0), shut=0.0, mouth_up=0.0, line=.04, bend=2.0, wave=0.0, tongue=None, nose_high=1.0, meet=-0.30, flat=0.88, brow_add=((0.0,) * 4, (0.0,) * 4), gape=None,
    brow_lift=(0.0, 0.0), brow_gap=(0.0, 0.0), spark=False, round=0.0)
HIM = dict(HER, cheek=-0.010, jaw=0.034, chin=0.026, brow=0.024, open_up=0.40, open_down=0.34, slant=0.03, iris=0.60, lid=0.022,
           nose_long=0.026, nose_wide=1.45, nose_out=0.026, lips=0.62, mouth_wide=0.094, smirk=0.012, neck=0.130, ear=1.10, lashes=0.45,
           brows=((0.052, 0.518, 0.018), (0.128, 0.538, 0.027), (0.225, 0.566, 0.021), (0.296, 0.548, 0.006)))


LOWER = 0.55  # the lower lid is that much thinner than the upper one

# The outline of a face at each height: half its width, its front where there is no nose, where it is widest, how far it goes back from there, and how square it is
OUTLINE = {
    'her': np.array([
        (0.00, .050, -.231, -.120, .06, 2.0), (0.05, .092, -.289, -.110, .08, 2.0), (0.10, .143, -.299, -.090, .10, 2.0), (0.15, .188, -.310, -.066, .11, 1.95), (0.20, .226, -.318, -.044, .12, 1.95),
        (0.26, .264, -.324, -.024, .14, 2.05), (0.32, .294, -.328, -.010, .18, 2.25), (0.38, .317, -.327, .004, .24, 2.40), (0.45, .330, -.320, .020, .30, 2.30), (0.52, .330, -.306, .040, .32, 2.20), (0.60, .300, -.262, .060, .32, 2.05), (0.70, .200, -.160, .070, .22, 2.0)]),
    'him': np.array([
        (0.00, .086, -.262, -.110, .06, 2.4), (0.05, .138, -.312, -.100, .08, 2.4), (0.10, .190, -.318, -.080, .10, 2.3), (0.15, .232, -.318, -.056, .12, 2.2), (0.20, .264, -.322, -.036, .13, 2.15),
        (0.26, .288, -.326, -.018, .15, 2.15), (0.32, .306, -.330, -.006, .18, 2.25), (0.38, .322, -.330, .004, .24, 2.35), (0.45, .333, -.324, .020, .30, 2.30), (0.52, .333, -.312, .040, .32, 2.20), (0.60, .304, -.268, .060, .32, 2.05), (0.70, .205, -.165, .070, .22, 2.0)])}


def outlined(rows, low=0.0, high=0.70):
    """A form that has these outlines. Distance is counted from its axis outwards."""
    from scipy.interpolate import PchipInterpolator
    curves = PchipInterpolator(rows[:, 0], rows[:, 1:])
    steep = curves.derivative()

    def far(p):
        z = np.clip(p[:, 2], low, high)
        w, front, c, back, n = curves(z).T
        y = p[:, 1] - c
        d = np.where(y < 0, c - front, back)
        x = np.abs(p[:, 0])
        g = np.maximum(((x / w) ** n + (np.abs(y) / d) ** n) ** (1 / n), 1e-4)
        r = np.hypot(x, y)
        lean = steep(z)
        t = np.where(r > 1e-6, (x / np.maximum(r, 1e-6)) ** 2, 0)
        side = np.hypot(1, lean[:, 0] * t + (1 - t) * np.where(y < 0, lean[:, 1], 0))
        out = np.where(g < 0.05, -np.minimum(w, d), r * (1 - 1 / g)) / side
        return np.maximum(out, np.maximum(p[:, 2] - high, low - p[:, 2]))
    return far


class Head:
    def __init__(self, **shape):
        self.s = s = dict(HER, **shape)
        self.eye = vec(*s['eye'])
        self.eye_size = vec(0.118, 0.112, 0.122) * s['eye_scale']
        self.turned = math.radians(s['turn_out'])  # each eye looks a little outwards, as the face is round
        self.face = self.sculpt()

    def opening(self, u):
        """Upper and lower edge of the open eye over its width, -1 (nose) to 1 (temple), in sizes of the eyeball."""
        s = self.s
        u = np.clip(u, -1, 1)
        if s['planes']:
            tilt = s['slant'] * u
            up, down = tilt + s['open_up'] * (1 - u ** 2) ** .82, tilt - s['open_down'] * (1 - u ** 2) ** s['flat'] * (1 + .30 * u)
            line = tilt + s['meet'] * (1 - u ** 2) ** .8
            slit = .03 * (1 - u ** 2)
            return up + (line + slit - up) * s['shut'], down + (line - slit - down) * s['shut']
        early, late = u + 0.16 * (1 - u * u), u - 0.14 * (1 - u * u)  # the upper edge is highest near the nose, the lower one lowest near the temple
        up = s['open_up'] * np.maximum(1 - early ** 2, 0) ** 0.62 + s['slant'] * u
        down = -s['open_down'] * np.maximum(1 - late ** 2, 0) ** 0.70 + s['slant'] * u
        return up, down

    WIDE = 0.88  # half the width of the open eye in sizes of the eyeball

    def in_eye(self, p):
        """Places as the left eye has them: across, ahead, up, in sizes of the eyeball."""
        q = p - self.eye
        c, n = math.cos(self.turned), math.sin(self.turned)
        return np.column_stack([q[:, 0] * c + q[:, 1] * n, q[:, 0] * n - q[:, 1] * c, q[:, 2]]) / self.eye_size[[0, 1, 2]]

    def from_eye(self, q):
        q = np.atleast_2d(np.asarray(q, float)) * self.eye_size
        c, n = math.cos(self.turned), math.sin(self.turned)
        return self.eye + np.column_stack([q[:, 0] * c + q[:, 1] * n, q[:, 0] * n - q[:, 1] * c, q[:, 2]])

    def lids(self, p):
        q = self.in_eye(p)
        far = np.linalg.norm(q, axis=1)
        thick = self.s['lid'] / 0.12
        return (far - 1 - thick * (1 + 0.55 * np.clip(q[:, 2] * 1.6, 0, 1) - (1 - LOWER) * np.clip(-q[:, 2] * 5, 0, 1))) * 0.115

    def sculpt(self):
        """`outline`: the form of the face, see above. Its jaw ends in a firm edge. `fine`: how narrow the nose is, 0 to 1."""
        s = self.s
        fine = s['fine']
        if s['outline'] is not None:
            rows = np.array(OUTLINE[s['outline']])
            z = rows[:, 0]
            near_ = lambda at, wide: np.exp(-((z - at) / wide) ** 2)
            rows[:, 1] += s['cheek'] * near_(0.36, 0.10) + s['jaw'] * near_(0.18, 0.09) + s['chin'] * near_(0.04, 0.06) + s['full'] * near_(0.26, 0.10)
            rows[:, 2] -= s['chin_out'] * near_(0.05, 0.05)
            # Seen from above, as the game does, a face that only gets narrower downwards is a wedge with the mouth at its point. `round`: mouth and chin lie further back, and the lower face is
            # broader in front, so that it ends in a bow (build/hero/tools/outline.py draws it).
            back = s['round']
            rows[:, 2] += back * np.interp(z, (0, .10, .20, .32), (.056, .060, .042, 0))
            rows[:, 1] += back * np.interp(z, (0, .05, .10, .18, .30, .40), (.006, .026, .038, .036, .010, 0))
            rows[:, 5] += back * np.interp(z, (0, .15, .26, .40), (.3, .6, .4, 0))
            rows[:, 5] += s['front'] * near_(.46, .13)
            skull = ball((0, 0.078, 0.600), (0.354, 0.408, 0.400))
            face = both(0.10, skull, outlined(rows))
            chin = ball((0, -.253 - s['chin_out'] + .046 * back, .070), (.060 + s['chin'] + .008 * back, .046, .044))
            face = both(.045, face, chin, ball((0, -.236 + .050 * back, .168), (.098 + .012 * back, .090, .074)))
            bone = vec(0.222 + s['cheek'], -0.176, 0.345 + s['cheek_up'])
            size = vec(.081, .059, .095) if s['planes'] else vec(.076, .082, .056)
            face = both(0.10, face, mirrored(ball(bone, size + s['bone'], turn((0, 0, 1), 38) @ turn((0, 1, 0), -14))))
        else:
            face = self.lumps()
        ridge = mirrored(both(0.02, limb((0, -0.312 - s['brow'] * 0.5, 0.545), (0.120, -0.308 - s['brow'] * 0.7, 0.562), 0.024 + s['brow'] * 0.4, 0.022 + s['brow'] * 0.5),
                             limb((0.120, -0.308 - s['brow'] * 0.7, 0.562), (0.262, -0.214 - s['brow'] * 0.3, 0.580), 0.022 + s['brow'] * 0.5, 0.012)))
        face = both(0.12, face, ridge)
        face = without(0.08, face, mirrored(ball((0.176, -0.388, 0.450), (0.150, 0.078, 0.105))))  # sockets
        if s['outline'] is not None:  # the edge of the jaw: what lies below it is cut away, so that the face ends in a line and not in a ball
            def under(p):
                y = p[:, 1]
                line = 0.196 + np.where(y < 0.0, ((0.515 if s['planes'] else 0.530) + .10 * s['round']) * y, 0.30 * y)
                return (line - p[:, 2]) * 0.87
            face = without(0.022, face, lambda p: -under(p))
        face = both(0.028, face, mirrored(self.lids))
        if s['planes']:
            face = self.nose_plane(face)
        else:
            long, wide, out, slim = s['nose_long'], s['nose_wide'], s['nose_out'], 1 - 0.30 * fine
            nose = both(0.030 - 0.010 * fine,
                        chain(between([(0, -0.286 - out * 0.4 + s['bridge'], 0.500), (0, -0.312 - out * 0.6 + s['bridge'], 0.425 - long * 0.3), (0, -0.345 - out * 0.8 + s['bridge'], 0.350 - long * 0.6), (0, -0.384 - out, 0.276 - long)], 9), np.linspace(0.017 * wide ** 0.5, 0.024 * wide ** 0.4, 9) * slim, 0.004),
                        ball((0, -0.386 - out, 0.268 - long), 0.030 * wide ** 0.4 * (1 - 0.18 * fine) + s['tip']),
                        mirrored(ball((0.027 * wide, -0.350 - out * 0.6, 0.246 - long), (0.022 * wide ** 0.5, 0.030, 0.020))),
                        limb((0, -0.330, 0.238 - long), (0, -0.386 - out, 0.246 - long), 0.015, 0.016))
            face = both(0.034 - 0.012 * fine, face, nose)
            face = without(0.008, face, mirrored(ball((0.017 * wide, -0.368 - out * 0.8, 0.224 - long), (0.011 * wide ** 0.5, 0.017, 0.011))))
            face = without(0.030, face, ball((0, -0.342, 0.205), (0.010, 0.012, 0.018)))  # the groove below the nose
            face = without(0.040, face, ball((0, -0.340, 0.098), (0.045, 0.014, 0.011)))  # below the lower lip
        if s['ear']:  # 0: the head alone, its ears are a model of their own there
            face = both(0.012, face, *(ears.ear(s['ear'], fine, side) for side in s['ears']))
        if s['neck_form'] is not None:  # the neck of the body it sits on, so that one runs into the other
            neck = s['neck_form']

            def joined(p):  # a firm line under the jaw, soft behind the ears
                d, e, k = face(p), neck(p), 0.016 + 0.10 * np.clip((p[:, 1] + 0.02) / 0.16, 0, 1)
                h = np.maximum(k - np.abs(d - e), 0) / k
                return np.minimum(d, e) - h * h * k / 4
            return joined
        neck = limb((0, 0.105, 0.20), s['neck_to'], s['neck'], s['neck'] * 1.08)
        return both(0.055, face, neck)

    def nose_plane(self, base):
        # Pull the bridge out of the face itself. A straight ridge and short
        # underside share one tip, with shallow wings at its base.
        def nose(p):
            x, y, z = p.T
            d = base(p)
            use = (abs(x) < .115) & (y < -.25) & (z > .21) & (z < .51)
            u, v = abs(x[use]), z[use]
            height = np.interp(v, [.21, .235, .259, .269, .282, .32, .42, .51], [0, .021, .060, .066, .064, .045, .012, 0])
            width = np.interp(v, [.21, .25, .29, .42, .51], [.05, .075, .060, .051, .070])
            height = height * (1 - .20 * self.s['round']) * self.s['nose_high']
            ridge = np.maximum(1 - (u / width) ** 1.85, 0) ** 2
            wing = .014 * np.exp(-((u - .036) / .019) ** 2 - ((v - .248) / .015) ** 2)
            d[use] -= (height * ridge + wing) * np.clip((-.25 - y[use]) / .05, 0, 1)
            return d
        return nose

    def lumps(self):
        """A face put together from round lumps, as the first ones were."""
        s = self.s
        skull = both(0.14, ball((0, 0.078, 0.600), (0.366, 0.412, 0.400)), ball((0, -0.050, 0.395), (0.334, 0.305, 0.335)))
        face = both(0.12, skull, mirrored(ball((0.172 + s['cheek'], -0.168, 0.312 + s['cheek_up']), (0.142, 0.140, 0.125))),
                    mirrored(limb((0.205 + s['jaw'], 0.030, 0.245 - s['jaw'] * 0.8), (0.045 + s['chin'], -0.205, 0.080), 0.070, 0.050)))
        return both(0.09, face, ball((0, -0.262 - s['chin'] * 0.6, 0.068), (0.062 + s['chin'], 0.058, 0.055)), ball((0, -0.232, 0.172), (0.120, 0.105, 0.095)), mirrored(ball((0.108, -0.196, 0.214), vec(0.105, 0.110, 0.100) + s['full'])))

    def mouth(self, t):
        """The line between the lips: t from -1 to 1."""
        t = np.asarray(t, float)
        w = self.s['mouth_wide']
        if self.s['planes']:
            z = .155 + .013 * self.s['round'] + self.s['mouth_up'] + (self.s['smile'] + self.s['smirk'] * np.sign(t)) * np.abs(t) ** self.s['bend'] + self.s['wave'] * np.sin(t * math.pi * 2.5) - .003 * np.cos(t * math.pi * 1.6)
            return np.column_stack([t * w, -.335 + .055 * self.s['round'] + .05 * t ** 2, z])
        return np.column_stack([t * w, -0.338 + 0.062 * np.abs(t) ** 2.0, 0.153 + self.s['smile'] * (2 * t * t - 0.6) + self.s['smirk'] * t * np.abs(t) - 0.004 * np.cos(t * math.pi * 1.5)])

    def gaping(self, t):
        """So far above and below that line the open mouth goes."""
        if not self.s['gape']:
            return np.zeros(np.shape(t)), np.zeros(np.shape(t))
        up, down, square, _ = self.s['gape']
        form = np.maximum(1 - np.abs(t) ** square, 0) ** .6
        return up * form, -down * form

    def inside_mouth(self, n=14, deep=8):
        """What one sees in an open mouth: the upper teeth, the dark and the tongue."""
        t = -np.cos(np.linspace(0, math.pi, n + 1))
        line, (up, down), much = self.mouth(t), self.gaping(t), self.s['gape'][3]
        part = np.linspace(0, 1, deep + 1)[:, None]
        z = line[:, 2] + up + (down - up) * part
        start = np.column_stack([np.tile(line[:, 0], deep + 1), np.full(z.size, -0.60), z.reshape(-1)])
        p = first(self.face, start, vec(0, 1, 0), 0.45) + vec(0, .014, 0)
        quads = np.array([(i * (n + 1) + j, i * (n + 1) + j + 1, (i + 1) * (n + 1) + j + 1, (i + 1) * (n + 1) + j) for i in range(deep) for j in range(n)])
        triangles = np.vstack([quads[:, [0, 2, 1]], quads[:, [0, 3, 2]]])
        middle = p[triangles].mean(axis=1)
        across, high = middle[:, 0] / self.s['mouth_wide'], np.tile(np.repeat((np.arange(deep) + .5) / deep, n), 2)
        names = np.where(high < much, 'teeth', np.where((across / .62) ** 2 + ((high - 1.05) / .42) ** 2 < 1, 'tongue in mouth', 'mouth'))
        if much >= 1:  # both rows of teeth, one on the other
            names = np.where(np.abs(high - .55) < .06, 'lip line', names)
        return p, triangles, np.tile(vec(0, -1, 0), (len(p), 1)), names

    # Rings of faces round the eyes and the mouth

    def eye_rings(self, n=16):
        """Of the left eye, from the edge that lies on the ball outwards: the places, one row for each ring, and which corners belong to the upper lid."""
        s = self.s
        u = -np.cos(np.linspace(0, math.pi, n + 1))
        up, down = self.opening(u)
        flat = np.vstack([np.column_stack([u * self.WIDE, up]), np.column_stack([u * self.WIDE, down])[-2:0:-1]])
        upper = np.arange(len(flat)) <= n
        lift = np.where(upper, np.clip(np.sin(np.linspace(0, 2 * math.pi, len(flat), endpoint=False)), 0, 1) ** 0.5, 0)  # full in the middle of the upper lid
        c, m = math.cos(self.turned), math.sin(self.turned)
        ahead = vec(m, -c, 0)
        thick = s['lid'] / 0.12

        def on_ball(ring, r):
            y = np.sqrt(np.maximum(np.asarray(r) ** 2 - np.sum(ring ** 2, axis=1), 0.02))
            return self.from_eye(np.column_stack([ring[:, 0], y, ring[:, 1]]))

        def on_face(ring, lift=0.0):
            start = self.from_eye(np.column_stack([ring[:, 0], np.full(len(ring), 2.4), ring[:, 1]]))
            return first(self.face, start, -ahead, 0.42) + np.multiply.outer(np.broadcast_to(lift, len(ring)), ahead)

        rows = [on_ball(outward(flat, -0.03), 0.95), on_ball(flat, 1.012), on_ball(outward(flat, 0.022), 1 + thick * 0.62 * np.where(upper, 1, LOWER))]
        near_ = 1 - 0.42 * np.clip(flat[:, 0] / self.WIDE, 0, 1) ** 2  # to the temple there is less room
        # and to the nose only as much as there is: the rings of both eyes must not meet
        inner = self.eye[0] - self.WIDE * self.eye_size[0] * c - .012
        near_ -= max(0, 1 - inner / (.72 * self.eye_size[0])) * np.clip(-flat[:, 0] / self.WIDE, 0, 1) ** 1.5
        rows += [on_face(outward(flat, much * near_ + more * lift), down * lift) for much, more, down in ((0.075, 0.03, 0), (0.16, 0.08, 0), (0.21, 0.11, -0.012), (0.28, 0.14, 0), (0.42, 0.14, 0), (0.60, 0.12, 0))]
        return np.array(rows), outward(flat, 0.68 * near_ + 0.12 * lift)

    def mouth_rings(self, n=14):
        s = self.s
        t = -np.cos(np.linspace(0, math.pi, n + 1))
        line = self.mouth(t)
        full = np.maximum(1 - np.abs(t) ** 2.4, 0) ** 0.75
        bow = 1 - 0.30 * np.exp(-(t / 0.14) ** 2) + 0.10 * np.exp(-((np.abs(t) - 0.26) / 0.16) ** 2)
        much = s['lips'] ** 0.8
        ends = .001 if s['line'] < .1 else .0065  # A drawn line has a width at its ends, too.
        high, low = (ends + 0.034 * full * bow) * much, (ends + 0.041 * full) * much
        out_up, out_low = (0.003 + 0.024 * full * bow) * much, (0.003 + 0.030 * full) * much
        if s['planes']:
            out_low *= .62
            out_up *= .87
        round_ = np.concatenate([np.arange(n + 1), np.arange(n - 1, 0, -1)])
        upper = np.arange(2 * n) <= n
        up = np.where(upper, 1.0, -1.0)
        size, out = np.where(upper, high[round_], low[round_]), np.where(upper, out_up[round_], out_low[round_])
        wide_up, wide_down = self.gaping(t)
        at = line[round_] + np.outer(np.where(upper, wide_up[round_], wide_down[round_]), vec(0, 0, 1))

        def above_jaw(ring, floor=.084):  # an open mouth comes near the edge of the jaw: its rings get closer there, but none goes over it
            return np.column_stack([ring[:, 0], floor + .010 * np.log1p(np.exp((ring[:, 1] - floor) / .010))]) if s['gape'] else ring

        def on_face(ring, lift=0.0):
            ring = above_jaw(ring)
            start = np.column_stack([ring[:, 0], np.full(len(ring), -0.60), ring[:, 1]])
            return first(self.face, start, vec(0, 1, 0), 0.45) - np.multiply.outer(np.broadcast_to(lift, len(ring)), vec(0, 1, 0))

        def row(part, ahead):
            return on_face(np.column_stack([at[:, 0], at[:, 2] + up * size * part]), ahead)

        border = np.column_stack([at[:, 0], at[:, 2] + up * size])
        shut = 0.012 * (0.3 + 0.7 * full[round_])
        rows = [row(0.0, -0.8 * shut - 0.008), row(s['line'], -0.10 * shut), row(max(.22, s['line'] + .12), out * 0.80), row(max(.50, s['line'] + .25), out), row(0.80, out * 0.66)]
        rows += [on_face(outward(border, 0.002), 0.0015), on_face(outward(border, 0.014)), on_face(outward(border, 0.032))]
        return np.array(rows), above_jaw(outward(border, 0.040), .079)

    # What a figure gets of it

    def pieces(self, each=0.012, look=None, low=-0.24):
        """Every part as places, triangles, normals and the matter of each triangle, 1 high."""
        places, triangles, normals = skin(self.face, (-0.47, -0.52, low), (0.47, 0.60, 1.06), each)
        eye, eye_edge = self.eye_rings()
        lips, lips_edge = self.mouth_rings()
        flip = vec(-1, 1, 1)
        gone = np.zeros(len(places), bool)
        for side in (1, -1):
            q = self.in_eye(places * vec(side, 1, 1))
            gone |= inside(eye_edge, q[:, [0, 2]]) & (q[:, 1] > 0.05)
        # Keep the underside of a receding jaw out of the lip cut.
        front = (places[:, 1] < -.15)
        if self.s['planes']:
            front &= normals[:, 1] < 0
        gone |= inside(lips_edge, places[:, [0, 2]]) & front
        triangles = triangles[~gone[triangles].any(axis=1)]
        names = [np.full(len(triangles), 'skin')]
        all_places, all_triangles, all_normals = [places], [triangles], [normals]
        lines = [line for line in borders(triangles) if places[line, 2].min() > low + 0.03 and len(line) > 12]
        count = len(places)
        for rows, matter, close in ((eye, None, 1), (eye * flip, None, -1), (lips, 'lip', 0)):
            rings, n = rows.shape[:2]
            p = rows.reshape(-1, 3)
            quads = np.array([(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(rings - 1) for j in range(n)])
            t = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
            of = np.tile(np.repeat(np.arange(rings - 1), n), 2)
            middle = p[t].mean(axis=1)
            way = np.sum(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]) * vec(0, -1, 0), axis=1)
            if np.sum(way[of >= rings - 3]) < 0:
                t = t[:, ::-1]
            normal = smoothed(p, t)
            outer = np.arange(len(p)) >= (rings - 2) * n
            slope = slopes(self.face, p[outer])
            normal[outer] = slope / np.linalg.norm(slope, axis=1, keepdims=True)
            ring = count + (rings - 1) * n + np.arange(n)
            all_places.append(p)
            all_normals.append(normal)
            if matter and self.s['planes'] and not self.s['gape']:
                # Both halves of the shut lip meet at exactly the same seam.
                t = np.where(t < n, np.minimum(t, n - t), t)
            all_triangles.append(t + count)
            of_lip = np.where(of < 1, 'lip line', np.where(of < 5, 'lip', 'skin')).astype('<U16')
            if matter and self.s['tongue']:  # its tip looks out at one corner, over the lower lip
                along = np.tile(np.tile(np.arange(n), rings - 1), 2)
                across = -np.cos(np.minimum(along + .5, n - along - .5) / (n // 2) * math.pi)
                of_lip[(along >= n // 2) & (of > 0) & (of < 6) & (across > self.s['tongue'][0]) & (across < self.s['tongue'][1])] = 'tongue in mouth'
            names.append(of_lip if matter else np.where((of < 2) & (np.tile(np.tile(np.arange(n), rings - 1), 2) < n // 2), 'line', 'skin'))
            count += len(p)
            so_far = np.vstack(all_places)
            line = min(lines, key=lambda l: np.linalg.norm(so_far[l].mean(axis=0) - p[-n:].mean(axis=0)))
            best = None
            for r in (ring, ring[::-1]):
                strip = sewn(so_far, line, r)
                size = np.linalg.norm(np.cross(so_far[strip[:, 1]] - so_far[strip[:, 0]], so_far[strip[:, 2]] - so_far[strip[:, 0]]), axis=1).sum()
                best = (size, strip) if best is None or size < best[0] else best
            strip = best[1]
            way = np.cross(so_far[strip[:, 1]] - so_far[strip[:, 0]], so_far[strip[:, 2]] - so_far[strip[:, 0]])
            strip = strip if np.sum(way @ vec(0, -1, 0)) > 0 else strip[:, ::-1]
            all_triangles.append(strip)
            names.append(np.full(len(strip), 'skin'))
        points, normals, materials = np.vstack(all_places), np.vstack(all_normals), np.concatenate(names)
        if self.s['planes']:
            self.light_planes(points, normals)
            # Close the sockets behind the eyes and the neck inside the shirt.
            for loop in borders(np.vstack(all_triangles)):
                rim = np.array(loop)
                centre = len(points)
                points = np.vstack([points, points[rim].mean(axis=0)])
                normals = np.vstack([normals, unit(normals[rim].mean(axis=0))])
                all_triangles.append(np.column_stack([np.roll(rim, -1), rim, np.full(len(rim), centre)]))
                materials = np.append(materials, np.full(len(rim), 'skin'))
        out = [(points, np.vstack(all_triangles), normals, materials)]
        if self.s['gape']:
            out.append(self.inside_mouth())
        for side in (1, -1):
            out += (self.eyeball(side, look or self.s['gaze']) if self.s['shut'] < .95 else []) + self.lashes(side) + self.brow(side)
        return out

    @staticmethod
    def light_planes(p, normals):
        # Let the broad planes of the cheek carry the light to the jaw.
        x, y, z = p.T
        w = np.clip((-.135 - y) / .075, 0, 1) * np.clip((.395 - z) / .07, 0, 1) * np.clip((z - .08) / .06, 0, 1)
        w *= np.clip((abs(x) - .055) / .050, 0, 1)
        plane = np.column_stack([x * 3.4, -np.ones(len(p)), (z - .28) * 1.6])
        normals += .68 * w[:, None] * (plane - normals)
        # The side of the nose turns away from the key in one tapered facet.
        span = np.interp(z, [.235, .267, .35, .39], [.035, .043, .020, .010])
        side = np.clip((span - abs(x)) / .012, 0, 1) * np.clip((abs(x) - .003) / .012, 0, 1)
        side *= np.clip((.385 - z) / .055, 0, 1) * np.clip((z - .232) / .026, 0, 1) * (y < -.318)
        normal = np.column_stack([np.sign(x), np.full(len(p), -.46), np.full(len(p), .06)])
        normals += side[:, None] * (normal - normals)
        normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)

    def into(self, cut, at, ways, size, each=0.012, look=(0.0, 0.0), low=-0.24):
        """`at`: where the chin's height on the axis of the head is. `ways`: x to its left, y backwards, z up (columns)."""
        ways = np.asarray(ways)
        cut.begin('head')
        for places, triangles, normals, names in self.pieces(each, look, low):
            cut.mesh(vec(*at) + (places * size) @ ways.T, triangles, normals @ ways.T, names)

    def eyeball(self, side, look):
        """Rings around the way it looks, so that iris and pupil have clean edges; the clear front stands out a little."""
        s = self.s
        way = unit(vec(look[0] * side - 0.16, 1, look[1] - 0.02))
        right = unit(np.cross(way, vec(0, 0, 1)))
        up = np.cross(right, way)
        big = s['iris']
        hole = s['pupil']
        rings = [(0.0, 'pupil'), (hole * big, 'pupil')] + [((hole + 0.02 + (0.84 - hole) * i / 7) * big, 'iris') for i in range(8)] + [(0.88 * big, 'iris dark'), (1.0 * big, 'iris dark'), (1.02 * big, 'white'), (1.12, 'white'), (1.7, 'white')]
        out = []
        n = 72
        grid, faces = [], []
        for angle, _ in rings:
            turn = np.linspace(0, 2 * math.pi, n, endpoint=False)
            tall = 1.12 if 0 < angle <= 1.02 * big else 1.0  # an iris a little higher than wide
            d = math.cos(angle) * way + math.sin(angle) * (np.cos(turn)[:, None] * right + np.sin(turn)[:, None] * up * tall)
            d /= np.linalg.norm(d, axis=1, keepdims=True)
            bulge = 1.0 + (0.035 * max(1 - (angle / big) ** 2, 0) if angle < big else 0)
            grid.append(d * bulge)
        grid = np.array(grid)
        flip = vec(side, 1, 1)
        places = np.array([self.from_eye(g) * flip for g in grid])
        normals = grid / self.eye_size
        c, m = math.cos(self.turned), math.sin(self.turned)
        normals = np.stack([normals[..., 0] * c + normals[..., 1] * m, normals[..., 0] * m - normals[..., 1] * c, normals[..., 2]], axis=-1) * flip
        normals /= np.linalg.norm(normals, axis=2, keepdims=True)
        for i in range(len(rings) - 1):
            triangles = []
            for j in range(n):
                k = (j + 1) % n
                triangles += [(j, k, n + k), (j, n + k, n + j)]
            triangles = np.array(triangles)
            p = np.vstack([places[i], places[i + 1]])
            q = np.vstack([normals[i], normals[i + 1]])
            a, b, d = (p[triangles[:, x]] for x in range(3))
            if np.sum(np.cross(b - a, d - a)[-1] * q[triangles[-1]].mean(axis=0)) < 0:
                triangles = triangles[:, ::-1]
            names = np.full(len(triangles), rings[i + 1][1], dtype='<U10')
            if rings[i + 1][1] == 'iris':  # the lid throws its shade on it, and light gathers opposite
                high = np.sin(2 * math.pi * (np.repeat(np.arange(n), 2) + .5) / n) * rings[i + 1][0] / big
                names[high > .30] = 'iris dark'
                names[high < -.42] = 'iris light'
            out.append((p, triangles, q, names))
        # light on the clear front: the same side for both eyes
        for across, high, r in ((0.24, 0.27, 0.185), (-0.22, -0.25, 0.085)):
            d = unit(way + right * across * side * -1 + up * high)
            e, f = unit(np.cross(d, vec(0, 0, 1))), None
            f = np.cross(e, d)
            turn = np.linspace(0, 2 * math.pi, 14, endpoint=False)
            disc = (d + r * (np.cos(turn)[:, None] * e + np.sin(turn)[:, None] * f)) * 1.06
            disc = self.from_eye(disc) * flip
            fan = np.array([(0, j, j + 1) for j in range(1, 13)])
            out.append((disc, fan if side > 0 else fan[:, ::-1], np.tile(d * flip, (14, 1)), np.full(12, 'spark' if s['spark'] and r < 0.1 else 'glint')))
        return out

    def brow(self, side, n=9, part=None):
        """A thin form on the ridge: (x, z, half its height) from the nose to the temple."""
        s = self.s
        keys = np.array(s['brows'], float)
        keys[:, 1] += s['brow_lift'][0 if side > 0 else 1] * np.linspace(0.35, 1, len(keys)) + np.array(s['brow_add'][0 if side > 0 else 1])
        begin, end = s['brow_gap']
        if side > 0 and end > begin and part is None:  # her left one was singed
            return self.brow(side, 6, (0, begin)) + self.brow(side, 6, (end, 1))
        t = np.linspace(*(part or (0, 1)), n) * (len(keys) - 1)
        line = np.column_stack([np.interp(t, np.arange(len(keys)), keys[:, i]) for i in range(3)])
        line[1:-1] = line[1:-1] * 0.5 + (line[:-2] + line[2:]) * 0.25
        if part:
            line[-1 if part[0] == 0 else 0, 2] *= 0.35
        rows = []
        for a, lift in ((-1, 0.0), (-0.75, 0.009), (0.55, 0.011), (1, 0.0)):
            ring = np.column_stack([line[:, 0], np.full(n, -0.6), line[:, 1] + a * line[:, 2]])
            at = first(self.face, ring, vec(0, 1, 0), 0.6)
            way = slopes(self.face, at)
            rows.append(at + way / np.linalg.norm(way, axis=1, keepdims=True) * (lift - 0.004 * (lift == 0)))
        rows = np.array(rows).transpose(1, 0, 2) * vec(side, 1, 1)
        quads = np.array([(i * 4 + j, i * 4 + (j + 1) % 4, (i + 1) * 4 + (j + 1) % 4, (i + 1) * 4 + j) for i in range(n - 1) for j in range(4)])
        ends = np.array([(0, 1, 2), (0, 2, 3), ((n - 1) * 4, (n - 1) * 4 + 2, (n - 1) * 4 + 1), ((n - 1) * 4, (n - 1) * 4 + 3, (n - 1) * 4 + 2)])
        triangles = np.vstack([quads[:, [0, 2, 1]], quads[:, [0, 3, 2]], ends])
        triangles = triangles if side > 0 else triangles[:, ::-1]
        places = rows.reshape(-1, 3)
        return [(places, triangles, smoothed(places, triangles), np.full(len(triangles), 'brow'))]

    def marks(self, lines, matter, lift=0.003):
        """Thin marks that lie on the skin: scars, soot, freckles. Each line is given as (x, z, half its width)."""
        out = []
        for line in lines:
            line = np.array(line, float)
            n = max(len(line) * 3 - 2, 4)
            t = np.linspace(0, len(line) - 1, n)
            x, z, r = (np.interp(t, np.arange(len(line)), line[:, i]) for i in range(3))
            ahead = np.gradient(np.column_stack([x, z]), axis=0)
            ahead /= np.maximum(np.linalg.norm(ahead, axis=1, keepdims=True), 1e-9)
            rows = []
            for a in (-1, 0, 1):
                at = first(self.face, np.column_stack([x - a * r * ahead[:, 1], np.full(n, -0.6), z + a * r * ahead[:, 0]]), vec(0, 1, 0), 0.8)
                way = slopes(self.face, at)
                rows.append(at + way / np.linalg.norm(way, axis=1, keepdims=True) * lift)
            quads = np.array([(i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j) for i in range(2) for j in range(n - 1)])
            triangles = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
            places = np.array(rows).reshape(-1, 3)
            normal = slopes(self.face, places)
            out.append((places, triangles, normal / np.linalg.norm(normal, axis=1, keepdims=True), np.full(len(triangles), matter)))
        return out

    def lashes(self, side):
        """The dark upper edge of the eye: a lip of its own, thicker to the temple, and drawn out there."""
        flip = vec(side, 1, 1)
        us = np.concatenate([np.linspace(-1, 1, 15), 1 + min(self.s['lashes'], 1.2) * vec(0.13, 0.24)])
        rows = []
        for u in us:
            up, _ = self.opening(np.array([min(u, 1.0)]))
            t = (min(u, 1) + 1) / 2
            thick = 0.03 + (0.02 + 0.13 * t ** 0.9) * self.s['lashes']
            thick *= 1.0 if u <= 1 else max(1 - (u - 1) / 0.25 / min(self.s['lashes'], 1.2), 0.04)
            x, z = u * self.WIDE, up[0] + (0.10 * (u - 1) / 0.12 if u > 1 else 0)
            ring = []
            for a, b in ((0.0, 1.03), (0.0, 0.05), (0.55, 0.13), (1.0, 0.06), (1.0, 1.03)):
                w = z - 0.02 + thick * a
                b = b if b > 1 else 1 + self.s['lid'] / 0.12 * (1 + 0.55 * min(max(w * 1.6, 0), 1)) + b  # it lies on the lid, however thick that is
                y = math.sqrt(max(1 - min(x * x + w * w, 0.93), 0.0)) if u <= 1 else math.sqrt(max(1 - min(self.WIDE ** 2 + up[0] ** 2, 0.93), 0)) * (1 - 0.5 * (u - 1))
                d = vec(x, y, w)
                ring.append(d / max(np.linalg.norm(d), 1e-9) * b if u <= 1 else vec(x, y * b, w) * (b / 1.12) ** 0.0)
            rows.append(self.from_eye(np.array(ring)) * flip)
        rows = np.array(rows)
        n = len(rows)
        quads = np.array([(i * 5 + j, i * 5 + (j + 1) % 5, (i + 1) * 5 + (j + 1) % 5, (i + 1) * 5 + j) for i in range(n - 1) for j in range(5)])
        triangles = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
        triangles = triangles if side < 0 else triangles[:, ::-1]
        places = rows.reshape(-1, 3)
        away = places - rows.mean(axis=1, keepdims=True).repeat(5, 1).reshape(-1, 3)
        return [(places, triangles, away / np.maximum(np.linalg.norm(away, axis=1, keepdims=True), 1e-9), np.full(len(triangles), 'line'))]


TILT = np.array([[1, 0, 0], [0, math.cos(0.2), -math.sin(0.2)], [0, math.sin(0.2), math.cos(0.2)]])
MATTERS = {'lip line': (96, 38, 42), 'teeth': (250, 242, 228), 'mouth': (92, 30, 36), 'tongue in mouth': (214, 96, 88), 'brow': (52, 36, 40), 'skin': (226, 170, 132), 'lip': (190, 96, 86), 'white': (238, 234, 226), 'iris': (96, 150, 120), 'iris dark': (36, 62, 58), 'iris light': (150, 196, 160), 'pupil': (18, 16, 22), 'glint': (255, 255, 255, 0, True), 'line': (28, 20, 26), 'cloth': (70, 78, 96), 'boot': (92, 62, 44), 'hair': (40, 34, 44), 'streak': (232, 226, 214), 'ember': (240, 120, 30), 'spark': (255, 170, 60, 0, True), 'scar': (206, 140, 104), 'band': (214, 98, 34)}


def build(pose='stand', shape=HER, each=0.012):
    from cut import Cut
    cut = Cut(MATTERS)
    Head(**shape).into(cut, (0, 0, 0), np.eye(3), 8.0, each)
    return cut


def kept(pieces, path):
    """For clay.py."""
    names = list(MATTERS) + sorted({str(n) for p in pieces for n in p[3]} - set(MATTERS))
    starts = np.cumsum([0] + [len(p[0]) for p in pieces])
    np.savez(path, places=np.vstack([p[0] for p in pieces]), triangles=np.vstack([p[1] + s for p, s in zip(pieces, starts)]), normals=np.vstack([p[2] for p in pieces]),
             matter=np.concatenate([[names.index(n) for n in p[3]] for p in pieces]), names=np.array(names), colours=np.array([MATTERS.get(n, (128, 128, 128))[:3] for n in names]))


if __name__ == '__main__':
    import sys
    kept(Head(**(HIM if 'him' in sys.argv else HER)).pieces(0.011), sys.argv[1])
