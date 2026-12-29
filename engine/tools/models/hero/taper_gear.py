"""What Taper carries, each a part of its own: her knife, its sheath, and (earned later in the game) four shields.

The knife is made as Japanese smiths make them, and as long as a sword: one even taper from the heel to an angled point, the back black from the forge with the dents of the hammer, the edge
polished, and between them the line of the temper, which looks like a row of small flames. Eight-sided wood, a collar of horn, no guard, a cord that flies behind every blow.
It is put away most of the time (.claude/skills/characters/references/this-game.md): the sheath of plain wood is where a blow begins, so drawing and striking are one."""
import math

import numpy as np

from sculpt import painted, skin
from ways import between, frame, unit, vec

MATTERS = {
    'forged': (60, 58, 68, .4), 'forged2': (88, 86, 98, .5), 'forged3': (44, 42, 52, .3), 'bevel': (168, 182, 198, .9), 'temper': (242, 246, 250, .9), 'ridge': (120, 130, 146, .8), 'spine': (92, 92, 104, .5),
    'ho': (226, 192, 140), 'ho2': (198, 158, 108), 'horn': (46, 38, 46, .5), 'saya': (98, 72, 62), 'saya2': (70, 50, 48), 'saya3': (116, 86, 70), 'grain': (76, 54, 50), 'rubbed': (168, 124, 86), 'cord': (232, 104, 30), 'cord2': (178, 72, 24),
    # Six stages of the knife: K1 ground bright, K2 blue, K3 green in layers, K4 copper in layers, K5 white with gold
    'K1 flat': (150, 160, 176, .8), 'K1 dent': (200, 210, 222, .9), 'K1 dark': (112, 120, 138, .7), 'K1 bevel': (188, 200, 214, .9), 'K1 ridge': (222, 230, 238, .9), 'K1 spine': (128, 134, 150, .7), 'K1 collar': (206, 156, 74, .7),
    'K2 flat': (92, 134, 188, .8), 'K2 dent': (150, 192, 232, .9), 'K2 dark': (62, 96, 152, .7), 'K2 bevel': (176, 208, 238, .9), 'K2 ridge': (222, 238, 250, .9), 'K2 spine': (66, 90, 138, .7), 'K2 collar': (196, 206, 218, .8),
    'K3 flat': (44, 96, 84, .7), 'K3 dent': (118, 186, 150, .8), 'K3 dark': (26, 62, 62, .6), 'K3 bevel': (176, 218, 200, .9), 'K3 ridge': (210, 240, 220, .9), 'K3 spine': (30, 66, 64, .6), 'K3 collar': (70, 128, 108, .7), 'K3 wood': (96, 70, 58), 'K3 wood2': (72, 52, 46),
    'K4 flat': (132, 44, 38, .7), 'K4 dent': (232, 134, 78, .8), 'K4 dark': (78, 26, 34, .6), 'K4 bevel': (222, 200, 194, .9), 'K4 ridge': (250, 206, 164, .9), 'K4 spine': (92, 32, 36, .6), 'K4 collar': (214, 122, 70, .8), 'K4 wood': (112, 36, 40, .4), 'K4 wood2': (82, 26, 34, .4),
    'K5 flat': (226, 228, 236, .9), 'K5 dent': (246, 192, 82, .9), 'K5 dark': (184, 190, 206, .9), 'K5 bevel': (242, 246, 252, .9), 'K5 ridge': (242, 186, 74, .9), 'K5 spine': (236, 182, 76, .9), 'K5 collar': (244, 190, 80, .9), 'K5 wood': (240, 230, 212), 'K5 wood2': (212, 196, 172),
    'K5 temper': (255, 222, 128, 0, .55),
    'lacquer': (74, 34, 40, .5), 'lacquer2': (112, 52, 46, .6), 'string': (238, 226, 200),
    'oak': (164, 112, 68), 'oak2': (132, 86, 54), 'oak3': (186, 134, 84), 'hoop': (98, 98, 106, .5), 'gap': (58, 38, 34),
    'enamel': (52, 78, 130, .5), 'enamel2': (74, 104, 162, .5), 'chip': (120, 104, 98),
    'silver': (176, 194, 210, .9), 'silver glow': (228, 238, 246, .9), 'silver soot': (112, 128, 150, .7), 'silver seam': (92, 104, 124, .6), 'lens': (150, 206, 232, .9), 'lens2': (232, 248, 255, 0, .6)}


