"""Taper lights lamps, and she grinds her own blades. Twenty-four, dry, quick, sure of her hands. A wide flat hat, burnt open over her face, with her tapers behind its band; a plait bound
like a wick; a coat split into two tails with a loud lining; one glove for hot glass; and a knife as long as a sword, which hangs in a sheath of plain wood at her hip until she strikes.

She is built right-handed and turned over at the end: the game counts on somebody left-handed. So 'right' and 'left' below are changed over in every picture."""
import math

import numpy as np

import hands
import taper_gear
from body import HERS, Person, band, beyond, head_on, put, settle, wedge
from cut import Cut
from head import Head
from faces import FACES, FEELINGS, taper_marks
from looks import taper_hair
from person import scratches
from sculpt import ball, block, both, chain, first, limb, moved, near, painted, side, skin, slopes, thicker, within, without
from sewing import folded, laid, round_limb, stitches, stroke
from taper_gear import bent
from ways import angles, between, frame, smooth, unit, vec

MATTERS = {
    **taper_gear.MATTERS,
    'lip line': (104, 40, 40), 'teeth': (250, 240, 224), 'mouth': (96, 26, 34), 'tongue in mouth': (216, 94, 84),
    'skin': (184, 118, 80), 'shade': (130, 74, 56), 'shade2': (142, 84, 60), 'blush': (196, 112, 82), 'lip': (188, 88, 74), 'white': (250, 244, 230), 'iris': (246, 178, 44), 'iris dark': (164, 84, 22), 'iris light': (255, 216, 112), 'sheen': (226, 164, 122), 'pupil': (22, 16, 20), 'glint': (255, 255, 250, 0, 1), 'spark': (255, 178, 70, 0, 1), 'scar': (216, 152, 118), 'brow': (36, 26, 32), 'line': (24, 16, 20),
    'hair': (46, 38, 56), 'hair2': (60, 50, 74), 'hair3': (36, 29, 44), 'hair light': (92, 79, 114), 'streak': (232, 226, 218), 'hat': (243, 230, 192), 'pan': (208, 182, 134), 'under': (120, 82, 76), 'under2': (158, 110, 86), 'char': (50, 38, 38), 'scorch': (166, 128, 88), 'seam': (204, 188, 152), 'wax2': (188, 132, 70), 'binding': (224, 88, 20), 'hole': (26, 20, 24), 'dull': (134, 144, 160, 0.8), 'warm': (255, 208, 120, 0, 1), 'deep': (92, 100, 116, 0.8), 'straw': (190, 172, 146, 0.8), 'burnt': (116, 122, 158, 0.8), 'gold': (250, 206, 126, 0.6), 'gold2': (214, 188, 150, 0.8), 'tin': (150, 156, 160, 0.7), 'ember': (255, 128, 38, 0, 1), 'band': (240, 98, 18),
    'wax': (238, 194, 112), 'coat': (40, 132, 104), 'coat2': (20, 82, 74), 'coat3': (76, 194, 136), 'mended': (108, 154, 112), 'stitch2': (156, 214, 156), 'enamel': (34, 58, 126), 'sash': (212, 150, 70), 'sash2': (116, 70, 42), 'lining': (246, 106, 18), 'lining2': (194, 72, 18), 'trousers': (68, 52, 94), 'trousers2': (42, 32, 60), 'boots': (76, 44, 32), 'cuff': (100, 60, 40), 'sole': (50, 38, 38), 'welt': (156, 114, 72), 'tongue': (62, 40, 34), 'lace': (240, 208, 142), 'stitch': (214, 180, 128),
    'glove': (166, 58, 34), 'glove2': (108, 38, 28), 'brass2': (166, 114, 52), 'belt': (92, 58, 40), 'brass': (214, 164, 76, 0.7), 'iron': (84, 86, 96, 0.5), 'steel': (176, 186, 198, 0.9), 'edge': (232, 238, 244, 0.9), 'grip': (196, 178, 140),
    'mirror': (188, 158, 116, 0.6), 'glow': (244, 186, 98, 0.5), 'solder': (128, 98, 72), 'soot': (92, 74, 66), 'recess': (56, 38, 38),
    'flame': (255, 226, 120, 0, 1), 'glass': (255, 176, 66, 0, 1), 'pouch': (124, 82, 52), 'shirt': (238, 228, 206), 'shirt2': (248, 240, 222), 'linen': (206, 192, 166)}

# How she stands is who she is: upright on one straight leg, the feet close together, one hand on her tool and a fist on her hip, her head a little to one side as if she looked something over. Bent knees belong
# to danger (`wary`).
STANDS = dict(hips=(-1.05, .1, -.16), below=(8, -2, -12), above=(-9, -9, 11), head=(10, -11, -10), feet=((1.75, -1.25, 0), (-1.15, .35, 0)), toes=((.62, -1, 0), (-.22, -1, 0)), knees=((.40, -1, 0), (-.10, -1, 0)),
              wind=(1.6, 1.7, .9), plait=((.4, 3.0, 14.4), (-.6, 4.4, 11.8), (-1.2, 4.6, 8.8), (-1.0, 5.4, 6.2), (-2.6, 6.8, 4.6), (-4.2, 8.0, 5.0)), shield=(.66, -.74, .12), locks=(0, 0, 0),
              shrug={-1: (0, 0), 1: (0, 0)}, loose=dict(right=.7, left=0.0))
FIST = (-2.25, -.37, 14.97), (.78, -.61, .16), (-.68, .20, -.71), (-.64, .19, .74)  # on her hip, as the body has it: where, what it would hold, its back, its elbow
OPENS, CLOSED, SKIRT = .50, 1.75, 3.7  # her tunic: how wide its neckline goes for each unit of height, how far above the belt it begins, and how long it is in front
# Her sheath lies along her hip and thigh, its broad side to her, edge up, over the cloth and in two straps: its mouth as the body has it, where it goes, and where the back of the blade looks. In there the
# blade is so much smaller than in her hand, or it would stand out behind her like an oar.
HANGS, STOWED = ((3.10, -.80, 15.2), (.10, .50, -.86), (.05, -.86, -.50)), .80
POSES = {
    # Nothing in her hands: how the game shows her nearly always
    'rest': dict(STANDS, right='waist', left='grip', knife='hip', fingers={-1: .75}),
    # The blade held out while she walks on
    'stand': dict(STANDS, right=((-5.8, -2.6, 7.15), (-.66, -.56, -.35), (-.35, .1, -1), (-1, .8, -.1)), left=((4.9, .5, 7.2), (.1, -1, -.1), (.24, .02, -1), (1, .9, -.1)), back=(0, 0, 1), knife='hand', fingers={1: .42}),
    # The blow, which is also how she draws: the other hand pulls the sheath back
    'swing': dict(shrug={-1: (0, 0), 1: (0, 0)}, loose=dict(right=0.0, left=0.0), hips=(.5, -1.4, -1.5), below=(22, 10, 2), above=(48, 20, -8), head=(-53, -40, 4), feet=((3.5, 4.3, 1.4), (-1.7, -4.4, 0)), toes=((.8, -.62, -.5), (-.08, -1, 0)), knees=((.6, -.7, 0), (-.05, -1, .2)),
                  right=((3.0, -7.6, 8.2), (.84, -.54, .05), (.55, -.8, 0), (-.8, -.5, -.3)), left='sheath', back=(.54, .84, 0), knife='hand', large=1.14,
                  wind=(-4.4, 4.8, 3.4), plait=((-.8, 2.4, 13.6), (-3.6, 4.6, 14.2), (-6.8, 5.4, 12.6), (-9.8, 4.6, 13.4), (-12.2, 5.6, 11.8), (-14.2, 7.4, 12.6)), shield=(.85, -.35, .38), locks=(-2.6, 1.0, .9)),
    # For the sheet of the character, and what a skeleton is put into
    'neutral': dict(hips=(0, 0, 0), below=(0, 0, 0), above=(0, 0, 0), head=(0, -4, 0), feet=((1.75, 0, 0), (-1.75, 0, 0)), toes=((.16, -1, 0), (-.16, -1, 0)), knees=((.12, -1, 0), (-.12, -1, 0)),
                    right=((-7.0, -.2, 9.0), (0, -1, -.05), (-.72, -.05, -.69), (-.2, 1, .1)), left=((7.0, -.2, 9.0), (0, -1, -.05), (.72, -.05, -.69), (.2, 1, .1)), knife='hip',
                    wind=(0, 0, 0), plait=((0, 3.0, 14.4), (0, 3.9, 11.6), (0, 4.2, 8.6), (0, 4.6, 5.8), (0, 5.4, 3.6), (0, 6.4, 2.6)), shield=(1, 0, 0), fingers={-1: hands.LOOSE, 1: hands.LOOSE}, locks=(0, 0, 0))}

