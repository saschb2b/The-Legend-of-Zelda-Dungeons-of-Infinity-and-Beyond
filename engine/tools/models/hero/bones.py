"""The skeleton inside a figure: where every bone is in a pose, and which bones carry each corner of the light model.

A pose is what the masters are built from (body.Person): hips, chest, head, feet and hands. From it follow all joints, so movements are written as poses, and the game gets bones. At rest no bone is
turned, that is the neutral pose. Figures are built right-handed and turned over at the end, and so are the bones: what a pose calls `right` is her left hand here (`_l`), which holds the weapon."""
import importlib
import math

import numpy as np

import hands
from faces import FACES
from body import Person
from ways import frame, off_floor, quaternion, smooth, unit, vec

OVER = np.array((-1.0, 1.0, 1.0))
PLAITS = 5
BONES = [('root', None), ('hips', 'root'), ('waist', 'hips'), ('chest', 'waist'), ('head', 'chest'),
         *[(name + e, over if over == 'chest' else over + e) for e in ('_l', '_r') for name, over in (('collar', 'chest'), ('cap', 'collar'), ('arm', 'cap'), ('fore', 'arm'), ('hand', 'fore'),
                                                                                                    ('finger', 'hand'), ('tip', 'finger'), ('thumb', 'hand'))],
         ('leg_l', 'hips'), ('shin_l', 'leg_l'), ('foot_l', 'shin_l'), ('leg_r', 'hips'), ('shin_r', 'leg_r'), ('foot_r', 'shin_r'),
         *[(f'plait{i + 1}', f'plait{i}' if i else 'head') for i in range(PLAITS)],
         ('coat_l', 'hips'), ('hem_l', 'coat_l'), ('coat_r', 'hips'), ('hem_r', 'coat_r'), ('hat', 'head'), ('crown', 'hat'), ('wick', 'hat'), ('sheath', 'hips'), ('knife', 'root'), ('shield', 'fore_r'),
         ('string', 'root'), ('flame', 'wick'), ('eyes', 'head'), ('nose', 'head')]  # The shader has room for 46
NAMES = [name for name, _ in BONES]
PARENTS = [NAMES.index(p) if p else -1 for _, p in BONES]
SIDE = {-1: '_l', 1: '_r'}  # of a pose, after it is turned over
SHEATH = 13.4  # how far its tip is from its mouth


def shortest(a, b):
    """The turn that takes one direction to another one and does nothing else."""
    a, b = unit(a), unit(b)
    v, c = np.cross(a, b), float(a @ b)
    if c < -.9999:
        side = unit(np.cross(a, (1, 0, 0) if abs(a[0]) < .8 else (0, 1, 0)))
        return 2 * np.outer(side, side) - np.eye(3)
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def about(axis, angle):
    a = unit(axis)
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(angle) * k + (1 - math.cos(angle)) * (k @ k)