def bent(points, count=40):
    """A closed outline on smooth lines. Places given twice stay sharp."""
    points = [vec(*p) for p in points]
    out, piece = [], [points[0]]
    for p in points[1:] + [points[0]]:
        if len(piece) and np.allclose(p, piece[-1]):
            out.append(piece)
            piece = [p]
        else:
            piece.append(p)
    out.append(piece)
    line = np.vstack([between(q, max(int(count * len(q) / len(points)), 2))[:-1] if len(q) > 1 else q for q in out])
    return [tuple(q) for q in line]


def inside(outline, by):
    """The same outline, smaller all around."""
    p = np.asarray(outline, float)
    before, after = p - np.roll(p, 1, axis=0), np.roll(p, -1, axis=0) - p
    turned = np.sign(np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]))
    way = lambda d: np.stack([-d[:, 1], d[:, 0]], axis=1) / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    n = way(before) + way(after)
    n /= np.maximum((n * way(after)).sum(axis=1, keepdims=True), .62)
    return p + n * turned * by


# Her knife from the side: the back from the collar to the corner of the point, the point, the edge back to the heel
BACK, POINT = [(.58, 2.6), (.70, 5.6), (.74, 9.4), (.70, 12.0)], (-1.14, 15.6)
EDGE = [(-2.06, 3.5), (-1.98, 6.4), (-1.72, 9.8), (-1.42, 13.4), POINT]
HEEL = [(-1.82, 3.0), (-.60, 3.0), (-.50, 2.6)]
RIDGE = .44  # how far from the back towards the edge the black skin of the forge reaches


def places(at, way, back):
    """`at`: the middle of the grip, `way`: to the point, `back`: where the back of the blade looks. x from the edge to the back, y to the point."""
    z = unit(way)
    across = unit(np.asarray(back, float) - z * (np.asarray(back, float) @ z))
    ways, at = np.stack([across, z, np.cross(across, z)], axis=1), np.asarray(at, float)
    return (lambda x, y, d=0: at + ways @ vec(x, y, d)), at, ways


STAGES = ('forged', 'ground', 'high waves', 'layers', 'layers', 'flames')
"""One blade of hers after the other, each made in a way of its own, so that one reads from afar how far she has come. Black from the forge; ground bright, with the dents of the hammer; blue, with the
temper in high waves; dark and light steel in layers, green; the same with copper; and white, with a row of small golden flames and a temper that glows."""


def names_of(stage):
    """The colours of a stage."""
    if not stage:
        return dict(flat='forged', dent='forged2', dark='forged3', bevel='bevel', ridge='ridge', spine='spine', collar='horn', wood='ho', wood2='ho2', temper='temper')
    own = {part: f'K{stage} {part}' for part in ('flat', 'dent', 'dark', 'bevel', 'ridge', 'spine', 'collar')}
    return dict(own, **{part: f'K{stage} {part}' if f'K{stage} {part}' in MATTERS else name for part, name in (('wood', 'ho'), ('wood2', 'ho2'), ('temper', 'temper'))})