# Her plait ends behind her knees: a longer one hung into the floor in every second movement (audit.py)
PLAIT = .80
for of in POSES.values():
    root = np.array(of['plait'][0])
    of['plait'] = tuple(tuple(map(float, root + (np.array(q) - root) * PLAIT)) for q in of['plait'])

# Lean and long-legged, the shoulders of somebody who pulls herself up on posts
BUILD = dict(HERS, hand_left=1.04, hand_right=1.46)
# Seen from the side her eyes lie so much deeper, in heights of her head, and her line from chin to brow comes ahead: (height, how far, how far to each side, how square). A nose alone that came ahead was a peg:
# what makes it one is the way back to the lips. So the lips come most, up to the line from tip to chin, the chin a little, and the ridge rises evenly from between her eyes, 27 degrees off the face.
ASIDE = .060, ((.02, 0, .11, 4), (.05, .020, .11, 4), (.07, .030, .11, 4), (.09, .033, .11, 4), (.13, .034, .10, 4), (.15, .036, .095, 4), (.17, .040, .09, 4), (.19, .042, .085, 4), (.205, .038, .08, 3.6),
               (.225, .032, .07, 3), (.245, .029, .062, 2.4), (.265, .028, .06, 2.4), (.285, .026, .056, 2.4), (.31, .023, .05, 2.3), (.34, .017, .046, 2.3), (.38, .012, .044, 2.2), (.42, .008, .042, 2.2),
               (.46, .004, .04, 2.1), (.50, .002, .04, 2), (.54, 0, .04, 2))

# When one sees her from the side and from above, she turns her face so much of the way to who plays: (standing, going somewhere), from her right and from her left. Half the way was "too much into my camera":
# who runs looks where they run. On her left the brim and the long lock hang lower, so there it is a little more.
SHARES = (.30, .22), (.38, .32)
# And so many degrees she bows her head for an eye behind her. Her hat leans back so that her face is free, and from there it was a plate before her shoulders.
BOWS = 26


def hat_at(w, load=0):
    """Where the rim of its crown goes round her bald skull: in front at the hairline, above the ears, and behind below the widest part of the head, so that it holds and her face stays free. It lay
    an eighth of a head higher once, and looked as if one could still pat it down."""
    at = w.head_at + w.head_ways @ vec(0, .066, .580) * w.b['head']
    ways = w.head_ways @ angles(0, -25, -7)
    if load:
        # She bows a little. The hat turns the rest of the way on her head until its crown lies level.
        at += load * (w.head_ways[:, 1] * .36 + vec(0, 0, .50))
        up = unit((1 - load) * ways[:, 2] + load * vec(0, 0, 1))
        beside = unit(np.cross(ways[:, 1], up))
        ways = np.column_stack((beside, np.cross(up, beside), up))
    return at, ways


def drum(z):
    """How wide the crown is so far above its rim: the skull with a finger of hair, narrower towards the top."""
    return 3.52 - .035 * z - .038 * z * z


OVAL, HIGH, CREASE = 1.05, 3.48, 2.16  # her hat: so much longer than wide, how high its crown is, and how far from the middle of its top the crease runs
OPEN_CROWN = 1.90  # A load spreads the fold above the wick. The flat hollow then has room for a pot's foot.
WICK_END = np.array((.365, 6.68, 11.86))  # as it hangs in the neutral pose, where a flame can burn
BITE = 11.0  # where the lamp flared up, in degrees from the front to her left
BURNT = 3.0, .08  # what is gone in front: from here on, and so much further ahead for each unit to the side. A bite with two points beside it looked like horns from behind, where the player sees her most
SPARKS = ((84, 6.4, .24), (97, 5.3, .13), (112, 6.8, .16))  # what flew out of it: near the burnt edge, smaller further away


def uneven(x, y, k=1.0):
    """Between -1 and 1, soft and without a pattern."""
    return .5 * np.sin(2.1 * k * x + 1.4 * np.sin(1.7 * k * y + .4)) + .5 * np.sin(2.7 * k * y + 1.2 * np.sin(2.3 * k * x + 2.1) + 1)


def brim(x, y):
    """The hat seen from above: how high its brim lies, how far each place is from what is burnt, from the small holes, and from its edge."""
    a, r = np.arctan2(x, -y / 1.03), np.hypot(x, y / 1.03)
    t = np.clip((r - 3.3) / 4.95, 0, 1.25)
    b = math.radians(BITE)
    u, v = math.sin(b) * x - math.cos(b) * y, math.cos(b) * x + math.sin(b) * y
    inner = 8.25 + .14 * np.sin(7 * a + 1) + .10 * np.sin(4 * a) - r
    burnt = (BURNT[0] + BURNT[1] * (np.abs(v) - 4) + .19 * np.sin(2.3 * v + .8) + .09 * np.sin(5.3 * v) - u) / math.hypot(1, BURNT[1])
    # Where the burnt edge meets the rim its corner has gone too
    h = np.maximum(2.0 - np.abs(burnt - inner), 0) / 2.0
    near = np.clip((2.4 - burnt) / 1.2, 0, 1)
    burnt = burnt * (1 - near) + (np.minimum(burnt, inner) - h * h * .5) * near
    sparks = np.min([np.hypot(x - math.sin(math.radians(c)) * q, y + math.cos(math.radians(c)) * q * 1.03) - s for c, q, s in SPARKS], axis=0)
    high = t ** 1.8 * (-.30 + .58 * np.cos(2 * (a - 1.45)) + .42 * np.exp(-((a + .55) / .7) ** 2) + .50 * np.exp(-((math.pi - np.abs(a)) / .7) ** 2) + .16 * np.sin(3 * a + .6) + .10 * np.sin(5 * a + 2.0)) + (.34 + .28 * smooth(-1, 1, v)) * t * np.exp(-np.maximum(burnt, 0) / .55)
    return high, burnt, sparks, inner


