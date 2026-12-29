"""The statue whose eye goes around it (7:2, 7:13, 7:16, 8:18, 8:31, 9:1, 12:12, 12:23, 12:51): a polished ball in a shallow bowl, whose two thick ends run out into horns, on a
stand with bent legs and an egg of the same stone in front of its dark core, on a plinth. All of it is the same from the north. The drawing is a sprite of its own, 16 pixels wide and
32 high. It stands upright: one sees something at the place y, which is 0 at its foot and less behind that, and at the height z in its row 32 + 0.829 y - 0.559 z.

  blender -b --factory-startup -t 4 -P engine/tools/models/watcher.py -- [OUT_FOLDER]
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from sculpture import *  # noqa: E402,F403

STONE, SMOOTH, DARK, GEM, RIM, BASE = range(6)

MIDDLE = -5.8
# The plinth: half of its width and depth at each height, how much of its corners is cut off, and its top
PLINTH, CUT, TOP = [(7.5, 5.6, 0.0), (7.5, 5.6, 1.6), (6.95, 5.1, 3.2), (6.8, 4.95, 6.7), (7.2, 5.3, 7.4), (7.2, 5.3, 8.35), (6.1, 4.2, 9.5)], 0.9, 9.5
# The core of the stand, from its foot up to the bowl, and where the legs come out of it
CORE = [(4.35, 3.05, 9.5), (3.75, 2.8, 12.9), (3.6, 2.7, 17.5), (3.57, 2.68, 21.0), (3.5, 2.65, 27.7), (3.0, 2.5, 29.8)]  # straight where the egg lies on it
FAR_CORE = [CORE[0], CORE[2], CORE[3], (3.49, 2.645, 28.7)]
# The bowl: its underside, its rim, and the groove around the ball
# and how much further aside and up each of them is at its two ends
BOWL = [(5.2, 3.8, 31.0, 0.3, -0.9), (6.6, 4.8, 32.5, 0.35, -0.6), (6.75, 4.9, 33.8, 0.25, 0.5), (5.7, 4.6, 34.7, 0.0, 0.7), (3.6, 3.6, 33.2, 0.0, 0.0)]
FAR_BOWL = [(6.7, 4.85, 33.0, 0.35, -0.1), *BOWL[3:]]
BALL, TALL, HIGH = 5.0, 5.8, 37.2  # a little higher than wide, because the eye behind the player sees all heights lower
HORN = [((6.75, 36.6), 0.72, 0.95), ((7.1, 38.1), 0.42, 0.55)]  # its middle aside and up, and half of its size aside and to the viewer
TIP = (7.15, 39.6)
# A leg goes from the shade under the bowl over a knob and a knee down to a foot that is turned out: its middle aside and up, half of its size aside and to the viewer, and
# which way it goes there
LEG = [((5.35, 28.5), 0.75, 0.85, (-0.26, -1)), ((4.75, 25.5), 0.8, 0.9, (0, -1)), ((5.0, 23.1), 1.2, 1.2, (0.34, -1)), ((5.9, 20.1), 1.35, 1.35, (0.05, -1)), ((5.55, 16.9), 1.05, 1.15, (-0.22, -1)),
       ((5.05, 14.0), 0.9, 1.05, (0, -1)), ((5.2, 11.5), 1.1, 1.2, (0.22, -1))]
FAR_LEG = [((4.75, 27.7), 0.75, 0.85, (0, -1)), ((5.8, 20.4), 1.25, 1.15, (0.1, -1)), ((5.1, 14.2), 0.9, 1.0, (0, -1))]
# The outline of the egg on its core: aside and up, and how far the rings within it stand out
EGG, EGG_MIDDLE, EGG_OUT = [(0, 27.1), (1.45, 26.3), (2.2, 24.2), (2.1, 21.8), (1.3, 19.3), (0, 17.6)], 23.1, [(1.0, 0.06), (0.82, 1.05), (0.42, 1.75)]


def there(turn, wide, deep, z):
    """So many degrees around from the front, on an oval"""
    a = math.radians(turn)
    return 0.0 if turn in (0, 180) else wide * math.sin(a), MIDDLE + deep * math.cos(a), z


def stitch(c, form, paint, one, two):
    """The faces between two rings with corners at other places: each is a name and the degrees of its corners."""
    (a, turns), (b, others), i, k = one, two, 0, 0
    while i + 1 < len(turns) or k + 1 < len(others):
        next_a, next_b = turns[i + 1] if i + 1 < len(turns) else 999, others[k + 1] if k + 1 < len(others) else 999
        if abs(next_a - next_b) < 14:
            c.face(form, paint, (f'{a}{i}', f'{a}{i + 1}', f'{b}{k + 1}', f'{b}{k}'))
            i, k = i + 1, k + 1
        elif next_a < next_b:
            c.face(form, paint, (f'{a}{i}', f'{a}{i + 1}', f'{b}{k}'))
            i += 1
        else:
            c.face(form, paint, (f'{a}{i}', f'{b}{k + 1}', f'{b}{k}'))
            k += 1


def statue(fine):
    c = Cage({'ball': lambda p: ball(p, (0, MIDDLE, HIGH), (BALL, BALL, TALL))})
    # The plinth, a square with cut corners. The far one has none.
    levels = PLINTH if fine else [PLINTH[0], PLINTH[-2], PLINTH[-1]]
    for i, (wide, deep, z) in enumerate(levels):
        cut = CUT if i < len(levels) - 1 else 0.7 * CUT
        corners = [(0, deep), (wide - cut, deep), (wide, deep - cut), (wide, cut - deep), (wide - cut, -deep), (0, -deep)] if fine else [(0, deep), (wide, deep), (wide, -deep), (0, -deep)]
        for k, (x, y) in enumerate(corners):
            c.point(f'p{i}_{k}', x, MIDDLE + y, z, free=True)
    sides, top_edge = 6 if fine else 4, len(levels) - 2
    for i in range(len(levels) - 1):
        paint = RIM if i == top_edge else STONE if fine and i >= top_edge - 2 else BASE
        c.grid('plinth', paint, [f'p{i}_{k}' for k in range(sides)], [f'p{i + 1}_{k}' for k in range(sides)])
    for i in range(max(0, top_edge - 2), len(levels)):
        c.edge([f'p{i}_{k}' for k in range(sides)])
    # Its core
    turns = [0, 32.5, 65, 115, 147.5, 180] if fine else [0, 65, 115, 180]
    core = CORE if fine else FAR_CORE
    for i, (wide, deep, z) in enumerate(core):
        for k, turn in enumerate(turns):
            c.point(f'c{i}_{k}', *there(turn, wide, deep, z), free=True)
    for i in range(len(core) - 1):
        c.grid('core', DARK, [f'c{i}_{k}' for k in range(len(turns))], [f'c{i + 1}_{k}' for k in range(len(turns))])
    of_plinth = [0, 40, 58, 122, 140, 180] if fine else [0, 50, 130, 180]
    top = len(levels) - 1
    if fine:
        c.grid('top', BASE, [f'p{top}_{k}' for k in range(6)], [f'c0_{k}' for k in range(6)])
    else:
        c.grid('top', BASE, [f'p{top}_{k}' for k in range(4)], [f'c0_{k}' for k in range(4)])
    # The bowl, and the ball in it
    around = [0, 20, 40, 60, 77, 103, 120, 140, 160, 180] if fine else [0, 40, 74, 106, 140, 180]
    bowl = BOWL if fine else FAR_BOWL
    for i, (wide, deep, z, out, up) in enumerate(bowl):
        for k, turn in enumerate(around):
            much = ease(35, 80, 90 - abs(turn - 90))
            c.point(f'b{i}_{k}', *there(turn, wide + much * out, deep, z + much * up), free=True)
    stitch(c, 'bowl', STONE, (f'c{len(core) - 1}_', turns), ('b0_', around))
    rim, horn_at, leg_at = len(bowl) - 3, 4 if fine else 2, 0 if fine else None
    for i in range(len(bowl) - 1):
        for k in range(len(around) - 1):
            if (i, k) != (rim, horn_at) and (i, k) != (leg_at, horn_at):
                c.face('groove' if i == len(bowl) - 2 else 'bowl', STONE, (f'b{i}_{k}', f'b{i}_{k + 1}', f'b{i + 1}_{k + 1}', f'b{i + 1}_{k}'))
    # Its rings, and how far each of them is turned to the viewer: the last ones go around its light.
    highs = [(-18, 0), (6, 0), (26, 3), (43, 15), (61, 15)] if fine else [(-10, 0), (24, 2), (57, 15)]
    before = f'b{len(bowl) - 1}_'
    for i, (high, to_viewer) in enumerate(highs):
        a, b = math.radians(high), math.radians(to_viewer)
        for k, turn in enumerate(around):
            x, y, _ = there(turn, math.cos(a), math.cos(a), 0)
            y = y - MIDDLE
            c.point(f'o{i}_{k}', BALL * x, MIDDLE + BALL * (y * math.cos(b) + math.sin(a) * math.sin(b)), HIGH + TALL * (math.sin(a) * math.cos(b) - y * math.sin(b)), free=True)
        c.grid('ball', SMOOTH, [f'{before}{k}' for k in range(len(around))], [f'o{i}_{k}' for k in range(len(around))])
        before = f'o{i}_'
    # Its top lies in strips from side to side.
    count = len(around)
    for k in range((count - 1) // 2):
        corners = [f'{before}{k}', f'{before}{k + 1}', f'{before}{count - 2 - k}', f'{before}{count - 1 - k}']
        c.face('ball', SMOOTH, corners if len(set(corners)) == 4 else corners[:1] + corners[1:2] + corners[3:])
    # A horn grows out of the thick end of the bowl.
    ring = [f'b{rim}_{horn_at}', f'b{rim}_{horn_at + 1}', f'b{rim + 1}_{horn_at + 1}', f'b{rim + 1}_{horn_at}']
    for i, ((x, z), wide, deep) in enumerate(HORN if fine else ()):
        names = [f'h{i}_{k}' for k in range(4)]
        for name, (a, b) in zip(names, ((1, 0.62), (1, -0.62), (-1, -0.62), (-1, 0.62))):
            c.point(name, x + a * wide, MIDDLE + b * deep, z - a * 0.35 * wide, free=True)
        c.grid('horn', STONE, ring + ring[:1], names + names[:1])
        ring = names
    c.point('tip', TIP[0], MIDDLE, TIP[1], free=True)
    c.cone('horn', STONE, ring, 'tip')
    # A leg carries the bowl: it comes down from there, has a knob and a knee, a thinner shank, and a foot that is turned out.
    if fine:
        ring = [f'b1_{horn_at}', f'b1_{horn_at + 1}', f'b0_{horn_at + 1}', f'b0_{horn_at}']
    else:  # From afar it ends in the shade under the bowl.
        ring = None
    sides = 8 if fine else 4
    for i, ((x, z), wide, deep, way) in enumerate(LEG if fine else FAR_LEG):
        along = unit(np.array((way[0], 0, way[1]), float))
        out = np.array((-along[2], 0, along[0]))  # the outer side
        names = [f'l{i}_{k}' for k in range(sides)]
        for k, name in enumerate(names):
            a = math.radians(360 / sides * k + (45 if sides == 4 else 0))
            c.point(name, *(np.array((x, MIDDLE, z)) + wide * math.cos(a) * out * (1 if sides == 8 else 1.25) + (0, deep * math.sin(a) * (1 if sides == 8 else 1.25), 0)), free=True)
        if i:
            c.grid('leg', STONE, ring + ring[:1], names + names[:1])
        elif ring:  # from the four corners of the opening to eight
            for k, corner in enumerate(ring):
                one, two, three = (names[j % 8] for j in ((0, 1, 2), (6, 7, 8), (4, 5, 6), (2, 3, 4))[k])
                c.face('leg', STONE, (corner, one, two, three))
                c.face('leg', STONE, (corner, ring[(k + 1) % 4], names[(0, 6, 4, 2)[k]]))
        ring = names
    foot = [(1.15 * math.cos(math.radians(360 / sides * k + (45 if sides == 4 else 0))), 1.2 * math.sin(math.radians(360 / sides * k + (45 if sides == 4 else 0)))) for k in range(sides)]
    names = [f'f{k}' for k in range(sides)]
    for name, (x, y) in zip(names, foot):
        c.point(name, 5.3 + x * (1.0 if sides == 8 else 1.25), MIDDLE + y * (1.0 if sides == 8 else 1.25), TOP + 0.03, free=True)
    c.grid('leg', STONE, ring + ring[:1], names + names[:1])
    return c


def on_core(x, z, north, fine):
    """Where the flat faces of the core are"""
    turn, core = math.radians(32.5 if fine else 65), CORE if fine else FAR_CORE
    wide, deep = (np.interp(z, [high for *_, high in core], [level[i] for level in core]) for i in (0, 1))
    much = min(x / (wide * math.sin(turn)), 1.0)
    return MIDDLE + (-1 if north else 1) * deep * (1 - much * (1 - math.cos(turn)))


def small_parts(fine):
    """What rests on it: the egg in front of its core, another one behind it, and two short feet for each"""
    c = Cage({'egg': lambda p: ball(np.column_stack([p[:, 0], np.abs(p[:, 1] - MIDDLE), p[:, 2]]), (0, 2.4, 23.1), (2.4, 2.4, 5.2))})
    outline_of = EGG if fine else [EGG[0], (1.75, 25.2), (1.6, 20.4), EGG[5]]
    for north in (False, True):
        way, n = -1 if north else 1, 'n' if north else 's'
        rings_of = EGG_OUT if fine else [EGG_OUT[0], (0.6, 1.35)]
        for i, (much, out) in enumerate(rings_of):
            for k, (x, z) in enumerate(outline_of):
                x, z = x * much, EGG_MIDDLE + (z - EGG_MIDDLE) * much
                c.point(f'{n}e{i}_{k}', x, on_core(x, z, north, fine) + way * out, z, free=True)
            if i:
                c.grid('egg', GEM, [f'{n}e{i - 1}_{k}' for k in range(len(outline_of))], [f'{n}e{i}_{k}' for k in range(len(outline_of))])
        last = f'{n}e{len(rings_of) - 1}_'
        if fine:
            c.face('egg', GEM, (f'{last}0', f'{last}1', f'{last}4', f'{last}5'))
            c.face('egg', GEM, (f'{last}1', f'{last}2', f'{last}3', f'{last}4'))
        else:
            c.face('egg', GEM, [f'{last}{k}' for k in range(4)])
        for name, x, y, z in (('a', 1.2, None, 15.3), ('b', 2.35, None, 15.3), ('c', 1.15, 3.35, 12.6), ('d', 2.85, 3.05, 12.6), ('e', 1.05, 3.95, 10.9), ('f', 3.15, 3.6, 10.9), ('g', 1.05, 4.0, TOP + 0.03), ('h', 3.2, 3.65, TOP + 0.03),
                              ('i', 1.2, None, TOP + 0.03), ('j', 2.0, None, TOP + 0.03)):
            c.point(f'{n}t{name}', x, on_core(x, z, north, fine) + way * 0.05 if y is None else MIDDLE + way * y, z, free=True)
        for corners in ('a b d c', 'c d f e', 'e f h g', 'a c g i', 'c e g', 'b d h j', 'd f h') if fine else ('a b f e', 'e f h g', 'a e g i', 'b f h j'):
            c.face('foot', STONE, ' '.join(f'{n}t{letter}' for letter in corners.split()))
    return c


def tone(p, normal, light, out, paint):
    """Hands and rain have made pale what stands out: the edge of the plinth, the thick ends of the bowl, the outer side of the legs. Ball and egg have their light above."""
    pale, dark = pale_and_dark(normal)
    x, y, z, up = np.abs(p[:, 0]), p[:, 1] - MIDDLE, p[:, 2], normal[:, 2]
    plinth = np.select([up > 0.93, up > 0.3], [0.5, 0.0], 0.95)
    bowl = 0.70 - 0.70 * np.maximum(ease(4.2, 6.6, x) * ease(-0.5, 0.1, up), 0.85 * ease(32.9, 34.0, z)) + 0.35 * dark
    leg = 0.6 - 0.6 * ease(0.1, 0.8, normal @ (0.85, 0.15, 0.5)) + 0.4 * ease(23.9, 26.9, z)
    foot = 0.85 - 0.75 * swell(z - 11.0, 1.2)
    turned = np.column_stack([x / BALL, y / BALL, (z - HIGH) / TALL]) @ (0, 0.259, 0.966)
    sphere_ = np.interp(turned, (0.2, 0.55, 0.68, 0.84, 0.88), (1.0, 0.9, 0.5, 0.05, 0.0))
    egg = ease(0.1, 1.15, np.hypot(x / 1.5, (z - 24.0) / 3.2))
    stone = np.select([z < TOP + 0.02, z > 29.4, x > 3.6], [plinth, bowl, leg], foot)
    return np.clip(np.select([paint == DARK, paint == SMOOTH, paint == GEM], [1.0, sphere_, egg], stone), 0, 1)


if __name__ == '__main__':
    words = arguments()
    out = Path(words[0]) if words else Path(__file__).parents[3] / 'game/models'
    watcher = Figure('watcher')
    far = [statue(False).begin(), small_parts(False).begin()]
    watcher.build([statue(True).begin(), small_parts(True).begin()], tone)
    watcher.build(far, tone)
    size = write(out / 'everywhere/watcher.glb', watcher.grades, watcher.views, __file__)
    watcher.say(f'{size} bytes')