def knife(cut, at, way, back, drawn=True, wind=(0, 0, 0), size=1.0, stage=0):
    m, kind = names_of(stage), STAGES[stage]
    there_, at, ways = places(at, way, back)
    there = lambda x, y, d=0: there_(x * size, y * size, d * size)
    eight = lambda r, y, e=.82: np.array([there(math.cos(a) * r, y, math.sin(a) * r * e) for a in np.linspace(0, 2 * math.pi, 9)[:-1] + math.pi / 8])
    cut.begin('grip')
    cut.loft([eight(.66, -2.6), eight(.58, -.4), eight(.55, 1.8)], lambda i, j: m['wood'] if j % 2 else m['wood2'])
    cut.begin('collar')
    cut.loft([eight(.60, 1.8), eight(.59, 2.7)], m['collar'])
    cut.begin('butt')
    cut.loft([eight(.56, -3.0), eight(.71, -2.86), eight(.69, -2.55)], m['collar'])
    cut.begin('cord')
    blow = np.asarray(wind, float)
    hang = [there(0, -2.9), there(0, -3.25) + vec(0, 0, -.12)]
    for i, (k, w_) in enumerate(((.7, .06), (.8, -.08), (.8, .05)) if not drawn else ((.9, .12), (1.0, -.16), (1.1, .14))):
        hang.append(hang[-1] + unit(vec(w_, w_ * .6, -1) + blow * (.5 + .2 * i)) * k)
    cut.tube(between(hang, 18), np.linspace(.18, .15, 18), 'cord', 8)
    end = unit(hang[-1] - hang[-2])
    cut.tube([hang[-1] - end * .1, hang[-1] + end * .35, hang[-1] + end * 1.5], (.19, .40, .30), lambda i: 'cord2' if i < 1 else 'cord', 9)
    if not drawn:
        return
    back_ = np.array(between([vec(x, y, 0) for x, y in BACK], 40))[:, :2]
    edge = np.array(between([vec(x, y, 0) for x, y in EDGE], 60))[:, :2]
    width = lambda y: (np.interp(y, list(back_[:, 1]) + [POINT[1]], list(back_[:, 0]) + [POINT[0]]), np.interp(y, edge[:, 1], edge[:, 0]))
    cut.begin('blade')
    cut.slab([(x * size, y * size) for x, y in list(back_) + [POINT] + list(edge[::-1][1:]) + HEEL], .36 * size, ways, at, m['bevel'], m['spine'])
    ys = np.linspace(3.02, back_[-1, 1] - .12, 40)
    ridge = [(b + (e - b) * RIDGE * (1 - .10 * (y - 3) / 12), y) for y in ys for b, e in [width(y)]]
    for s in (1, -1):
        cut.begin('skin')
        cut.plane([there(x, y, s * .195) for x, y in [(width(y)[0] - .03, y) for y in ys] + ridge[::-1]], m['flat'])
        cut.begin('dents')
        on = lambda y, x: width(y)[0] + (width(y)[1] - width(y)[0]) * RIDGE * x  # 0 at the back, 1 at the ridge
        if kind in ('forged', 'ground'):  # the hammer
            for i in range(12):
                y = 3.8 + i * .66
                x = on(y, .30 + .36 * (i % 2))
                cut.plane([there(x + math.cos(a) * .19, y + math.sin(a) * .27, s * .21) for a in np.linspace(0, 2 * math.pi, 11)[:-1]], m['dent'] if i % 3 else m['dark'])
        elif kind == 'high waves':  # one long line of water
            line = np.linspace(3.3, 12.6, 70)
            wave = lambda y: .46 + .24 * math.sin(y * 2.1)
            cut.plane([there(on(y, wave(y) + .11), y, s * .21) for y in line] + [there(on(y, wave(y) - .11), y, s * .21) for y in line[::-1]], m['dent'])
            cut.plane([there(on(y, .14), y, s * .21) for y in line] + [there(on(y, .02), y, s * .21) for y in line[::-1]], m['dark'])
        elif kind == 'layers':  # steel folded many times
            for i in range(9):
                y0 = 3.5 + i * 1.08
                line = np.linspace(0, 1, 16)
                rise = lambda x: y0 + .95 * x + .34 * math.sin(x * 5.2 + i * 1.7)
                cut.plane([there(on(rise(x), .06 + .90 * x), rise(x), s * .21) for x in line] + [there(on(rise(x) + .34, .06 + .90 * x), rise(x) + .34, s * .21) for x in line[::-1]], m['dent'] if i % 2 else m['dark'])
        else:  # a row of flames
            flame = [(0, .62), (.17, .18), (.24, -.12), (.13, -.36), (-.13, -.36), (-.22, -.10), (-.10, .10)]
            for i in range(8):
                y, large = 3.9 + i * 1.05, 1.0 - .05 * i
                cut.plane([there(on(y, .52) + dx * large, y + dy * large, s * .21) for dx, dy in flame], m['dent'])
        cut.begin('ridge line')
        cut.plane([there(x + d, y, s * .205) for d, part in ((.05, ridge), (-.05, ridge[::-1])) for x, y in part], m['ridge'])
        cut.begin('temper')
        far = np.linspace(3.5, POINT[1] - .35, 90)
        wave = lambda y: .30 + (.34 if kind == 'high waves' else .18) * abs(math.sin(y * 1.35)) ** 1.5 + .07 * abs(math.sin(y * 3.1 + 1))
        cut.plane([there(width(y)[1] + .02, y, s * .20) for y in far] + [there(width(y)[1] + max(width(y)[0] - width(y)[1], .02) * wave(y), y, s * .20) for y in far[::-1]], m['temper'])