def hat(cut, w, wind=(0, 0, 0)):
    """Waxed canvas, wide against drops of hot oil, pushed back, so that it stands around her head like a plate. Where the lamp flared up a piece is burnt out of it, and that edge
    still glows. It is also where she keeps all she works with: the band is her wick, wound round the crown, and behind it stick her tapers."""
    at, ways = hat_at(w)
    k = w.b['head'] / 7.7
    there = lambda angle, r, z: at + ways @ vec(math.sin(math.radians(angle)) * r, -math.cos(math.radians(angle)) * r * OVAL, z) * k

    def sheet(q):
        x, y, z = q.T
        high, burnt, sparks, inner = brim(x, y)
        flat = np.abs(z - high) - .19 - .07 * smooth(.5, .15, np.abs(inner - .22))  # the binding is a little thicker
        out = np.maximum(np.maximum(-burnt, -sparks), np.maximum(-inner, 3.0 - np.hypot(x, y)))
        h = np.maximum(.16 - np.abs(flat - out), 0) / .16
        return np.maximum(flat, out) + h * h * .04

    def colours(q, way):
        x, y, z = q.T
        high, burnt, sparks, inner = brim(x, y)
        n, m = uneven(x, y), uneven(x + 7, y - 3, 1.9)
        above = way[:, 2] > .25
        name = np.where(above, 'hat', 'under').astype('<U10')
        name[(np.abs((np.degrees(np.arctan2(x, -y)) - 38) % 60 - 30) * np.hypot(x, y) < 2.2) & above] = 'seam'
        name[(np.abs((np.hypot(x, y) - .6) % 1.05 - .5) < .085) & ~above] = 'under2'  # quilted in rings, so that it keeps its shape
        name[inner < .46] = 'binding'
        name[(burnt < 1.25 + .42 * n + .22 * m) & above | (sparks < .34 + .08 * m) & above] = 'scorch'
        name[(burnt < .72 + .30 * n + .20 * m) | (sparks < .17)] = 'char'
        name[(burnt < .11 + .05 * m) & (n + .5 * m > -1.02)] = 'ember'
        return name

    def made():
        places, triangles, normals = skin(sheet, (-8.8, -9.0, -1.9), (8.8, 9.0, 2.0), .085)
        places, triangles, normals, names = painted(places, triangles, normals, colours, 3)
        return [(at + places * k @ ways.T, triangles, normals @ ways.T, names)]
    cut.begin('brim')
    cut.later.append((cut.part, made))

    def crown(q):
        """The crown opens out above the wick. The rolled edge cups the foot of what she carries."""
        x, y, z = q.T
        r = np.hypot(x, y)
        flare = smooth(HIGH - .48, HIGH, z)
        wide = drum(z) * (1 + (OVAL - 1) * y ** 2 / np.maximum(r ** 2, .001))
        # Give the fold a turned-under edge of its own. Otherwise the light mesh stretches the whole wall up to the lip.
        waist = wide - .30 * smooth(2.34, HIGH - .48, z)
        wall = r - (waist + (3.31 - waist) * flare)
        top = z - HIGH - .82 * smooth(CREASE, 3.15, r)
        h = np.maximum(.25 - np.abs(wall - top), 0)
        return np.maximum(np.maximum(wall, top) + h * h, .2 - z)

    def made_crown():
        def colours(q, way):
            x, y, z = q.T
            name = np.full(len(q), 'hat', '<U10')
            name[(np.abs(np.hypot(x, y) - CREASE) < .17) & (z > 3.25)] = 'pan'
            name[(z > 2.67) & (z < HIGH - .11)] = 'seam'
            return name
        places, triangles, normals = skin(crown, (-3.9, -4.0, .1), (3.9, 4.0, 4.9), .08)
        places, triangles, normals, names = painted(places, triangles, normals, colours, 2)
        return [(at + places * k @ ways.T, triangles, normals @ ways.T, names)]
    cut.begin('crown')
    cut.later.append((cut.part, made_crown))
    # Her wick is the band. What is left over hangs down behind and glows.
    cut.begin('wick')
    winds = 6.0
    line = [there(172 + 360 * k, drum(max(1.90 - .36 * k, 0)) + .17, 1.90 - .36 * k) for k in np.linspace(0, winds, 260)]
    cut.tube(line, .215, 'band', 8)
    cut.begin('wick end')
    blow = ways.T @ np.asarray(wind, float)
    line = [there(172, 3.66, 1.28), there(174, 4.5, .85), there(178, 6.2, .06), there(181, 7.9, -.52), there(182, 8.75, -1.05), there(182, 9.0, -2.0), there(180, 9.15, -3.2)]
    line = [q + ways @ (blow * .22 * max(i - 2, 0) / 4 * max(i - 2, 0) / 2) for i, q in enumerate(line)]
    line = between(line, 26)
    cut.tube(line, .20, lambda i: 'band' if i < 23 else 'char' if i < 24 else 'ember', 8)
    # Tapers, swept back like feathers, held behind the band by one more turn of the wick. One has burnt. None reaches the rim: seen from the front, a wick beyond it was a bristle on the hat.
    for i, (a, b, long, used, lift) in enumerate(((-60, -108, 5.1, 0, 2.9), (-67, -117, 5.65, 0, 2.2), (-74, -134, 4.1, 1, 2.3), (-81, -128, 5.0, 0, 1.4))):
        foot = there(a, 3.72, .0)
        way = unit(there(b, 9.0, lift) - foot)
        tip = foot + way * long
        middle = foot + way * long * .5 - ways[:, 2] * .16
        cut.begin(f'taper{i}')
        line = between([foot, middle, tip], 14)
        cut.tube(line, np.interp(np.linspace(0, 1, 14), (0, .1, .93, 1), (.27, .33, .29, .15)), lambda j, used=used: 'wax2' if used and j > 10 else 'wax', 12)
        cut.begin(f'taperwick{i}')
        cut.tube([tip - way * .1, tip + way * .26 + ways[:, 2] * .04, tip + way * .48 + ways[:, 2] * .17], (.12, .11, .075), 'char', 7)
    cut.begin('hold')
    for z, out_ in ((.98, 4.18), (.62, 4.30)):
        cut.tube(between([there(-49, 3.66, z + .1), there(-57, 4.0, z + .02), there(-68, out_, z), there(-80, out_, z - .02), there(-90, 3.98, z), there(-97, 3.66, z + .06)], 22), .20, 'band', 8)
    # The badge of the lamplighters, where the wick begins
    q = there(-24, 3.86, .62)
    out = unit(there(-24, 5, .62) - there(-24, 3, .30))
    face_ = frame(out, ways[:, 2])
    cut.begin('badge')
    disc = lambda r, d: [q + face_ @ vec(math.cos(a) * r, math.sin(a) * r * 1.08, d) for a in np.linspace(0, 2 * math.pi, 25)[:-1]]
    cut.lathe([disc(.80, -.12), disc(.86, .0), disc(.80, .16), disc(.64, .20), disc(.60, .10), disc(.01, .10)], lambda i, j: 'brass' if i < 3 else 'enamel')
    cut.plane([q + face_ @ vec(x * 1.7, y * 1.7, .15) for x, y in bent([(.02, .32), (.02, .32), (.13, .10), (.17, -.08), (.11, -.23), (0, -.28), (-.11, -.23), (-.17, -.08), (-.10, .06), (-.05, .16)], 26)], 'ember')


def tail(cut, w, turned, wind, long=8.8):
    """One half of the coat below the belt, from its open front to the split behind, which is there for climbing. It falls in three folds, each over the next one. One half is mended, out of
    the hem of the other a spark has eaten a piece."""
    wind = np.asarray(wind, float)
    rows, each = 56, 13
    v = np.concatenate([np.linspace(0, 1, each)] * 3)  # across a fold, from below the one before it to its own edge
    n = np.repeat(np.arange(3), each)
    u = (n + v * 1.10) / 3.10
    bite = .13 * np.exp(-((u - .60) / .075) ** 2) * (turned < 0) + .010 * np.sin(23 * u + turned)
    grid = np.empty((rows, len(u), 3))
    for i, t_ in enumerate(np.linspace(0, 1, rows)):
        for j in range(len(u)):
            t = t_ * (1 - bite[j])
            angle = 56 + 116 * u[j]
            a, back = math.radians(angle), angle / 170
            beside = angle - 80 - 42 * t  # Her sheath holds it down there, and before it, or a corner stands out like a wing.
            pressed = (turned > 0) * .64 * math.exp(-(beside / (27 if beside > 0 else 70)) ** 2)
            r = 1.74 + ((2.3 + 1.0 * back) * t ** .80 + (.62 * v[j] ** 1.4 - .22) * t ** .7) * (1 - pressed)
            p = vec(turned * math.sin(a) * r * 1.10, -math.cos(a) * r * .92 + .05, 15.5 - long * (.72 + .42 * back ** 2) * t)
            push = wind * t ** 1.5 * (.35 + .75 * back)
            grid[i, j] = w.wear(p) + (push * (.55, 1, .8) if turned * wind[0] < 0 else push)
    grid[..., 2] = np.maximum(grid[..., 2], .7)
    t = np.linspace(0, 1, rows)
    columns = len(u)

    def cloth(i, j):
        k = j if turned > 0 else columns - 2 - j
        if i >= rows - 3 or k <= 1:
            return 'lining'
        if turned < 0 and np.hypot((t[i] - 1) * long, (u[k] - .60) * 9.5) < 1.75 + .16 * math.sin(3 * k):
            return 'char' if np.hypot((t[i] - 1) * long, (u[k] - .60) * 9.5) < 1.42 + .14 * math.sin(2 * k + 1) else 'coat2'
        if turned > 0 and .52 < t[i] < .74 and each + 2 <= k <= each + 8:
            return 'mended' if .535 < t[i] < .725 and each + 2 < k < each + 8 else 'stitch' if (i + k) % 2 else 'mended'
        if v[k] < .10 + .20 * t[i] ** .5 and n[k]:
            return 'coat2'
        return 'stitch2' if i == rows - 7 and k % 3 else 'coat'
    cut.begin(f'tail{turned}')
    cut.cloth(grid if turned > 0 else grid[:, ::-1], .26, cloth, 'lining', 'lining')


