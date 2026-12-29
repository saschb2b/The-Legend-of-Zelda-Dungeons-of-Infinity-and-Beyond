"""What of Taper belongs together in the model that the game draws, and how many triangles it gets there (light.py)."""
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache

import numpy as np

import ears
import taper
import taper_gear
from bones import OVER, bow_in, shield_on
from body import Person, settle
from cut import Cut
from faces import EYES, FACES, MOUTHS
from head import Head
from looks import earring
from sculpt import first, skin
from ways import unit, vec

# Eyes and mouth come in several kinds, of which the game draws one each: a mask over that part of the face, the same for all, and on it the picture of one feeling. How far it goes round the
# head to each side in degrees, from which height to which, and in how many cells. Each eye has a mask of its own, up to the middle of the nose
BAND, LIPS = (68, .315, .695, 7, 7), (35, .070, .255, 7, 4)
AXIS = .02  # so far behind the middle of the head stands the line that the masks go around
# What changes its colour with what she has got: her tunic with each better one, in the colours that the game's nine heroes wear, her glove with each pair of gloves. And if several play, what is orange
# on her has the colour of her place, as the caps of the others have (NovaPartyLook.gml). `of`: these colours of the master.
DYES = [dict(of=('coat', 'coat2', 'coat3', 'mended', 'stitch2'), base='coat', to=((0, 99, 214), (189, 16, 33), (171, 160, 0))),
        dict(of=('glove', 'glove2'), base='glove', to=((74, 82, 106), (176, 174, 190), (224, 168, 52))),
        dict(of=('band', 'binding', 'lining', 'lining2'), base='lining', to=((116, 222, 82), (232, 44, 44), (74, 162, 255), (186, 112, 255)))]


def boot(side):
    s = str(side)
    return dict(name=f'boot{s}', parts=[f'boot{s}', f'sole{s}', f'welt{s}', f'cap{s}', f'heel{s}', f'cuff{s}', 'tongue', f'lace{s}'], bake=['boot thread'], where=lambda p: p[:, 0] * -side > 0, how='skin', fine=.09, faces=300)


@lru_cache
def person():
    return Person(taper.POSES['neutral'], taper.BUILD)


def under(area, p):
    """Whether places of the figure lie so well below a mask that nobody sees them."""
    wide, low, high = area[:3]
    w = person()
    q = (p * OVER - w.head_at) @ w.head_ways / w.b['head']
    round_ = np.degrees(np.arctan2(q[:, 0], AXIS - q[:, 1]))
    return (np.abs(round_) < wide - 7) & (q[:, 2] > low + .035) & (q[:, 2] < high - .035) & (q[:, 1] < AXIS)


@lru_cache
def mask(area, side=0):
    """The face without what it does, as a net of places and triangles; `side`: only half of it, 1 for her right as the game has her."""
    wide, low, high, across, up = area
    w = person()
    face = Head(**dict(FACES['taper'], neck_form=w.neck_in_head()))
    round_, z = np.meshgrid(np.radians(np.linspace(0, side * wide, across + 1) if side else np.linspace(-wide, wide, across + 1)), np.linspace(low, high, up + 1))
    out = np.column_stack([np.sin(round_.ravel()), -np.cos(round_.ravel()), np.zeros(round_.size)])
    q = first(face.face, vec(0, AXIS, 0) + np.outer(z.ravel(), vec(0, 0, 1)) + out * .62, -out, .60)
    row, column = np.divmod(np.arange(len(q)), across + 1)  # Its rim goes in below the face: lying on it, it would be seen as a line
    q -= out * .010 * ((row == 0) | (row == up) | (column == across) | (column == 0) & (side == 0))[:, None]
    corners = np.array([(i * (across + 1) + j, i * (across + 1) + j + 1, (i + 1) * (across + 1) + j + 1, (i + 1) * (across + 1) + j) for i in range(up) for j in range(across)])
    places = (w.head_at + (q * w.b['head']) @ w.head_ways.T) * OVER
    triangles = np.vstack([corners[:, [0, 1, 2]], corners[:, [0, 2, 3]]])
    a, b, c = (places[triangles[:, k]] for k in range(3))
    outward = (np.cross(b - a, c - a) * (places[triangles].mean(axis=1) - w.head_at * OVER)).sum(axis=1).sum() > 0
    return places, triangles if outward else triangles[:, ::-1]