def body_of():
    """The outline of the sheath: how the blade is, a little wider, from its mouth on."""
    line = [BACK[0]] + list(np.array(between([vec(x, y, 0) for x, y in BACK], 14))[1:, :2]) + [POINT] + list(np.array(between([vec(x, y, 0) for x, y in EDGE], 20))[::-1][1:, :2]) + HEEL[:1]
    body = [tuple(p) for p in inside(np.array(line), -.24) if p[1] > 3.3]
    return sorted([p for p in body if p[0] > -.5 and p[1] < 12.4], key=lambda p: p[1]) + [p for p in body if p[1] >= 12.4] + sorted([p for p in body if p[0] <= -.5 and p[1] < 12.4], key=lambda p: -p[1])


def sides(y):
    """Where its two edges are so far from the middle of the grip."""
    return tuple(np.interp(y, *np.array(sorted((q[1], q[0]) for q in body_of() if (q[0] > -.5) == right or q[1] >= 12.4)).T) for right in (False, True))


def saya(cut, mouth, way, back, size=1.0):
    """Two halves of cedar, charred black outside so that it lasts, rubbed bare where she takes hold of it, held by a cord. `mouth`: where the knife goes in. The knife that is in it has the middle of its grip 2.9 before the mouth."""
    there_, at, ways = places(np.asarray(mouth, float) - unit(way) * 2.9 * size, way, back)
    there, body = lambda x, y, d=0: there_(x * size, y * size, d * size), body_of()
    outline = [(body[0][0], 2.9)] + body + [(body[-1][0], 2.9)]
    cut.begin('saya')
    cut.slab([(x * size, y * size) for x, y in outline], .92 * size, ways, at, 'saya', 'saya2')
    for s in (1, -1):
        small = [p for p in inside(np.array(outline), .30)]
        cut.plane([there(x, y, s * .475) for x, y in small], 'saya3' if s > 0 else 'saya')
    for s in (1, -1):
        cut.begin('saya marks')
        for x_, a, b, wide in ((.22, 5.9, 11.6, .07), (.40, 6.6, 13.2, .09), (.58, 5.8, 10.2, .08), (.76, 7.4, 12.0, .07), (.33, 12.3, 14.2, .06)):  # the grain that the fire brings out
            ys = np.linspace(a, b, 14)
            mid = [l + (h - l) * (x_ + .02 * math.sin(y * 1.3 + 9 * x_)) for y in ys for l, h in [sides(y)]]
            thin = np.sin(np.linspace(0, math.pi, 14)) * wide
            cut.plane([there(x + d, y, s * .487) for x, y, d in zip(mid, ys, thin)] + [there(x - d, y, s * .487) for x, y, d in list(zip(mid, ys, thin))[::-1]], 'grain')
        l, h = sides(3.6)
        cut.plane([there(x, y, s * .485) for x, y in ((l + .25, 3.3), (h - .25, 3.3), (h - .3, 4.0), ((l + h) / 2 + .3, 4.25), ((l + h) / 2 - .4, 3.95), (l + .3, 4.2))], 'rubbed')
    cut.begin('mouth')
    low, high = body[-1][0], body[0][0]
    cut.box(there((low + high) / 2, 3.12), tuple(size * v for v in ((high - low) / 2 + .07, .22, .54)), ways, 'horn', cut=.2 * size)
    cut.begin('bound')  # the cord with which it is tied to her belt
    for i, y in enumerate((5.0, 5.4, 5.8)):
        l, h = (np.interp(y, [p[1] for p in sorted(part, key=lambda p: p[1])], [p[0] for p in sorted(part, key=lambda p: p[1])]) for part in ([p for p in body if p[0] < -.5], [p for p in body if p[0] > -.5]))
        ring = [there((l + h) / 2 + math.copysign(abs(math.cos(a)) ** .35, math.cos(a)) * ((h - l) / 2 + .10), y + .05 * math.sin(a), math.copysign(abs(math.sin(a)) ** .35, math.sin(a)) * .56) for a in np.linspace(0, 2 * math.pi, 33)]
        cut.tube(ring, .17, 'cord' if i % 2 == 0 else 'cord2', 7, ends=False)
    return there