def lapel(cut, w, turned, form, half):
    """What is turned back of the coat, wide at the chest, with a point and a notch, standing off a little, bound in its loud lining. All of it in that colour made her chest one with her skin from far away. `half`: how much the coat opens for each unit of height."""
    chest, place = w.ways(18.0), lambda x, z: w.wear(vec(0, -1.0, 16.2)) + w.ways(18.0) @ vec(x, 0, z)
    into = chest @ unit(vec(-turned * .34, 1, -.10))
    high = np.linspace(CLOSED, 4.0, 22)
    wide = np.interp(high - CLOSED, (0, .35, .95, 1.45, 2.3), (.06, .42, .86, .92, .50))
    lift = np.interp(np.linspace(0, 1, 10), (0, .15, .6, 1), (.05, .17, .15, .06))
    grid = np.empty((len(high), 10, 3))
    for i, (z, much) in enumerate(zip(high, wide)):
        rise = .16 * min((z - CLOSED) / .9, 1)
        x = turned * ((z - CLOSED) * half + .02 + much * np.linspace(0, 1, 10))
        starts = np.array([place(x_, z + rise * k) for x_, k in zip(x, np.linspace(0, 1, 10))]) - into * 3
        on = first(form, starts, into, 9, 120)
        good = np.flatnonzero(np.abs(form(on)) < .12)
        if len(good) < 6:  # above the shoulder: it ends here
            high, grid = high[:i], grid[:i]
            break
        grid[i] = on[good[np.abs(np.arange(10)[:, None] - good).argmin(axis=1)]] - into * lift[:, None]
    grid = grid[::-1] if turned > 0 else grid[::-1, ::-1]  # from above, to the right
    cut.begin('lapels')
    cut.cloth(grid, .15, lambda i, j: 'lining' if (j if turned > 0 else 8 - j) >= 7 else 'coat3', 'lining', 'lining')
    edge = [place(turned * ((z - CLOSED) * half + .10 + much), z + .08) for z, much in zip(high[1:17:2], wide[1:17:2])]
    stroke(cut, 'lapel shade', form, edge, into, (.02, .10, .13, .10), 'coat2', .02, 16, reach=9)


def wrapped(cut, w, form):
    """Her tunic is laid over in front, so that two layers are between her and a flame: her left side over the right one once she is turned over, the other way round is for the dead. The edge goes
    from the point of the neckline to the belt."""
    chest, place = w.ways(18.0), lambda x, z: w.wear(vec(0, -1.0, 16.2)) + w.ways(18.0) @ vec(x, 0, z)
    into = chest @ unit(vec(-.18, 1, -.10))
    high, across = np.linspace(CLOSED + .06, .22, 14), np.linspace(-.34, 0, 5)
    starts = np.array([[place((CLOSED - z) * .60 + .04 + x, z) for x in across] for z in high])
    on = first(form, starts.reshape(-1, 3) - into * 3, into, 9, 120).reshape(starts.shape)
    cut.begin('wrap')
    cut.cloth(on - into * np.array([.03, .11, .13, .11, .03])[None, :, None], .10, lambda i, j: 'lining', 'lining', 'lining')


def skirt(cut, w, turned):
    """The tunic below the belt in front: short, so that she can climb, and laid over like the rest of it. It goes with her thighs."""
    over = turned < 0  # the upper one of both
    first_, last = (-34, 70) if over else (24, 70)
    rows, u = 22, np.linspace(0, 1, 27 if over else 13)
    grid = np.empty((rows, len(u), 3))
    for i, t in enumerate(np.linspace(0, 1, rows)):
        for j, k in enumerate(u):
            angle = first_ + (last - first_) * k
            a = math.radians(angle)
            r = 1.80 + .62 * t ** .8 + .10 * t * math.cos(a * 5.2 + .6) - .10 * (not over)
            grid[i, j] = w.wear(vec(turned * math.sin(a) * r * 1.08, -math.cos(a) * r * .94 + .05, 15.5 - (SKIRT + .9 * (abs(angle) / 70) ** 2 - .35 * (not over)) * t))

    legs, flat = thicker(both(.2, w.leg(1), w.leg(-1)), .26 - .06 * (not over)), grid[1:].reshape(-1, 3).copy()
    for _ in range(6):  # where a thigh comes forward, it takes the cloth along
        flat += slopes(legs, flat) * np.clip(-legs(flat), 0, .4)[:, None]
    grid[1:] = flat.reshape(rows - 1, -1, 3)
    for _ in range(3):
        grid[1:, 1:-1] = grid[1:, 1:-1] * .5 + (grid[1:, :-2] + grid[1:, 2:]) * .25

    def cloth(i, j):
        k = j if turned > 0 else len(u) - 2 - j
        if i >= rows - 2 or over and k == 0:
            return 'lining'
        return 'stitch2' if i == rows - 4 and k % 3 else 'coat2' if over and i > 3 and k in (6, 11) or not over and i > 4 and k == 4 else 'coat'
    cut.begin(f'skirt{turned}')
    cut.cloth(grid if turned > 0 else grid[:, ::-1], .20, cloth, 'lining', 'lining')


def creases(shape, a, b, front, folds, count=12):
    """Folds round a limb from `a` to `b`: each is (steps of how far along it and how many degrees from its front, how wide, how deep)."""
    return [(laid(shape, *round_limb(a, b, front, steps), count=count, out=1.5, reach=5.0)[0], wide, deep) for steps, wide, deep in folds]


def boot(w, turned):
    """Made for climbing posts: a flat hard cap for the toes, a narrow ankle, a thick sole with a heel that catches on a rung. How far the sole reaches, its upper, and places on it."""
    l, r = w.legs[turned], w.b['ankle']
    way, up = l['way'], l['up']
    ways = np.stack([np.cross(way, up), way, up], axis=1)
    there = lambda x, y, z: l['foot'] + ways @ vec(x * turned, y, z)  # x to the inner side
    flat = lambda q: (q - l['foot']) @ ways[:, :2]
    circle = lambda x, y, half: (lambda q: np.linalg.norm(flat(q) - (x * turned, y), axis=1) - half)
    plan = both(.9, circle(0, -.50, .90), circle(-.02, .70, .74), circle(-.10, 1.72, 1.08), circle(.16, 2.12, .92))
    top = l['ankle'] + (l['knee'] - l['ankle']) * .56
    box = within(.42, thicker(plan, -.05), side(there(0, 1.7, 1.50), ways @ vec(0, .20, 1)))
    foot = within(.30, both(.55, box, ball(there(0, -.46, 1.05), (.84, .92, 1.25), ways), limb(there(0, 1.25, .98), l['ankle'] + way * .12 + up * .10, .92, .74)), thicker(plan, .02))
    foot = both(.30, foot, limb(there(0, .75, 1.35), l['ankle'] + way * .10 + up * .25, .66, .70))
    shaft = both(.6, limb(l['ankle'] - up * .3, l['ankle'] + (top - l['ankle']) * .30, r + .23, r + .20), limb(l['ankle'] + (top - l['ankle']) * .2, top, r + .20, w.b['calf'] + .30))
    whole = within(.08, both(.45, foot, shaft), side(there(0, 0, .30), -up), side(top, top - l['ankle']))
    whole = folded(whole, creases(whole, l['ankle'] - up * .5, l['ankle'] + unit(top - l['ankle']) * 1.0, way, (
        (((.42, -96), (.30, -40), (.26, 0), (.36, 52), (.50, 100)), .22, .13), (((.80, -80), (.66, -20), (.70, 34), (.86, 84)), .20, .11), (((.95, 118), (.84, 180), (.98, 238)), .20, .12))))
    return plan, whole, there, ways, top