def feels(feeling, **face):
    """Her head alone with one feeling."""
    p, cut = dict(taper.POSES['neutral'], feel=feeling, face=face), Cut(taper.MATTERS)
    taper.head_and_hat(cut, Person(p, taper.BUILD), p, 'neutral')
    cut.later = [(part, job) for part, job in cut.later if part in (cut.parts['head'], cut.parts['marks'])]  # hair and hat are taken from the figure
    return whole(cut)


def ear():
    """Her ear alone, as a body that goes on into the head: one skin with the face it got so few triangles that it was a dent. Of what lies in the head only the rim is left."""
    w, cut = person(), Cut(taper.MATTERS)
    face = Head(**dict(FACES['taper'], ear=0, neck_form=w.neck_in_head()))
    form, size, fine = ears.ear(FACES['taper']['ear'], FACES['taper']['fine']), w.b['head'], FACES['taper']['fine']
    middle = ears.place(.07, 0, 0, fine)
    places, triangles, normals = skin(form, middle - .24, middle + .24, .005)
    out = face.face(places[triangles].mean(axis=1)) > -.03
    cut.begin('head')
    cut.mesh(w.head_at + (places * size) @ w.head_ways.T, triangles[out], normals @ w.head_ways.T, np.full(out.sum(), 'skin'))
    cut.begin('drop')
    for places, triangles, normals, names in (piece for job in earring() for piece in job()):
        cut.mesh(w.head_at + (places * size) @ w.head_ways.T, triangles, normals @ w.head_ways.T, names)
    cut.flush = 'head', 'skin', w.head_at, w.head_ways, size, face.s['flush']
    cut.ears = 'head', w.head_at, w.head_ways, size, face.s['ears'], FACES['taper']['ear'], fine
    return whole(cut)


def at_ear():
    """Which way her ear looks, as the game has it: to its back, up, and out of it."""
    return [float(v) for v in ((person().head_ways @ ears.frame()) * OVER[:, None]).T.ravel()]


def wrist(back=0.0):
    """Her bare arm from so far before the wrist on, as the game has it: a place on its line and which way it goes. The hand is a group of its own, one skin with the body would glue its fingers together."""
    arm = person().arms[1]
    way = unit(arm['wrist'] - arm['elbow'])
    return (arm['wrist'] - way * back) * OVER, way * OVER


def beyond_wrist(p, back):
    at, way = wrist(back)
    return ((p - at) @ way > 0) & (np.linalg.norm(p - at, axis=1) < 5)