class Skeleton:
    def __init__(self, hero):
        self.hero = importlib.import_module(hero)
        self.rest = None
        neutral = self.joints(self.hero.POSES['neutral'])
        self.rest = neutral
        self.at_rest = np.array([neutral[n][0] for n in NAMES]) * OVER

    def eyes(self, face):
        """Where the middle of each eye is and where it looks, in the neutral pose, turned over: the flat view marks them (hero_shaders.h)."""
        x, y, z = face.get('eye', (.170, -.205, .448))
        at, ways = self.rest['head']
        return [((at + ways @ (vec(s * x, y - .10, z) * self.hero.BUILD['head'])) * OVER, ways @ unit(vec(s * .28, -.96, 0)) * OVER) for s in (-1, 1)]

    def joints(self, p):
        """Of every bone its joint and its directions, as the pose has them, not turned over yet."""
        hero, p = self.hero, hero_pose(self.hero, p)
        w = Person(p, hero.BUILD)
        out = {'root': (vec(0, 0, 0), np.eye(3)), 'hips': (w.places[0], w.frames[0]), 'waist': (w.places[12], w.frames[12]), 'chest': (w.places[24], w.frames[24]), 'head': (w.head_at, w.head_ways)}
        # What slides in a face that is seen from the side (`aside`, 0 to 1), see `in_face`
        back, ahead, _ = aside(hero)
        for name, place, way in (('eyes', (0, -.20, .44), back), ('nose', (0, -.36, .285), -ahead)):
            out[name] = w.head_at + w.head_ways @ (vec(*place) + vec(0, way * p.get('aside', 0), 0)) * w.b['head'], w.head_ways
        for s in (-1, 1):
            a, l, e = w.arms[s], w.legs[s], SIDE[s]
            u, f = unit(a['elbow'] - a['shoulder']), unit(a['wrist'] - a['elbow'])
            hinge = unit(np.cross(u, f))  # An elbow bends around one axis only, and the arm itself says which: it is never quite straight.
            upper, fore = (np.stack([hinge, np.cross(way, hinge), way], axis=1) for way in (u, f))
            # The collarbone carries the shoulder. The cap of the shoulder goes where the arm goes, but does not turn around the arm with it: so the skin between shoulder and elbow shares that turn.
            out['collar' + e] = a['root'], a['collar']
            if self.rest:
                held = a['collar'] @ self.rest['collar' + e][1].T
                out['cap' + e] = a['shoulder'], shortest(held @ self.rest['arm' + e][1][:, 2], u) @ held
            else:
                out['cap' + e] = a['shoulder'], np.eye(3)
            b = a['ways'][:, 1]
            twist = math.atan2(b @ -fore[:, 0], b @ fore[:, 1])
            if self.rest:  # The wrist turns the forearm, its lower end most: half of it is a good middle.
                twist = (twist - self.rest['twist' + e] + math.pi) % (2 * math.pi) - math.pi
                fore = fore @ about((0, 0, 1), twist / 2)
            out['twist' + e] = twist
            out['arm' + e], out['fore' + e], out['hand' + e] = (a['shoulder'], upper), (a['elbow'], fore), (a['wrist'], a['ways'])
            out['palm' + e] = a['at'], a['big']
            for name, (at, turned) in zip(('finger', 'tip', 'thumb'), hands.joints(hands.KINDS[s], a['closed'])):
                out[name + e] = a['at'] + a['ways'] @ at * a['big'], a['ways'] @ turned
            out['leg' + e], out['shin' + e] = (l['hip'], frame(l['knee'] - l['hip'], l['pole'])), (l['knee'], frame(l['ankle'] - l['knee'], l['pole']))
            out['foot' + e] = l['ankle'], np.stack([np.cross(l['way'], l['up']), l['way'], l['up']], axis=1)
        self.trailing(out, w, p)
        at, ways = shield_on(w)
        if self.rest:  # it is tied to her forearm, and she can turn it a little there
            carried = out['fore_r'][1] @ self.rest['fore_r'][1].T
            ways = carried @ self.rest['shield'][1]
            if 'shield_to' in p:
                ways = shortest(ways[:, 2], np.asarray(p['shield_to'], float)) @ ways
        out['shield'] = at, ways
        a = w.arms[1]
        out['string'] = (w.arms[-1]['at'] if p.get('string') == 'hand' else string_on(a)), np.eye(3)
        mouth, along, back = p['sheath']
        out['sheath'] = mouth, frame(along, back)
        # The knife: in its sheath, or in the hand
        if p['knife'] == 'hand':
            a = w.arms[-1]
            z, x = a['grip'], a['ways'][:, 0]
            out['knife'] = a['at'], frame(z, unit(x - z * (x @ z)) * -1)
            out['large'] = p.get('large', 1.0)
        else:
            out['large'] = getattr(hero, 'STOWED', 1.0)  # smaller than in the hand
            out['knife'] = mouth - along * 2.9 * out['large'], frame(along, back)
        out['small'] = p.get('small', 1.0)
        if p.get('turned'):  # all of her, around where she stands
            all_of = about((0, 0, 1), -math.radians(p['turned']))  # as a blade turns, from her knife's side to the front
            for name in NAMES:
                out[name] = all_of @ out[name][0], all_of @ out[name][1]
        return out

    def trailing(self, out, w, p):
        """Plait, coat and the end of the wick hang from what carries them, each bone turned only as far as it has to be."""
        def hung(name, parent, at, way):
            if not self.rest:
                out[name] = at, np.eye(3)
                out['way ' + name] = unit(way)
                return np.eye(3)
            carried = out[parent][1] @ self.rest[parent][1].T
            turned = shortest(carried @ self.rest['way ' + name], way) @ carried
            out[name] = at, turned
            return turned
        line, behind = np.array(p['plait'], float), w.ways(15.2)[:, 1]
        if self.rest:  # it lies on the floor, and so does the coat
            for i in range(PLAITS):
                moved = off_floor(line[i], line[i + 1], 1.5, behind) - line[i + 1]
                line[i + 1:] += moved
        for i in range(PLAITS):
            hung(f'plait{i + 1}', f'plait{i}' if i else 'head', line[i], line[i + 1] - line[i])
        wind, hips = np.asarray(p['wind'], float), w.ways(15.2)
        for s in (-1, 1):
            e = SIDE[s]
            top, middle, end = (w.wear(vec(s * x, y, z)) for x, y, z in ((1.75, .35, 15.35), (3.0, 1.35, 11.9), (3.8, 2.2, 7.9)))
            push = wind * (.80, 1, .8) if s * wind[0] < 0 else wind
            swing = np.asarray(p.get('coat', {}).get(s, (0, 0, 0)), float)
            middle, end = middle + push * .30 + swing * .5, end + push * .90 + swing
            if self.rest:
                laid = off_floor(top, middle, 1.5, behind)
                end = off_floor(laid, end + laid - middle, 2.0, behind)
                middle = laid
            hung('coat' + e, 'hips', top, middle - top)
            hung('hem' + e, 'coat' + e, middle, end - middle)
        at, ways = self.hero.hat_at(w, p.get('load', 0))
        k = w.b['head'] / 7.7
        out['hat'] = at + ways[:, 2] * self.hero.HIGH * k, ways
        out['crown'] = out['hat']
        out['spread'] = 1 + (self.hero.OPEN_CROWN - 1) * p.get('fold', p.get('load', 0))
        root = at + ways @ vec(0, 7.9 * 1.03, -.52) * k
        blow = np.asarray(p.get('wick', wind), float)
        way = ways @ vec(0, .15, -1) * 2.6 + blow * .32
        turned = hung('wick', 'hat', root, way)
        end = root + turned @ (self.hero.WICK_END - (self.rest['wick'][0] if self.rest else root))
        lean = np.asarray(p['wind'], float) * (.10, .10, 0)
        out['flame'] = end, shortest(vec(0, 0, 1), vec(0, 0, 1) + lean) if self.rest else np.eye(3)

    def pose(self, p):
        """Turns and places of all bones in space, turned over, how large the knife is and how large she is: what leads from the neutral pose to this one."""
        now = self.joints(p)
        turns = np.array([now[n][1] @ self.rest[n][1].T for n in NAMES]) * np.outer(OVER, OVER)
        places = np.array([now[n][0] for n in NAMES]) * OVER
        return turns, places, now['large'], now['small'], now['spread']

    def local(self, turns, places):
        """The same from each bone's parent on, as a file and the game have it."""
        r, t = turns.copy(), places.copy()
        for i, parent in enumerate(PARENTS):
            if parent >= 0:
                r[i], t[i] = turns[parent].T @ turns[i], turns[parent].T @ (places[i] - places[parent])
        return r, t