def trousers_and_boots(cut, w, trunk):
    """Narrow trousers, pressed into folds where they are stuffed into her boots, a patch sewn on one knee. The boots are laced up the front and their tops turned down."""
    legs = both(.35, both(.08, w.leg(1), w.leg(-1)), trunk)
    folds = []
    for turned in (1, -1):
        l = w.legs[turned]
        h, k, a, front = l['hip'], l['knee'], l['ankle'], l['pole']
        o = turned  # degrees grow to her left: outside is + on the left leg
        leg = w.leg(turned)
        folds += creases(leg, k, a, front, (
            (((.18, -95), (.27, -35), (.25, 20), (.15, 80)), .26, .16), (((.30, 100), (.20, 40), (.33, -20), (.36, -70)), .22, .15), (((.10, 130), (.04, 180), (.12, 228)), .26, .15), (((.24, 120), (.20, 176), (.27, 236)), .22, .13)))
        folds += creases(leg, h, k, front, (
            (((.20, -62 * o), (.12, -20 * o), (.02, 24 * o)), .24, .13), (((.36, -76 * o), (.30, -34 * o), (.22, 4 * o)), .22, .11), (((.93, -64), (.86, -14), (.93, 40)), .20, .10), (((.80, 116), (.90, 170), (.84, 226)), .24, .13)))
    top = w.wear(vec(0, 0, 15.6)), w.ways(15.6) @ vec(0, 0, -1)
    joints = [l[k] for l in w.legs.values() for k in ('hip', 'knee', 'ankle')]
    cloth = folded(thicker(legs, .09), folds)
    put(cut, 'trousers', beyond(cloth, *top), np.vstack([joints, [top[0]]]), 2.3, 'trousers', .12)
    for i, (line, wide, _) in enumerate(folds):
        inwards = -slopes(w.leg(1 if i < len(folds) / 2 else -1), line)
        stroke(cut, 'fold lines', cloth, line[2:-2], inwards[2:-2], (.01, .055, .07, .03, .01), 'trousers2', .02, 14, .35, 1.0)
    for turned in (1, -1):  # the seam on the outside, sewn twice
        l = w.legs[turned]
        for shift in (0, 7):
            places, ways = round_limb(l['hip'], l['knee'], l['pole'], [(t, (92 + shift) * turned) for t in (.10, .35, .60, .85, 1.0)])
            (stroke(cut, 'seams', cloth, places, ways, (.03, .03), 'trousers2', .02, 16) if not shift else stitches(cut, 'seams', cloth, places, ways, 'stitch', .30, .60, .032))
    l = w.legs[1]
    at, ways = l['knee'] + unit(l['pole']) * .8 + vec(0, 0, .75) + unit(l['hip'] - l['knee']) * vec(.3, 0, 0), frame(vec(0, 0, 1), unit(l['pole']) + vec(.2, 0, 0))
    ways = ways @ angles(0, 0, 9)
    patch = within(.06, thicker(cloth, .09), block(at, (.72, .9, .78), ways, .2))
    put(cut, 'patch', patch, [at], 2.0, 'cuff', .10)
    out = first(patch, at + unit(l['pole']) * 3, -unit(l['pole']), 4)[0]
    corner = [at + unit(l['pole']) * .9 + ways[:, 0] * x * .74 + ways[:, 2] * z * .80 if abs(ways[:, 1] @ unit(l['pole'])) > .6 else at + unit(l['pole']) * .9 + ways[:, 0] * x * .74 + ways[:, 1] * z * .92 for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1))]
    for p, q in zip(corner, corner[1:]):
        stitches(cut, 'patch thread', thicker(cloth, .09), [p, q], -unit(l['pole']), 'lace', .36, .70, .05, True, .10)
    for turned in (1, -1):
        l = w.legs[turned]
        plan, whole, there, ways, rim = boot(w, turned)
        up, around = l['up'], [l['ankle'], l['knee'], l['foot'], there(0, 2.2, .5)]
        put(cut, f'boot{turned}', whole, around, 1.9, 'boots', .10)
        level = lambda low, high, there=there, up=up: (side(there(0, 0, low), -up), side(there(0, 0, high), up))
        put(cut, f'sole{turned}', both(.01, within(.05, thicker(plan, .13), *level(.16, .38)), within(.05, thicker(plan, .13), *level(.0, .3), without(.02, side(there(0, .28, 0), ways[:, 1]))), within(.05, thicker(plan, .13), *level(.0, .3), side(there(0, .98, 0), -ways[:, 1]))), around[2:], 1.9, 'sole', .09)
        put(cut, f'welt{turned}', within(.03, thicker(plan, .17), *level(.36, .50)), around[2:], 1.9, 'welt', .08)
        put(cut, f'cap{turned}', within(.05, thicker(whole, .08), side(there(0, 1.78, 0), -ways[:, 1]), side(there(0, 0, .46), -up)), around[2:], 1.9, 'cuff', .09)
        put(cut, f'heel{turned}', within(.05, thicker(whole, .07), side(there(0, -.62, 0), ways @ unit(vec(0, 1, .28))), side(there(0, 0, .46), -up), side(there(0, 0, 1.75), up)), around[2:], 1.9, 'cuff', .09)
        stitches(cut, 'boot thread', whole, [there(-1.0, 1.62, 1.0), there(-.5, 1.62, 1.5), there(0, 1.62, 1.6), there(.5, 1.62, 1.5), there(1.0, 1.62, 1.0)], np.array([ways @ unit(vec(-x * turned, 0, -z)) for x, z in ((-1, .4), (-.5, 1), (0, 1), (.5, 1), (1, .4))]), 'stitch', .30, .60, .035)
        shin = unit(l['knee'] - l['ankle'])
        ahead = unit(ways[:, 1] - shin * (ways[:, 1] @ shin))
        front = [there(0, 1.50, 1.5), there(0, .98, 1.75), l['ankle'] + ahead * .7 + up * .25, l['ankle'] + ahead * .8 + shin * .95, l['ankle'] + ahead * .9 + shin * 1.75]
        inwards = np.array([-ways @ unit(vec(0, .35, 1)), -ways @ unit(vec(0, .7, 1)), -unit(ahead * 1.2 + up * .5), -ahead, -ahead])
        stroke(cut, 'tongue', whole, front, inwards, (.34, .36, .34, .38, .40), 'tongue', .03, 20)
        steps = 6
        line, inw = between(front, steps), between(inwards, steps)
        beside = ways[:, 0]
        for i in range(steps - 1):
            for s in (1, -1):
                ends = [first(whole, line[j] + beside * s_ * .40 - unit(inw[j]) * 1.5, unit(inw[j]), 3.0)[0] - unit(inw[j]) * .07 for j, s_ in ((i, s), (i + 1, -s))]
                cut.begin(f'lace{turned}')
                cut.tube([ends[0], (ends[0] + ends[1]) / 2 - unit(inw[i]) * (.10 + .06 * (s > 0)), ends[1]], .085, 'lace', 7)
        knot = first(whole, line[-1] + ahead * 2, -ahead, 4)[0] + ahead * .12
        cut.begin(f'lace{turned}')
        for s in (1, -1):  # tied in a bow
            loop = [(0, 0, 0), (.34, .20, .14), (.74, .18, .16), (.86, -.08, .12), (.62, -.24, .08), (.28, -.12, .06), (0, 0, 0)]
            cut.tube(between([knot + beside * s * x + shin * z + ahead * d for x, z, d in loop], 18), .075, 'lace', 7)
            cut.tube(between([knot + beside * s * x + shin * z + ahead * d for x, z, d in ((0, 0, 0), (.16, -.30, .12), (.36, -.72, .06))], 8), .075, 'lace', 7)
        cuff = without(.08, within(.08, limb(rim - shin * .62, rim + shin * .36, 1.17, 1.50), side(rim - shin * .62, -shin), side(rim + shin * .36, shin)), limb(rim, rim + shin * 2, 1.06, 1.42), limb(rim - shin * 1.0, rim, .9, .98))
        notch = lambda q, rim=rim, shin=shin, ahead=ahead, beside=beside: np.maximum(np.abs((q - rim) @ beside) - .13 - .30 * np.maximum(-((q - rim) @ shin) + .20, 0), -((q - rim) @ ahead)) * .9
        put(cut, f'cuff{turned}', without(.06, cuff, notch), [rim], 2.0, 'cuff', .10)
        places, inw = round_limb(rim - shin * .42, rim - shin * .40, ahead, [(0, d) for d in range(24, 340, 24)], 2.2)
        stitches(cut, 'boot thread', cuff, places, inw, 'stitch', .34, .60, .038)