GROUPS = [
    dict(name='face', of='no ears', parts=['head'], bake=['marks'], where=lambda p: ~(under(BAND, p) | under(LIPS, p)), how='plain', faces=640, small=240, sharp=1.7, out=.10, below='hair'),
    dict(name='ear', of='ear', parts=['head'], how='plain', faces=260, sharp=3.0, out=.05, flat=at_ear()),
    dict(name='ear drop', of='ear', parts=['drop'], how='plain', faces=60, sharp=1.5, out=.05),
    dict(name='hair', parts=['hair'], without=['brass'], how='skin', cut=True, fine=.055, faces=1700),
    dict(name='hat', parts=['brim', 'crown', 'wick', 'hold', 'badge'], how='skin', fine=.06, faces=1500, sharp=1.25, out=.35),
    dict(name='tapers', parts=['taper*'], how='plain', closed=True, faces=150),
    dict(name='wick end', parts=['wick end'], how='plain', faces=60),
    dict(name='body', parts=['chest', 'shirt', 'shirt hem', 'coat', 'wrap', 'torn', 'lapels', 'collar', 'belt', 'belt edge', 'buckle', 'ring*', 'linen*'],
         bake=['lapel shade', 'coat seams', 'coat folds', 'button*'], how='skin', fine=.08, faces=1300, sharp=1.2, out=.3, until=[float(v) for q in wrist(1.45) for v in q]),
    dict(name='hand', parts=['chest', 'linen*'], where=lambda p: beyond_wrist(p, 1.60), how='plain', faces=680, out=.10),
    dict(name='legs', parts=['trousers', 'patch'], bake=['fold lines', 'seams', 'patch thread'], how='skin', fine=.09, faces=420),
    boot(1), boot(-1),
    dict(name='skirt', parts=['skirt*'], how='plain', faces=200, out=.12),
    dict(name='tail1', parts=['tail1'], how='plain', faces=230, out=.12),
    dict(name='tail-1', parts=['tail-1'], how='plain', faces=230, out=.12),
    dict(name='glove', parts=['glove', 'glove plate', 'flare', 'hem', 'gloveband', 'glove buckle'], bake=['glove thread', 'glove seams'], how='plain', closed=True, faces=1000, out=.10),
    dict(name='sheath', parts=['saya', 'mouth', 'hanger'], bake=['saya marks'], how='plain', closed=True, faces=180, out=.2),
    dict(name='sheath cord', parts=['bound'], how='plain', faces=110, out=.1),
    # What she does with her face, and what she has by and by: only one of each kind is drawn
    *[dict(name=f'{which} eye {name}', of=f'feels {feeling}', parts=['head'], bake=['marks'], form=lambda side=side: mask(BAND, side), how='given', sharp=2.5, out=.45)
      for which, side in (('right', 1), ('left', -1)) for name, feeling in EYES.items()],
    *[dict(name=f'mouth {name}', of=f'feels {feeling}', parts=['head'], bake=['marks'], form=lambda: mask(LIPS), how='given', sharp=2.6, out=.45) for name, feeling in MOUTHS.items()],
    *[dict(name=f'knife{i}', of=f'knife{i}', parts=['*'], how='plain', closed=True, faces=330, out=.12, sharp=1.2) for i in range(1, 7)],
    *[dict(name=f'shield{i}', of=f'shield{i}', parts=['*'], how='skin', fine=.07, faces=260, out=.3, sharp=1.1) for i in range(1, 5)],
    dict(name='bow', of='bow', parts=['*'], how='plain', closed=True, faces=220, out=.12), dict(name='string', of='string', parts=['*'], how='plain', faces=40, out=.05), dict(name='flame', of='flame', parts=['*'], how='plain', faces=70, out=.05)]


def whole(cut):
    settle(cut)  # some surfaces are only made now
    return cut.mirrored()


def things():
    """Her six knives alone, drawn, where they stand in the sheath in the neutral pose, and the four shields on her forearm."""
    neutral, out = taper.POSES['neutral'], {}
    mouth, along, back = taper.sheath_of(neutral)
    for stage in range(6):
        cut = Cut(taper.MATTERS)
        taper_gear.knife(cut, mouth - along * 2.9 * taper.STOWED, along, back, stage=stage)
        out[f'knife{stage + 1}'] = whole(cut)
    at, ways = shield_on(Person(neutral, taper.BUILD))
    for level in range(4):
        cut = Cut(taper.MATTERS)
        taper_gear.shield(cut, at + ways[:, 2] * 1.62, ways[:, 2], ways[:, 1], level)
        out[f'shield{level + 1}'] = whole(cut)
    hand = bow_in(Person(neutral, taper.BUILD).arms[1])
    for name, make, where in (('bow', taper_gear.bow, hand), ('string', taper_gear.string, hand), ('flame', taper_gear.flame, (taper.WICK_END,))):
        cut = Cut(taper.MATTERS)
        make(cut, *where)
        out[name] = whole(cut)
    out['ear'] = ear()
    faces = sorted({*EYES.values(), *MOUTHS.values()})
    with ProcessPoolExecutor(4) as pool:
        bare = pool.submit(feels, 'rest', ear=0)
        out.update({f'feels {feeling}': cut for feeling, cut in zip(faces, pool.map(feels, faces))}, **{'no ears': bare.result()})
    return out