def shield_on(w):
    """Where a shield sits on her forearm, and its directions: to its side, up, and out of the back of her hand."""
    a, (at, along) = w.arms[1], w.on_arm(1, .62)
    out = unit(a['ways'][:, 1] - along * (a['ways'][:, 1] @ along))
    up = np.cross(along, out)
    return at, np.stack([np.cross(up, out), up, out], axis=1)


def bow_in(a):
    """A bow in the hand of an arm: to where it shoots, to its side, and up."""
    return a['at'], np.stack([a['ways'][:, 0], np.cross(a['ways'][:, 2], a['ways'][:, 0]), a['ways'][:, 2]], axis=1)


def string_on(a):
    from taper_gear import NOCK
    at, ways = bow_in(a)
    return at + ways @ np.array(NOCK, float)


def hero_pose(hero, p):
    """Numbers for all that a pose may say in words: a hand on the grip, on the sheath or at the rim of the hat."""
    p = dict(p, fingers=hands.holds(p))  # before its words are gone
    if len(p.get('sheath', ())) != 3:
        mouth, along, back = hero.sheath_of(p)
        if p.get('sheath'):  # its way and the back of the blade in it, if it does not hang as usual
            along, back = (unit(np.asarray(v, float)) for v in p['sheath'])
        p['sheath'] = mouth, along, back
    mouth, along, back = (np.asarray(v, float) for v in p['sheath'])
    p['sheath'] = mouth, unit(off_floor(mouth, mouth + unit(along) * SHEATH * getattr(hero, 'STOWED', 1.0), 1.0) - mouth), unit(back)
    if p['right'] == 'waist':
        p['right'] = hero.on_hip(p)
    p.update({name: hero.on_rim(p, turned) for name, turned in (('right', -1), ('left', 1)) if p[name] == 'rim'})
    if p['left'] == 'grip':
        p['left'] = (mouth - along * 1.35, -along, vec(-.5, -.9, .1), (.6, 1, -.9))
    if p['left'] == 'sheath':
        p['left'] = (mouth + along * 1.0 + vec(.2, -.1, .75), -along, vec(.2, -.6, -.5), (1, .9, .2))
    return p