# Her bow is made as the knife is: a long limb above the hand and a short one below, dark lacquer, bound with cord. x: to where it shoots, z: up along it, from her hand
STAVE = ((-2.55, -4.7), (-1.75, -4.3), (-.75, -3.0), (-.12, -1.4), (0, 0), (.10, 1.7), (.05, 3.8), (-.55, 5.9), (-1.75, 7.6), (-2.85, 8.4))
NOCK = (-2.68, 0, .75)  # where an arrow lies on its string


def bow(cut, at, ways):
    """`ways`: to where it shoots, to its side, and up."""
    there = lambda x, z, y=0: np.asarray(at, float) + ways @ vec(x, y, z)
    line = np.array(between([vec(x, 0, z) for x, z in STAVE], 44))
    long = np.linspace(0, 1, 44)
    cut.begin('stave')
    cut.tube([there(q[0], q[2]) for q in line], .13 + .21 * np.sin(np.pi * long) ** .6, lambda i: 'lacquer2' if i % 11 in (4, 5) else 'lacquer', 8, flat=1.25)
    for i, k in enumerate((5, 11, 14, 17, 24, 32, 39)):  # bound, close together where the hand is
        q, along = line[k], line[k + 1] - line[k - 1]
        cut.begin(f'binding{i}')
        cut.tube([there(*(q + unit(along) * d)[[0, 2]]) for d in (-.22, 0, .22)], np.array((.40, .44, .40)) * (1 if 8 < k < 30 else .8), 'cord' if i % 2 else 'cord2', 8)


def string(cut, at, ways):
    there = lambda q: np.asarray(at, float) + ways @ vec(*q)
    for i, (x, z) in enumerate((STAVE[0], STAVE[-1])):
        cut.begin(f'string{i}')
        cut.tube([there((x, 0, z)), there(NOCK)], .085, 'string', 5)


def flame(cut, at):
    """It burns at the end of her wick while her lamp is lit."""
    cut.begin('flame')
    turns = np.linspace(0, 2 * math.pi, 9)[:-1]
    cut.lathe([[np.asarray(at, float) + vec(math.cos(a) * r, math.sin(a) * r, z) for a in turns] for z, r in ((-.32, .01), (-.12, .34), (.22, .52), (.66, .44), (1.12, .24), (1.62, .10), (2.0, .01))], 'flame')


def shield(cut, at, way, up, level, wind=(0, 0, 0)):
    """Found, earned, made by herself: the lid of a barrel, the sign of the lamplighters, the mirror of a street lamp, the same in gold with the light still in it."""
    ways, at = frame(way, up), np.asarray(at, dtype=np.float64)
    [lid, sign, mirror, lamp][level](cut, at, ways, wind)


def hold(cut, at, ways, size, back='belt'):
    circle = lambda r, z, n=40: [at + ways @ vec(math.cos(a) * r, math.sin(a) * r, z) for a in np.linspace(0, 2 * math.pi, n + 1)[:-1]]
    cut.begin('back')
    cut.lathe([circle(size, -.02), circle(size * .72, -.34), circle(size * .38, -.62), circle(.02, -.66)], back)