def glove(cut, w, a, lower):
    """For hot glass, and made for somebody much larger: three fat fingers and a thumb, a wide cuff that stands off."""
    at, ways, size = a['at'], a['ways'], w.b['hand_right']
    e, fore = w.on_arm(-1, 0)
    hand = near(moved(hands.shape(hands.GLOVE, a['closed']), at, ways, size), at, 2.7 * size)
    wrist = both(.3, thicker(lower_arm(w, a), .16), limb(w.on_arm(-1, .3)[0], a['wrist'] + fore * .1, .66, .76))
    front = -ways[:, 1]
    whole = both(.22, folded(wrist, creases(wrist, a['elbow'], a['wrist'], front, ((((.78, -90), (.86, -20), (.80, 60)), .16, .10), (((.92, 100), (.84, 170), (.93, 240)), .16, .10)))), hand)
    around = [a['elbow'], a['wrist'], at, at + ways @ vec(1.4, -.3, 0) * size]
    put(cut, 'glove', beyond(whole, *w.on_arm(-1, .25)), around, 2.5, 'glove', .095)
    def knuckles(q):  # over the back of the hand up to them
        x, y, z = ((q - at) @ ways / size).T
        return np.maximum.reduce([np.abs(z + .01) - .95, -.10 - x, x - .70, .30 - y]) * size
    put(cut, 'glove plate', within(.05, thicker(whole, .07), knuckles), [at + ways @ vec(.3, .8, 0) * size], 1.9, 'cuff', .09)
    for z in (-.32, .30):  # its seams, on the back of the hand
        stitches(cut, 'glove thread', whole, [at + ways @ vec(x, .9, z) * size for x in (-.72, -.30, .18)], -ways[:, 1], 'stitch', .26, .62, .035)
    q = w.on_arm(-1, .10)[0]
    flare = without(.08, within(.08, both(.3, limb(q - fore * .5, q + fore * 1.7, 1.56, .84)), side(q - fore * .5, -fore), side(q + fore * 1.7, fore)), limb(q - fore * 1.8, q + fore * .8, 1.94, .6))
    put(cut, 'flare', flare, [q], 2.8, 'glove', .12)
    put(cut, 'hem', within(.05, without(.05, both(.3, limb(q - fore * .5, q + fore * 1.7, 1.64, .92)), limb(q - fore * 1.8, q + fore * .8, 1.89, .55)), side(q - fore * .46, -fore), side(q - fore * .06, fore)), [q - fore * .3], 2.6, 'cuff', .09)
    places, inwards = round_limb(q + fore * .10, q + fore * .12, front, [(0, d) for d in range(0, 361, 24)], 2.6)
    stitches(cut, 'glove thread', flare, places, inwards, 'stitch', .36, .60, .04)
    for d in (-58, 122):
        places, inwards = round_limb(q, q + fore * 1.6, front, [(t, d) for t in (.10, .45, .95)], 2.6)
        stroke(cut, 'glove seams', flare, places, inwards, (.04, .04, .04), 'glove2', .02, 12)
    s = w.on_arm(-1, .80)[0]
    put(cut, 'gloveband', band(wrist, .15, s, fore, .46), [s], 1.7, 'belt', .10)
    cut.begin('glove buckle')
    over = unit(front - fore * (front @ fore))
    on = first(thicker(wrist, .16), s + over * 3, -over, 3)[0]
    cut.box(on + over * .08, (.34, .36, .12), frame(over, fore), 'brass', cut=.2)


def lower_arm(w, a):
    return limb(a['elbow'], a['wrist'], w.b['fore'][0] * .95, w.b['fore'][1] * 1.05)


def head_and_hat(cut, w, p, pose):
    size = w.b['head']
    face = Head(**dict(FACES['taper'], **dict(FEELINGS[p.get('feel', 'rest')], **p.get('face', {})), neck_form=w.neck_in_head()))
    to_head = lambda q: (np.asarray(q) - w.head_at) @ w.head_ways / size
    start = w.head_at + w.head_ways @ vec(0, .43, .20) * size
    braid = [to_head(start + np.asarray(q) - np.asarray(p['plait'][0])) for q in p['plait']]
    top, ways = hat_at(w)
    head_on(cut, w, face, [('hair', job) for job in taper_hair(np.asarray(p['locks']) @ w.head_ways / size, braid)], taper_marks(face), keep=lambda q, top=top, ways=ways: (q - top) @ ways[:, 2] - .05)
    hat(cut, w, p['wind'] if pose == 'swing' else (0, 0, 0))
    cut.face = w.head_at, w.head_ways, size
    cut.flush = 'head', 'skin', w.head_at, w.head_ways, size, face.s.get('flush', ())
    # Her hat throws one clean shade over brow and eyes, deeper on the side away from the light. Her right cheekbone stays in it
    cut.veil = (('head', 'marks'), w.on_head(0, 0, face.s['veil']), w.head_ways @ unit(vec(.12, 0, 1)))
    cut.shade = ('head', 'chest'), w.head_at, w.head_ways, size
    cut.ears = 'head', w.head_at, w.head_ways, size, face.s['ears'] if face.s['ear'] else (), face.s['ear'], face.s['fine']


def sheath_of(p):
    """Where her sheath hangs, before the hand is laid on it: its mouth, its way, the back of the blade."""
    held = {side_: ((side__ * 5, 0, 8), (0, -1, 0), (0, 0, -1), (side__, 1, 0)) for side_, side__ in (('right', -1), ('left', 1))}
    w = Person(dict(p, **held), BUILD)
    hips = w.ways(15.2)
    # Its weight keeps it upright while her hips tilt a little, and its mouth goes with them. If she lies down, so does all of it.
    turned = math.atan2(hips[1, 0], hips[0, 0])
    level = np.array(((math.cos(turned), -math.sin(turned), 0), (math.sin(turned), math.cos(turned), 0), (0, 0, 1)))
    heavy = .55 * (1 - smooth(18, 50, math.degrees(math.acos(min(hips[2, 2], 1)))))
    mouth, way, back = (vec(*v) for v in HANGS)
    ways = [unit(hips @ unit(v) * (1 - heavy) + level @ unit(v) * heavy) for v in (way, back)]
    return w.wear(mouth), *ways