# Which bones carry a corner

def aside(hero):
    """What moves in a face that is seen from the side: how far the eyes go back, how far the line from brow to chin comes ahead at most, and that line (see `taper.ASIDE`)."""
    back, line = getattr(hero, 'ASIDE', (0, ((0, 0, 1, 2), (1, 0, 1, 2))))
    line = np.array(line, float).T
    return back, line[1].max(), line


def in_face(hero, q):
    """How much of each place in a face goes with the eyes and how much with the line from brow to chin, softly towards cheeks and temples. From above her eyes have to lie as far ahead as the
    ridge of her nose, or the brows hide them, and lips and chin must stay back. From the side that is a flat face with an eye on its outline and a mouth that is pushed in. So no one shape is
    right: there her eyes lie deeper, and nose, lips and chin come ahead. `q`: in the head's own measures."""
    x, y, z = q.T
    x, front = np.abs(x), y < 0
    across, _, high = FACES[hero.__name__]['eye'] if hero.__name__ in FACES else (.170, 0, .448)
    eyes = (1 - smooth(.75, 1.35, np.hypot((x - across) / .165, (z - high - .012) / .135))) * smooth(.020, .075, x) * front
    _, most, (at, ahead, wide, square) = aside(hero)
    nose = np.interp(z, at, ahead) / max(most, 1e-9) * np.exp(-(x / np.interp(z, at, wide)) ** np.interp(z, at, square)) * front
    return eyes, np.minimum(nose, 1 - eyes)


def in_locks(q):
    """How much of the hair at her temples goes with the eyes. If it stayed where it is, it would hide them. `q` as above."""
    x, y, z = q.T
    return smooth(.05, .13, np.abs(x)) * smooth(.12, -.06, y) * np.interp(z, (-.45, .05, .54, .70), (0, 1, 1, 0))