def lid(cut, at, ways, wind):
    r0 = 3.25

    def shape(q):
        x, y, z = q.T
        gap = np.min([np.abs(x - c) for c in (-1.62, -.10, 1.55)], axis=0)
        r = np.hypot(x, y)
        plank = np.floor((np.digitize(x, (-1.62, -.10, 1.55)))) * .05
        return np.maximum(np.maximum(r - r0, np.abs(z - .02 - plank * .5) - .22), .10 - gap - .35 * np.maximum(.24 - z, 0))

    def colours(q, way):
        x, y, z = q.T
        plank = np.digitize(x, (-1.62, -.10, 1.55))
        name = np.array(['oak', 'oak3', 'oak', 'oak2'])[plank].astype('<U10')
        grain = np.sin(x * 9 + np.sin(y * 1.3 + plank * 2) * 1.2) + .4 * np.sin(y * .9 + plank)
        name[grain > 1.12] = 'oak2'
        name[np.min([np.abs(x - c) for c in (-1.62, -.10, 1.55)], axis=0) < .13] = 'gap'
        return name

    def made():
        places, triangles, normals = skin(shape, (-3.6, -3.6, -.5), (3.6, 3.6, .6), .08)
        places, triangles, normals, names = painted(places, triangles, normals, colours, 2)
        return [(at + places @ ways.T, triangles, normals @ ways.T, names)]
    cut.begin('shield')
    cut.later.append((cut.part, made))
    circle = lambda r, z, n=60: [at + ways @ vec(math.cos(a) * r, math.sin(a) * r, z) for a in np.linspace(0, 2 * math.pi, n + 1)[:-1]]
    cut.begin('rim')
    cut.lathe([circle(r0 - .06, .30), circle(r0 + .16, .32), circle(r0 + .20, 0), circle(r0 + .16, -.30), circle(r0 - .06, -.28)], 'hoop')
    cut.begin('batten')
    cut.box(at + ways @ vec(0, .15, .34), (2.62, .46, .16), ways, 'oak2', cut=.12)
    cut.begin('nails')
    for x in (-2.2, -.85, .72, 2.2):
        for y in (.32, -.04):
            q = at + ways @ vec(x, y, .50)
            cut.lathe([[q + ways @ vec(math.cos(b) * r, math.sin(b) * r, d) for b in np.linspace(0, 2 * math.pi, 9)[:-1]] for r, d in ((.15, -.05), (.14, .06), (.01, .10))], 'iron')
    hold(cut, at + ways @ vec(0, 0, -.2), ways, 2.6, 'oak2')


def flame_sign(cut, at, ways, size, z, matter):
    line = bent([(.02, 1.45), (.02, 1.45), (.30, .92), (.66, .42), (.86, -.16), (.62, -.74), (0, -1.0), (-.62, -.74), (-.86, -.14), (-.66, .30), (-.62, .80), (-.62, .80), (-.36, .56), (-.18, .84)], 46)
    cut.slab(np.array(line) * size, .16, ways, at + ways[:, 2] * z, matter, 'brass2')


def sign(cut, at, ways, wind):
    corner = lambda r, z: [at + ways @ vec(math.sin(a) * r * .97, math.cos(a) * r * 1.06, z) for a in np.linspace(0, 2 * math.pi, 7)[:-1]]
    flat = lambda r: [(math.sin(a) * r * .97, math.cos(a) * r * 1.06) for a in np.linspace(0, 2 * math.pi, 7)[:-1]][::-1]
    cut.begin('shield')
    cut.slab(np.array(flat(3.35)), .34, ways, at, 'enamel', 'iron')
    cut.plane([at + ways @ vec(x, y, .185) for x, y in flat(2.55)], 'enamel2')
    for x, y, r, k in ((1.9, 1.5, .34, 1.4), (-2.2, -.9, .26, .8), (.6, -2.5, .30, .6)):  # knocked off
        cut.plane([at + ways @ vec(x + math.cos(a) * r * k, y + math.sin(a) * r * (1 + .3 * math.sin(3 * a)), .20) for a in np.linspace(0, 2 * math.pi, 11)[:-1]], 'chip')
    cut.begin('rim')
    ring = lambda r, z: [p for a, b in zip(corner(r, z), np.roll(corner(r, z), -1, axis=0)) for p in (a + (b - a) * .06, a + (b - a) * .94)]
    cut.lathe([ring(3.20, .16), ring(3.24, .40), ring(3.62, .40), ring(3.70, .10), ring(3.62, -.22), ring(3.20, -.2)], 'brass')
    cut.begin('sign')
    flame_sign(cut, at, ways, 1.24, .28, 'gold')
    cut.begin('sign2')
    flame_sign(cut, at + ways @ vec(0, -.36, 0), ways, .62, .40, 'enamel')
    hold(cut, at + ways @ vec(0, 0, -.16), ways, 2.7)