def on_hip(p):
    """Her fist there, wherever her hips are."""
    held = {side_: ((side__ * 5, 0, 8), (0, -1, 0), (0, 0, -1), (side__, 1, 0)) for side_, side__ in (('right', -1), ('left', 1))}
    w = Person(dict(p, **held), BUILD)
    return w.wear(vec(*FIST[0])), *(w.ways(15.0) @ unit(vec(*way)) for way in FIST[1:])


RIM = {-1: 96, 1: 101}  # Where her hands hold her hat when something stands on it, in degrees from its front: behind her eyes, so that no arm covers her face


def on_rim(p, turned):
    """Her hand at the rim of her hat, wherever her head is: from below as one holds a tray, the fingers round the edge, so that they are seen from above."""
    w = Person(dict(p, right=((-5, 0, 8), (0, -1, 0), (0, 0, -1), (-1, 1, 0)), left=((5, 0, 8), (0, -1, 0), (0, 0, -1), (1, 1, 0))), BUILD)
    at, ways = hat_at(w, p.get('load', 0))
    a = math.radians(RIM[turned])
    out, along = vec(turned * math.sin(a), -math.cos(a), 0), vec(turned * math.cos(a), math.sin(a), 0)
    x, y, _ = out * 8.05
    high = float(brim(np.array([x]), np.array([y]))[0][0])
    return at + ways @ vec(x, y, high) * (w.b['head'] / 7.7), ways @ along, unit(ways @ out + vec(0, 0, .65)), (turned * .25, .35, -1)