def weights(skeleton, light):
    """Of each corner how much every bone has of it. `light`: light_show.Light."""
    q = light.places * OVER  # as the poses have it
    rest, count = skeleton.rest, len(light.places)
    of = np.full(count, -2)
    of[light.triangles.reshape(-1)] = np.repeat(light.group, 3)
    out = np.zeros((count, len(NAMES)))
    joint = lambda name: rest[name][0]
    give = lambda who, bone, much: np.add.at(out, (who, NAMES.index(bone)), much)

    def spine(who, share=1.0):
        low, high = joint('hips')[2], joint('chest')[2]
        t = np.clip((q[who, 2] - low) / (high - low), 0, 1)
        t = smooth(0, 1, t) * 2
        give(who, 'hips', np.clip(1 - t, 0, 1) * share)
        give(who, 'waist', (1 - np.abs(t - 1)) * share)
        give(who, 'chest', np.clip(t - 1, 0, 1) * share)

    def limb(who, names, share, zones):
        """Along a chain of two or three bones, softly over each joint."""
        ends = [joint(n) for n in names]
        left = np.ones(len(who)) * share
        for i in range(len(names) - 1):
            before = unit(ends[i + 1] - ends[i])
            after = unit((ends[i + 2] if i + 2 < len(ends) else ends[i + 1] + (ends[i + 1] - ends[i])) - ends[i + 1])
            on = smooth(-zones[i], zones[i], (q[who] - ends[i + 1]) @ unit(before + after))
            give(who, names[i], left * (1 - on))
            left = left * on
        give(who, names[-1], left)

    group = lambda *names: np.flatnonzero(np.isin(of, [i for i, n in enumerate(light.names) if any(n == one or one.endswith('*') and n.startswith(one[:-1]) for one in names)]))
    who = group('face', 'right eye *', 'left eye *', 'mouth *')
    in_head = lambda who: (q[who] - rest['head'][0]) @ rest['head'][1] / skeleton.hero.BUILD['head']
    chin = joint('head')[2]
    on = smooth(chin - .95, chin - .05, q[who, 2])
    eyes, nose = in_face(skeleton.hero, in_head(who))
    give(who, 'head', on * (1 - eyes - nose)), give(who, 'eyes', on * eyes), give(who, 'nose', on * nose), give(who, 'chest', 1 - on)
    give(group('ear', 'ear drop'), 'head', 1.0)
    give(group('tapers'), 'hat', 1.0)
    # Only the fold above the band opens. Its lower edge stays stitched to the wick.
    who = group('hat')
    top = (q[who] - joint('hat')) @ rest['hat'][1][:, 2] > -.14
    give(who[top], 'crown', 1.0), give(who[~top], 'hat', 1.0)
    who = group('hair')
    line = np.array(skeleton.hero.POSES['neutral']['plait'], float)
    fine = np.concatenate([np.linspace(a, b, 24, endpoint=False) for a, b in zip(line[:-1], line[1:])])
    far = np.linalg.norm(q[who][:, None] - fine[None], axis=2)
    s = far.argmin(axis=1) / 24
    plaited = ((far.min(axis=1) < 1.6) | (q[who, 2] < 9)) & (q[who, 1] > 1.7) & (q[who, 2] < line[0][2] - .2)
    beside = in_locks(in_head(who[~plaited]))
    give(who[~plaited], 'head', 1 - beside), give(who[~plaited], 'eyes', beside)
    s, who = s[plaited], who[plaited]
    for i in range(PLAITS):  # half a bone before and behind each joint
        much = np.clip(1.0 - np.abs(s - (i + .5)), 0, 1)
        if i == 0:
            much = np.where(s < .5, .5 + s, much)
            give(who, 'head', np.where(s < .5, .5 - s, 0))
        if i == PLAITS - 1:
            much = np.where(s > i + .5, 1, much)
        give(who, f'plait{i + 1}', much)
    who = group('wick end')
    on = smooth(-1.6, .3, (q[who] - joint('wick')) @ vec(0, .45, -.9))
    give(who, 'wick', on), give(who, 'hat', 1 - on)
    who = group('body')
    left = np.ones(len(who))
    for side in (-1, 1):
        e = SIDE[side]
        s_, elbow, wrist = joint('cap' + e), joint('fore' + e), joint('hand' + e)
        way = unit(elbow - s_)
        along = (q[who] - s_) @ way
        beside = np.linalg.norm(q[who] - s_ - along[:, None] * way, axis=1)
        ends = [s_, elbow, wrist, wrist + unit(wrist - elbow) * 2.0]
        whole = np.full(len(who), 9.0)  # how far from the arm, as it is bent in the neutral pose
        for c, d in zip(ends[:-1], ends[1:]):
            on_it = np.clip((q[who] - c) @ (d - c) / ((d - c) @ (d - c)), 0, 1)
            whole = np.minimum(whole, np.linalg.norm(q[who] - c - on_it[:, None] * (d - c), axis=1))
        on = smooth(-.65, .85, along) * np.where(along > 2.2, 1, smooth(1.60, .95, beside)) * (q[who, 0] * side > 0) * (whole < 2.1)
        turns = smooth(.50, 2.45, along)  # around the arm: nothing at the shoulder, all of it above the elbow
        give(who, 'cap' + e, on * (1 - turns))
        limb(who, ['arm' + e, 'fore' + e, 'hand' + e], on * turns, (.62, .40))
        # What lies between breastbone and shoulder goes up and to the front with the collarbone: the slope of the neck, the upper chest, the shoulder blade
        girdle = (left - on).clip(0) * smooth(.50, 2.0, q[who, 0] * side) * smooth(s_[2] - 2.3, s_[2] - .5, q[who, 2])
        give(who, 'collar' + e, girdle)
        left = left - on - girdle
    spine(who, left)
    for name, side, soft in (('glove', -1, .42), ('hand', 1, .40)):
        who, e = group(name), SIDE[side]
        at, ways = rest['hand' + e]
        first, second, thumb = hands.shares(hands.KINDS[side], (q[who] - rest['palm' + e][0]) @ ways / rest['palm' + e][1])
        give(who, 'finger' + e, first), give(who, 'tip' + e, second), give(who, 'thumb' + e, thumb)
        limb(who, ['fore' + e, 'hand' + e], 1 - first - second - thumb, (soft,))
    who = group('skirt')  # short and close to her thighs: it goes with them
    if len(who):
        down = .9 * smooth(.3, 3.0, joint('leg_l')[2] + 1.0 - q[who, 2])
        give(who, 'hips', 1 - down)
        for side in (-1, 1):
            give(who, 'leg' + SIDE[side], down * smooth(-1.1, 1.1, q[who, 0] * side))
    for side in (-1, 1):
        e = SIDE[side]
        who = group('legs')
        half = smooth(-.42, .42, q[who, 0] * side)
        hip = joint('leg' + e)
        on = smooth(-.95, .95, (hip[2] - .15) - q[who, 2])
        limb(who, ['leg' + e, 'shin' + e], half * on, (.75,))
        give(who, 'hips', half * (1 - on))
        name = [n for n in light.names if n.startswith('boot')]
        for n in name:
            who = group(n)
            if len(who) and (q[who, 0].mean() * side > 0):
                on = smooth(.30, 1.35, (q[who] - joint('foot' + e)) @ rest['foot' + e][1][:, 2])
                give(who, 'shin' + e, on), give(who, 'foot' + e, 1 - on)
        for n in ('tail1', 'tail-1'):
            who = group(n)
            if len(who) and (q[who, 0].mean() * side > 0):
                # What the sheath holds down stays with the hips
                mouth, along = joint('sheath'), rest['sheath'][1][:, 2]
                line = mouth + np.clip((q[who] - mouth) @ along, 0, SHEATH)[:, None] * along
                held = .85 * np.exp(-(np.linalg.norm(q[who] - line, axis=1) / 1.7) ** 4) * (joint('sheath')[0] * side > 0)
                top, middle, end = joint('coat' + e)[2], joint('hem' + e)[2], q[who, 2].min()
                t = np.where(q[who, 2] > middle, (top - q[who, 2]) / (top - middle), 1 + (middle - q[who, 2]) / (middle - end))
                stays = np.maximum(1 - smooth(.0, .35, t), held)
                lower = smooth(.65, 1.45, t)
                front = smooth(.2, -1.4, q[who, 1]) * smooth(.2, 1.4, t) * .55  # what lies before the leg goes with it
                give(who, 'hips', stays)
                give(who, 'leg' + e, (1 - stays) * front)
                give(who, 'coat' + e, (1 - stays) * (1 - front) * (1 - lower))
                give(who, 'hem' + e, (1 - stays) * (1 - front) * lower)
    give(group('sheath', 'sheath cord'), 'sheath', 1.0)
    give(group(*[n for n in light.names if n.startswith('knife')]), 'knife', 1.0)
    give(group(*[n for n in light.names if n.startswith('shield')]), 'shield', 1.0)
    give(group('flame'), 'flame', 1.0)
    give(group('bow'), 'hand_r', 1.0)
    who = group('string')
    if len(who):
        far = np.linalg.norm(q[who] - joint('string'), axis=1)
        above = q[who] @ rest['hand_r'][1][:, 2] > joint('string') @ rest['hand_r'][1][:, 2]
        ends = np.where(above, far[above].max(), far[~above].max())
        give(who, 'string', 1 - far / ends), give(who, 'hand_r', far / ends)
    out = np.maximum(out, 0)
    least = np.sort(out, axis=1)[:, -4][:, None]  # at most four
    out = np.where(out >= least, out, 0)
    lost = np.flatnonzero((out.sum(axis=1) < 1e-6) & (of >= 0))
    if len(lost):
        print(len(lost), 'corners without a bone in', {light.names[i] for i in of[lost]})
        out[lost, 1] = 1
    return out / np.maximum(out.sum(axis=1, keepdims=True), 1e-9)