def reflector(cut, at, ways, names, rivet, rim, boss):
    """Eight plates beaten flat and soldered into a bowl, no two alike, dented where it once fell."""
    there = lambda x, y, z: at + ways @ vec(x, y, z)
    turns = np.linspace(0, 2 * math.pi, 97)[:-1]

    def ring(much, out):
        row = []
        for a in turns:
            dent = .13 * math.exp(-((a - .95) / .26) ** 2)
            r = 3.70 * much * (1 - dent * much)
            row.append(there(math.cos(a) * r, math.sin(a) * r * 1.08, out - dent * 1.6 * much))
        return row
    plates = [(math.radians(45 * i + 12 + e), .50 + h, d) for i, (e, h, d) in enumerate(((0, .02, 0), (5, -.05, .05), (-4, .04, -.04), (3, -.02, .06), (-3, .05, 0), (5, -.04, -.05), (-5, .02, .05), (2, -.03, -.02)))]

    def bowl(q):
        x, y, z = q[:, 0], q[:, 1] / 1.08, q[:, 2]
        r, a = np.hypot(x, y), np.arctan2(y, x)
        dent = .13 * np.exp(-((a - .95) / .26) ** 2) * np.minimum(r / 3.7, 1.1)
        x, y, z = x / (1 - dent), y / (1 - dent), z + dent * 1.6
        high = np.sort([h * (x * math.cos(c) + y * math.sin(c)) - 1.36 + d for c, h, d in plates], axis=0)
        return x, y, z, r / (1 - dent), high

    def dish(q):
        x, y, z, r, high = bowl(q)
        return np.maximum((np.abs(z - np.maximum(high[-1], -.62)) - .10) * .88, r - 3.52)

    def made():
        places, triangles, normals = skin(dish, (-3.9, -4.1, -1.1), (3.9, 4.1, .9), .075)
        places, triangles, normals, found = painted(places, triangles, normals, lambda q, way: names(*bowl(q)), 2)
        return [(at + places @ ways.T, triangles, normals @ ways.T, found)]
    cut.begin('shield')
    cut.later.append((cut.part, made))
    cut.begin('rivets')
    for i in range(8):
        a = math.radians(45 * i + 34)
        q = there(math.cos(a) * 3.12, math.sin(a) * 3.12 * 1.08, .16)
        cut.lathe([[q + ways @ vec(math.cos(b) * r, math.sin(b) * r, d) for b in np.linspace(0, 2 * math.pi, 11)[:-1]] for r, d in ((.17, -.1), (.17, .06), (.10, .14), (.01, .15))], rivet)
    cut.begin('rim')
    cut.lathe([ring(.925, .05), ring(.94, .50), ring(.99, .60), ring(1.05, .50), ring(1.07, .28), ring(1.03, .06), ring(.96, .02)], lambda i, j: rim[0] if i == 0 else rim[1])
    cut.begin('back')
    cut.lathe([ring(.99, .06), ring(.74, -.40), ring(.38, -.92), ring(.02, -.98)], 'belt')
    circle = lambda r, z, n=40: [there(math.cos(a) * r, math.sin(a) * r * 1.08, z) for a in np.linspace(0, 2 * math.pi, n + 1)[:-1]]
    cut.begin('lamp ring')
    cut.lathe([circle(1.24, -.66), circle(1.52, -.60), circle(1.60, -.36), circle(1.50, -.14), circle(1.28, -.10)], rim[1])
    boss(circle, there)


def uneven(x, y, k=1.0):
    return np.sin(k * x * 1.7 + 2.0 * np.sin(k * y * .9)) * .6 + np.sin(k * y * 2.3 + 1.4 * np.sin(k * x * 1.1 + 1)) * .4