def build(pose='rest'):
    """`pose`: one of POSES, with '+s0' to '+s3' for the shield she has earned."""
    pose, *more = pose.split('+')
    p, cut = dict(POSES[pose]), Cut(MATTERS)
    earned = next((int(m[1:]) for m in more if m[0] == 's'), None)
    mouth, along, spine_way = sheath_of(p)
    if pose == 'swing':  # pulled out of the way, so that it is seen beside the hat and not above it. It lies as the blade has left it: broad side up, the back behind
        along, spine_way = unit(vec(.74, .56, -.37)), unit(vec(-.56, .74, 0))
    if p['right'] == 'waist':
        p['right'] = on_hip(p)
    p.update({name: on_rim(p, turned) for name, turned in (('right', -1), ('left', 1)) if p[name] == 'rim'})
    if p['left'] == 'grip':
        p['left'] = (mouth - along * 1.35, -along, vec(-.5, -.9, .1), (1, .75, -.35))
    if p['left'] == 'sheath':
        p['left'] = (mouth + along * 1.0 + vec(.2, -.1, .75), -along, vec(.2, -.6, -.5), (1, .9, .2))
    w = Person(p, BUILD)
    chest = w.frames[-1]
    spine = np.array(w.places)
    head_and_hat(cut, w, p, pose)
    # Neck and shoulders are free. A shirt, and over it a coat whose sleeves she has torn off, because they caught fire once too often. Its lapels are bound in the lining.
    trunk, two = w.trunk(), (1, -1)
    place = lambda x, y, z: w.wear(vec(x, y, z))
    arms = {s: w.arm(s) for s in two}
    sh = w.b['shoulder']
    bare = both(.32, w.bare(), *[a[0] for a in arms.values()])
    put(cut, 'chest', within(.02, bare, side(w.on_head(0, .1, -.02), w.head_ways @ vec(0, 0, 1)), side(place(0, 0, 17.0), -w.ways(17.0)[:, 2])), np.vstack([spine[-12:], [w.arms[s][k] for s in two for k in ('shoulder', 'elbow')]]), 1.9, 'skin', .11)
    ahead = chest @ vec(0, 1, -.10)
    waist = place(0, 0, 15.2), w.ways(15.2) @ vec(0, 0, 1)
    neckline = lambda q: ((q - place(0, 0, 19.35)) @ w.ways(19.4)) @ vec(0, -.10, 1) - .16 * np.abs(((q - place(0, 0, 19.35)) @ w.ways(19.4))[:, 0]) ** 1.5
    linen = both(.30, thicker(trunk, .10), limb(place(-.70, -.94, 18.28), place(.70, -.94, 18.28), .86))
    put(cut, 'shirt', within(.06, beyond(linen, *waist), neckline), spine, 2.6, 'shirt', .11)
    put(cut, 'shirt hem', within(.05, beyond(thicker(linen, .07), *waist), neckline, lambda q: -neckline(q) - .26), spine[8:], 2.6, 'shirt2', .10)
    at_v, ways_v = place(0, -1.0, 16.2) + w.ways(18.0) @ vec(0, 0, CLOSED), w.ways(18.0)
    opening = lambda half, low_: (lambda q: wedge((q - at_v) @ ways_v, half, low_, 9))
    holes = [side(place(s * sh * .82, .1, 20.0), -(chest @ unit(vec(s, .06, .30)))) for s in two]  # where the sleeves were
    around_neck = thicker(w.neck_shape(), .34)
    coat = without(.06, beyond(thicker(trunk, .24), *waist), opening(OPENS, -.05), around_neck, *holes)
    put(cut, 'coat', coat, spine, 2.8, 'coat', .11)
    torn = [lambda q, h=h: np.abs(h(q) - .02) - .13 for h in holes]
    put(cut, 'torn', within(.05, without(.05, beyond(thicker(trunk, .33), *waist), opening(OPENS, -.05), around_neck), both(.01, *torn)), spine[6:], 2.8, 'lining', .10)

    for s_ in two:
        lapel(cut, w, s_, thicker(trunk, .26), OPENS)
        # Cut to her form: a seam from the arm over the breast to the belt, and two folds where the belt draws the cloth in
        cloth = thicker(trunk, .24)
        ahead = chest @ vec(0, 1, -.05)
        stroke(cut, 'coat seams', cloth, [place(s_ * x, -3, z) for x, z in ((1.70, 19.4), (1.52, 18.5), (1.34, 17.4), (1.30, 16.2))], ahead, (.03, .045, .045, .03), 'coat2', .02, 16, reach=9)
        stitches(cut, 'coat seams', cloth, [place(s_ * (x + .15), -3, z) for x, z in ((1.64, 19.2), (1.52, 18.5), (1.34, 17.4), (1.30, 16.4))], ahead, 'stitch2', .30, .60, .03, reach=9)
        beside = w.ways(17.0) @ vec(-s_, .10, 0)
        for y, tall in ((-.30, 1.5), (.30, 1.1)):
            stroke(cut, 'coat folds', cloth, [place(s_ * 4, y + .08, 16.35), place(s_ * 4, y, 16.35 + tall * .5), place(s_ * 4, y - .22, 16.35 + tall)], beside, (.12, .07, .01), 'coat2', .02, 12)
        behind = w.ways(18.0) @ vec(0, -1, 0)
        stroke(cut, 'coat seams', cloth, [place(s_ * x, 4, z) for x, z in ((1.75, 19.6), (1.25, 18.3), (.98, 17.2), (1.10, 16.2))], behind, (.03, .045, .045, .03), 'coat2', .02, 16)
        stroke(cut, 'coat folds', cloth, [place(s_ * .50, 4, 16.3), place(s_ * .40, 4, 16.9), place(s_ * .52, 4, 17.6)], behind, (.12, .07, .01), 'coat2', .02, 12)
    stroke(cut, 'coat seams', thicker(trunk, .24), [place(0, 4, z) for z in (19.9, 18.6, 17.4, 16.2)], w.ways(18.0) @ vec(0, -1, 0), (.03, .03), 'coat2', .02, 16)
    ahead = w.ways(17.0) @ vec(0, 1, 0)
    for i, (x, z) in enumerate(((-.86, 16.50), (-1.02, 17.10))):
        on = first(coat, place(x, -4, z), ahead, 4)[0]
        out = unit(w.ways(z) @ vec(-.35, -1, 0))
        face_ = frame(out, w.ways(z)[:, 2])
        cut.begin(f'button{i}')
        cut.lathe([[on + face_ @ vec(math.cos(a) * r_, math.sin(a) * r_, d) for a in np.linspace(0, 2 * math.pi, 15)[:-1]] for r_, d in ((.23, .0), (.23, .10), (.14, .17), (.01, .18))], 'brass')
    # The band of the neckline goes on around her neck, as a kimono has it: low beside the throat, high behind, and it stands off so that her nape is free. In the colour of the lining it was taken for her neck.
    round_ = np.linspace(50, 310, 41)
    foot = np.array([place(math.sin(math.radians(a)) * 1.40, -math.cos(math.radians(a)) * 1.22 + .42, 24.5) for a in round_])
    foot = np.vstack([first(trunk, q, -chest[:, 2], 7, 90)[0] for q in foot])
    for _ in range(5):
        foot[1:-1] = foot[1:-1] * .5 + (foot[:-2] + foot[2:]) * .25
    behind = np.sin(np.radians(round_ - 50) * 180 / 260)[:, None]
    out = np.array([chest @ vec(math.sin(math.radians(a)), -math.cos(math.radians(a)), 0) for a in round_])
    stands = [foot + chest[:, 2] * (up * (.26 + .30 * behind) - .10) + out * off for up, off in ((1.25, .13), (.85, .15), (.45, .12), (0, .05))]
    cut.begin('collar')
    cut.cloth(np.array(stands), .15, 'coat3', 'lining', 'lining')
    trousers_and_boots(cut, w, trunk)
    # The wide belt in which she hangs when she works on a post, with an iron ring on each side. Nothing else is on it: all she needs is in her hat.
    girth = lambda q: ((q - place(0, 0, 15.75)) @ w.ways(15.75))
    wide_belt = lambda more, half: (lambda q: np.maximum(trunk(q) - more, np.abs(girth(q)[:, 2] - .10 * girth(q)[:, 1]) - half - .10 * np.clip(girth(q)[:, 1], -1, 1.2)))
    put(cut, 'belt', within(.08, wide_belt(.36, .64)), spine[:12], 2.6, 'sash', .10)
    put(cut, 'belt edge', within(.04, without(.03, wide_belt(.41, .70), wide_belt(.9, .54))), spine[:12], 2.6, 'sash2', .10)
    front = first(thicker(trunk, .40), place(.12, -4, 15.7), w.ways(15.7) @ vec(0, 1, 0), 4)[0]
    face_ = frame(w.ways(15.7) @ vec(.06, -1, .06), w.ways(15.7)[:, 2])
    cut.begin('buckle')
    corner = lambda half, high, d: [front + face_ @ vec(x * half, y * high, d) for x, y in ((-1, -.8), (-.8, -1), (.8, -1), (1, -.8), (1, .8), (.8, 1), (-.8, 1), (-1, .8))]
    cut.lathe([corner(.28, .26, -.05), corner(.28, .26, .14), corner(.46, .44, .16), corner(.50, .48, .06), corner(.50, .48, -.05)], 'iron')
    cut.tube([front + face_ @ vec(-.38, 0, .20), front + face_ @ vec(.10, 0, .25), front + face_ @ vec(.40, 0, .20)], .08, 'brass', 7)
    for s_ in two:
        on = first(thicker(trunk, .36), place(s_ * 4, -.45, 15.7), w.ways(15.7) @ vec(-s_, 0, 0), 4)[0]
        out = w.ways(15.7) @ unit(vec(s_, -.35, 0))
        ring_ = frame(out, w.ways(15.7)[:, 2])
        cut.begin(f'ring{s_}')
        cut.tube([on + ring_ @ vec(math.cos(a) * .42, math.sin(a) * .50 - .30, .14 + .10 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 21)], .10, 'iron', 8, ends=False)
        cut.box(on + ring_ @ vec(0, .18, .06), (.24, .16, .14), ring_, 'belt', cut=.3)
    wrapped(cut, w, thicker(trunk, .26))
    for turned in (1, -1):
        tail(cut, w, turned, p['wind'])
        skirt(cut, w, turned)
    # Her left arm is bare, linen wound round the lower half. The right one is in a glove for hot glass, made for somebody much larger.
    for turned, name in ((-1, 'right'), (1, 'left')):
        a = w.arms[turned]
        upper, lower = arms[turned]
        around = [a['shoulder'], a['elbow'], a['wrist'], a['at'], a['at'] + a['ways'] @ vec(1.2, -.3, 0) * a['big']]
        e, fore = w.on_arm(turned, 0)
        if turned > 0:
            put(cut, 'chest', beyond(both(.40, upper, lower), a['elbow'] - fore * .55, fore), around[1:], 1.9, 'skin', .075)
            lean = unit(fore + .34 * a['ways'][:, 0])
            for i in range(5):
                q = w.on_arm(1, .30 + .15 * i)[0]
                put(cut, f'linen{i % 2}', band(lower, .10 + .035 * (i % 2), q, lean if i % 2 else unit(fore - .22 * a['ways'][:, 0]), .50, .12), [q], 1.3, 'linen', .09)
        else:
            put(cut, 'chest', within(.05, both(.40, upper, lower), side(w.on_arm(-1, .5)[0], fore), side(a['elbow'] - fore * .55, -fore)), around[1:2], 1.9, 'skin', .10)
            glove(cut, w, a, lower)
            if p['knife'] == 'hand':
                taper_gear.knife(cut, a['at'], p[name][1], p['back'], wind=p['wind'], size=p.get('large', 1.0))
    there = taper_gear.saya(cut, mouth, along, spine_way, STOWED)
    if p['knife'] == 'hip':
        taper_gear.knife(cut, mouth - along * 2.9 * STOWED, along, spine_way, drawn=False, wind=np.asarray(p['wind']) * .2, size=STOWED)
    # Two straps from her belt hold it, one at its mouth and one lower down behind. With one alone a sheath swings at every step.
    for y, at, wide in ((3.95, -.75, .50), (7.4, 1.35, .36)):
        cut.begin('hanger')
        low, high = taper_gear.sides(y)
        ring = lambda y, more=.13: [there((low + high) / 2 + math.copysign(abs(math.cos(a)) ** .35, math.cos(a)) * ((high - low) / 2 + more), y, math.copysign(abs(math.sin(a)) ** .35, math.sin(a)) * (.46 + more)) for a in np.linspace(0, 2 * math.pi, 25)]
        cut.cloth([ring(y - wide), ring(y), ring(y + wide)], .14, 'belt', 'cuff', 'cuff')
        on = first(thicker(trunk, .36), place(4, at, 15.75), w.ways(15.7) @ vec(-1, 0, 0), 4)[0]
        near = min(ring(y), key=lambda q: np.linalg.norm(q - on))
        side_ = unit(np.cross(near - on, w.ways(15.7) @ vec(1, 0, 0))) * wide * .8
        cut.cloth([[on + k * side_ + vec(-.1, 0, .35), on + k * side_ + vec(.16, 0, .1), (on + near) / 2 + k * side_ + vec(.26, 0, 0), near + k * side_ + vec(.10, 0, 0)] for k in (-1, 0, 1)], .14, 'belt', 'cuff', 'cuff')
    if earned is not None:
        a = w.arms[1]
        behind, out = w.on_arm(1, .62)[0], unit(p['shield'])  # nothing of her arm comes through it
        far = max(1.60, (a['at'] - behind) @ out + 1.92 * w.b['hand_left'], (a['elbow'] - behind) @ out + 1.7)
        taper_gear.shield(cut, behind + out * far, p['shield'], vec(.15, 0, 1), earned, p['wind'] if pose == 'swing' else (0, 0, 0))
    settle(cut)
    scratches(cut, ('dull', 'belt', 'cuff'), 4, each=6)
    return cut.mirrored()