def strongest(much, count=3):
    """The same with so many bones for each corner, as the game has them."""
    least = np.sort(much, axis=1)[:, -count][:, None]
    much = np.where(much >= least, much, 0)
    return much / much.sum(axis=1, keepdims=True)


def product(a, b):
    """One turn after another one, as quaternions."""
    v, w, x, y = a[..., :3], a[..., 3:], b[..., :3], b[..., 3:]
    return np.concatenate([w * x + y * v + np.cross(v, x), w * y - (v * x).sum(axis=-1, keepdims=True)], axis=-1)


def carried(much, turns, places, at_rest):
    """How each corner is turned and moved by its bones, as the shader does it: dual quaternions (Kavan and others 2007). What lies between two bones goes around their joint and keeps its distance
    from it, where a mixture of matrices would shrink towards it."""
    q = quaternion(turns)
    for i, parent in enumerate(PARENTS):  # q and -q are the same turn: the one nearer to its parent's, or what lies between them would go the long way round
        if parent >= 0 and q[i] @ q[parent] < 0:
            q[i] = -q[i]
    moved = places - np.einsum('bij,bj->bi', turns, at_rest)
    d = product(np.column_stack([moved, np.zeros(len(moved))]), q) / 2
    much = strongest(much)
    b, e = much @ q, much @ d
    size = np.linalg.norm(b, axis=1, keepdims=True)
    b, e = b / size, e / size
    v, w = b[:, :3], b[:, 3:]
    x, y, z = v.T
    w_ = w[:, 0]
    turned = np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w_), 2 * (x * z + y * w_)], axis=1), np.stack([2 * (x * y + z * w_), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w_)], axis=1),
                       np.stack([2 * (x * z - y * w_), 2 * (y * z + x * w_), 1 - 2 * (x * x + y * y)], axis=1)], axis=1)
    return turned, 2 * (w * e[:, :3] - e[:, 3:] * v + np.cross(v, e[:, :3]))


def corners(light, much, skeleton, turns, places, sizes):
    """The corners of the light model where its bones have them, and how each of them is turned. `sizes`: of the knife, all of her and the crown."""
    large, small, spread = sizes
    turned, moved = carried(much, turns, places, skeleton.at_rest)
    at = np.einsum('nij,nj->ni', turned, light.places) + moved
    for name, size in (('knife', large), ('crown', spread)):
        if size == 1:
            continue
        bone = NAMES.index(name)
        who = much[:, bone] > .5
        at[who] = places[bone] + (at[who] - places[bone]) * size
    return at * small, turned


def bent(light, much, skeleton, p):
    """The same in a pose."""
    turns, places, *sizes = skeleton.pose(p)
    return corners(light, much, skeleton, turns, places, sizes)