def mirror(cut, at, ways, wind):
    def names(x, y, z, r, high):
        name = np.full(len(x), 'silver', '<U12')
        n = uneven(x * 1.3, y * 1.3)
        across = (x * .82 + y * .57) + .10 * n
        name[(np.abs(across - .9) < .46) | (np.abs(across + 1.7) < .20)] = 'silver glow'  # what it shows: two bright bands from edge to edge
        name[(across < -2.2 + .1 * n)] = 'silver soot'
        name[high[-1] - high[-2] < .050] = 'silver seam'
        name[r < 1.95] = 'silver seam'
        return name

    def boss(circle, there):
        cut.begin('glass')
        bulge = lambda r: -.16 + 1.02 * math.sqrt(max(1 - (r / 1.36) ** 2, 0))
        cut.lathe([circle(r, bulge(r)) for r in (1.34, 1.22, 1.02, .74, .40, .01)], 'lens')
        cut.begin('shine')
        cut.plane([there(x, y, bulge(math.hypot(x, y)) + .04) for x, y in bent([(-.72, .10), (-.62, .50), (-.24, .78), (-.18, .56), (-.46, .34), (-.54, .06)], 18)], 'lens2')
    reflector(cut, at, ways, names, 'iron', ('silver glow', 'silver'), boss)


def lamp(cut, at, ways, wind):
    """With the light still burning in its middle, under thick glass and two bars: what it throws ahead of her is what she sees by."""
    def names(x, y, z, r, high):
        name = np.full(len(x), 'mirror', '<U10')
        n = uneven(x * 1.3, y * 1.3)
        name[high[-1] - high[-2] < .050] = 'solder'
        sooty = np.abs(x + .16 * n + .10 * y) - np.interp(y, (0, 1.4, 2.4, 3.2, 3.7), (1.5, 1.25, 1.0, .55, .1)) - .16 * n
        name[(sooty < 0) & (y > 0)] = 'soot'  # above the flame
        name[(r < 2.62 + .16 * n + .10 * np.cos(8 * np.arctan2(y, x) + 1)) & (name == 'mirror')] = 'glow'
        name[r < 2.10 + .05 * n] = 'recess'
        return name

    def boss(circle, there):
        cut.begin('glass')  # it bulges, and the flame in it burns upwards however she holds it
        bulge = lambda r: -.16 + 1.02 * math.sqrt(max(1 - (r / 1.36) ** 2, 0))
        cut.lathe([circle(r, bulge(r)) for r in (1.34, 1.22, 1.02, .74, .40, .01)], 'glass')
        cut.begin('flame')
        rise = ways.T @ (vec(0, 0, 1) + np.asarray(wind, float) * .10)
        lean = math.atan2(-rise[0], rise[1])
        c, s = math.cos(lean), math.sin(lean)
        for much, lift, matter in ((1.0, .05, 'flame'), (.55, .09, 'warm')):
            outline = bent([(.22, 1.16), (.22, 1.16), (.34, .62), (.60, .12), (.70, -.34), (.46, -.78), (0, -.94), (-.50, -.78), (-.70, -.32), (-.62, .10), (-.60, .52), (-.60, .52), (-.40, .34), (-.24, .26), (-.10, .62)], 46)
            rows = []
            for k in (.999, .72, .40, .01):
                row = []
                for x, y in outline:
                    x, y = x * much * k, (y + .18) * much * k - .18 - (1 - much) * .42
                    x, y = c * x - s * y, s * x + c * y
                    row.append(there(x, y * 1.08, bulge(math.hypot(x, y)) + lift))
                rows.append(row)
            cut.lathe(rows, matter)
        cut.begin('bars')
        for x in (-1.02, 1.02):
            cut.tube([there(x * (.86 + .14 * (1 - y * y / 1.8)), y * 1.08, z) for y, z in ((-1.30, -.34), (-1.12, .20), (-.70, .62), (0, .80), (.70, .62), (1.12, .20), (1.30, -.34))], .12, 'iron', 8)
    reflector(cut, at, ways, names, 'brass', ('gold', 'brass'), boss)
