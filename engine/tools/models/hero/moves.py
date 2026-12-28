"""Movements out of poses. A movement is a function that gives a pose for every moment between 0 and 1; from that come the bones, sixty times a second or finer, and what trails is worked out along the way.
HERO_moves.py has those of one figure: MOVES = {name: dict(pose=…, seconds=…, loop=…, ahead=how fast the figure runs in it, in units for a second)}."""
import importlib
import math

import numpy as np

import trail
from body import HERS, ROUND, Person
from bones import NAMES, PARENTS, Skeleton, about, hero_pose
from hands import holds
from person import Body
from ways import unit, vec


def mix(a, b, k):
    """Between two poses. Words stay as they are until the middle."""
    if isinstance(a, dict):
        return {n: mix(a.get(n, b.get(n)), b.get(n, a.get(n)), k) for n in {**a, **b}}
    if isinstance(a, (tuple, list, np.ndarray)) and isinstance(b, (tuple, list, np.ndarray)) and len(a) == len(b) and not any(isinstance(v, str) for v in (*a, *b)):
        return tuple(mix(x, y, k) for x, y in zip(a, b))
    if isinstance(a, (int, float, np.floating)) and isinstance(b, (int, float, np.floating)):
        return a + (b - a) * k
    return a if k < .5 else b


def soft(k):
    return k * k * (3 - 2 * k)


def shoulders(p):
    """Where both are in a pose, before the collarbones move."""
    w = Body(HERS['hips'], HERS['neck'], p['hips'], p['below'], p['above'], drawn=(14.0, 21.2))
    return {name: w.wear(vec(s * HERS['shoulder'], .10, 19.75)) for name, s in HANDS}


HANDS = ('right', -1), ('left', 1)


def arc(s, start, end, a, b, k):
    """A hand goes round its shoulder and not straight through whatever is between two places, and it goes round the outside. `a`, `b`: the shoulder then and there."""
    one, two = np.asarray(start, float) - a, np.asarray(end, float) - b
    far, wide = (np.linalg.norm(one), np.linalg.norm(two)), math.degrees(math.acos(np.clip(unit(one) @ unit(two), -1, 1)))
    if min(far) < .5 or wide < 4:
        return mix(start, end, k)
    middle = unit(unit(one) + unit(two) + vec(s * .9, -.15, -.10) * soft(min(max((wide - 70) / 90, 0), 1)))
    way = (1 - k) ** 2 * unit(one) + 2 * k * (1 - k) * middle * math.cos(math.radians(min(wide, 150)) / 4) ** -1 + k * k * unit(two)
    return tuple(a + (b - a) * k + unit(way) * (far[0] + (far[1] - far[0]) * k))


def keys(rows, how=soft, found=None):
    """A movement through poses at given moments: ((0, pose), (.4, pose)…). A third entry says how one gets there. `found`: gives a pose whose hands hold on to something (a word, or a place on the chest)
    with their places in numbers. Such a hand leaves what it holds, or comes to it, on a way of its own; without that it would be there in one picture."""
    rows = [(row[0], dict(row[1], fingers=holds(row[1])), *row[2:]) for row in rows]
    at_shoulder = [shoulders(row[1]) for row in rows]

    def at(t):
        for i, (a, b) in enumerate(zip(rows[:-1], rows[1:])):
            if t <= b[0]:
                k = (b[2] if len(b) > 2 else how)(min(max((t - a[0]) / max(b[0] - a[0], 1e-9), 0), 1))
                p = mix(a[1], b[1], k)
                for name, s in HANDS:
                    one, two = a[1].get(name), b[1].get(name)
                    if isinstance(one, (tuple, list)) and isinstance(two, (tuple, list)) and len(one) == len(two) == 4:
                        p[name] = (arc(s, one[0], two[0], at_shoulder[i][name], at_shoulder[i + 1][name], k), *p[name][1:])
                    elif found and one is not None and two is not None and one != two:
                        (here, *ways), (there, *others) = (found(dict(p, **{name: hold}))[name] for hold in (one, two))
                        near = shoulders(p)[name]
                        p[name] = (arc(s, here, there, near, near, k), *mix(tuple(map(tuple, ways)), tuple(map(tuple, others)), k))
                    elif found and one is not None and two is not None and one != two:
                        (here, *ways), (there, *others) = (found(dict(p, **{name: hold}))[name] for hold in (one, two))
                        near = shoulders(p)[name]
                        p[name] = (arc(s, here, there, near, near, k), *mix(tuple(map(tuple, ways)), tuple(map(tuple, others)), k))
                return p
        return rows[-1][1]
    return at


def path(rows, t, loop=True):
    """Numbers on a smooth line through (moment, numbers…), round and round."""
    rows = np.asarray(rows, float)
    if loop:
        rows = np.vstack([rows[-3:-1] - np.eye(1, rows.shape[1])[0], rows, rows[1:3] + np.eye(1, rows.shape[1])[0]])
    i = int(np.clip(np.searchsorted(rows[:, 0], t, side='right') - 1, 1, len(rows) - 3))
    a, b, c, d = rows[i - 1:i + 3]
    k = (t - b[0]) / (c[0] - b[0])
    m, n = (c - a) / (c[0] - a[0]) * (c[0] - b[0]), (d - b) / (d[0] - b[0]) * (c[0] - b[0])
    return ((2 * k ** 3 - 3 * k * k + 1) * b + (k ** 3 - 2 * k * k + k) * m + (-2 * k ** 3 + 3 * k * k) * c + (k ** 3 - k * k) * n)[1:]


def worn(hero, p):
    """Hands that are given as the chest has them: ('worn', place, grip, out, elbow), heights as clothes have them."""
    p = dict(p)
    if any(isinstance(p[n], (tuple, list)) and len(p[n]) == 5 for n in ('left', 'right')):
        held = {n: ((s * 5, 0, 8), (0, -1, 0), (0, 0, -1), (s, 1, 0)) for n, s in (('right', -1), ('left', 1))}
        w = Person(dict(p, **held), hero.BUILD)
        ways = w.ways(19.0)
        for n in ('left', 'right'):
            if isinstance(p[n], (tuple, list)) and len(p[n]) == 5:
                _, at, *directions = p[n]
                p[n] = (tuple(w.wear(vec(*at))), *(tuple(ways @ unit(np.asarray(d, float))) for d in directions))
    return p


def smoothest(costs, loop, stiff=.0016):
    """One place for each moment, so that all are cheap and none is far from the one before: the whole way at once, or an elbow would jump from one good place to another one."""
    costs = np.array(costs)
    count = len(costs)
    if count == 1:
        return np.array([ROUND[costs[0].argmin()]], float)
    line = np.vstack([costs] * 3) if loop else costs
    step = stiff * (ROUND[:, None] - ROUND[None]) ** 2
    total, came = line[0], []
    for row in line[1:]:
        ways = total[:, None] + step
        came.append(ways.argmin(axis=0))
        total = ways.min(axis=0) + row
    at = [int(total.argmin())]
    for one in reversed(came):
        at.append(int(one[at[-1]]))
    found = ROUND[np.array(at[::-1])].astype(float)
    return found[count:2 * count] if loop else found


def shifted(rows, by, wide, loop):
    """The same numbers so many steps later (or earlier), and softly: the mean of as many around them."""
    rows = np.asarray(rows, float)
    count, half = len(rows), wide // 2
    places = np.arange(count)[:, None] - by + np.arange(-half, half + 1)[None]
    return rows[places % count if loop else places.clip(0, count - 1)].mean(axis=1)


class Moves:
    def __init__(self, hero):
        self.skeleton = Skeleton(hero)
        self.hero, self.all = self.skeleton.hero, importlib.import_module(f'{hero}_moves').MOVES
        neutral = self.hero.POSES['neutral']
        line, rest = np.array(neutral['plait'], float), self.skeleton.rest
        self.links = np.linalg.norm(np.diff(line, axis=0), axis=1)
        self.root = rest['head'][1].T @ (line[0] - rest['head'][0])

    def held(self, turns, places, guard, bones=('collar_r', 'cap_r', 'arm_r', 'fore_r', 'hand_r', 'finger_r', 'tip_r', 'thumb_r', 'shield')):
        """A movement with one arm out of another one, as the engine does it (hero_motion.cpp)."""
        its, there, _, _ = self.of(guard)
        turn, place = self.skeleton.local(its[0], there[0])
        out_turns, out_places = turns.copy(), places.copy()
        for i in range(len(turns)):
            r, t = self.skeleton.local(turns[i], places[i])
            for b in bones:
                r[NAMES.index(b)] = turn[NAMES.index(b)]
            for b, parent in enumerate(PARENTS):  # each parent stands before what hangs on it
                out_turns[i, b] = r[b] if parent < 0 else out_turns[i, parent] @ r[b]
                out_places[i, b] = t[b] if parent < 0 else out_places[i, parent] + out_turns[i, parent] @ t[b]
        return out_turns, out_places

    def through_the_arm(self, poses, loop):
        """A movement runs through an arm from the body to the finger tips (successive breaking of joints): the collarbone two steps before the arm, the elbow a step after it, a loose hand last."""
        alone = [Person(p, self.hero.BUILD).arms for p in poses]
        for s in (-1, 1):
            goes = shifted([a[s]['goes'] for a in alone], -2, 3, loop)
            swivel = shifted(smoothest([a[s]['costs'] for a in alone], loop), 1, 5, loop)
            fore = np.array([a[s]['fore'] for a in alone])
            drag = (shifted(fore, 3, 3, loop) - fore) * .8
            for p, *rows in zip(poses, goes, swivel, drag):
                for name, row in zip(('collar', 'swivel', 'drag'), rows):
                    p[name] = {**p.get(name, {}), s: tuple(row) if np.ndim(row) else float(row)}

    def of(self, name, each=60):
        """Turns, places, and the size of the knife and of her for every step of it, all bones in space."""
        move = self.all[name]
        count = max(int(round(move['seconds'] * each)), 1)
        moments = np.arange(count) / count if move.get('loop') else np.linspace(0, 1, count + 1)
        poses = [hero_pose(self.hero, worn(self.hero, move['pose'](float(t)))) for t in moments]
        steps = len(poses)
        self.through_the_arm(poses, bool(move.get('loop')))
        # The plait hangs from the head and meets the air that she runs through
        heads = []
        for p in poses:
            held = {n: ((s * 5, 0, 8), (0, -1, 0), (0, 0, -1), (s, 1, 0)) for n, s in (('right', -1), ('left', 1))}
            w = Person(dict(p, **held), self.hero.BUILD)
            all_of = about((0, 0, 1), -math.radians(p.get('turned', 0)))
            heads.append((all_of @ (w.head_at + w.head_ways @ self.root), all_of @ w.head_ways, all_of))
        ahead = move.get('ahead', 0)
        likes = lambda i: [heads[i][1] @ unit(vec(0, .55, -1))] + [vec(0, .1, -1)] * (len(self.links) - 1)
        fine = max(int(round(60 / each)), 1)
        anchors = [h[0] for h in heads]
        if move.get('loop'):
            line = trail.chain(anchors, steps, self.links, wind=(0, ahead, 0), rest=likes, stiff=60, rounds=max(int(4 / move['seconds']), 2) if move['seconds'] < 2 else 2)
        else:  # it hangs still before
            still = 40
            line = trail.chain([anchors[0]] * still + anchors, still + steps, self.links, wind=(0, ahead, 0), rest=lambda i: likes(max(i - still, 0)), stiff=60, rounds=1)[still:]
        for p, q, (_, _, all_of) in zip(poses, line, heads):
            if not move.get('plait') == 'own':
                p['plait'] = tuple(map(tuple, q @ all_of))
        found = [self.skeleton.pose(p) for p in poses]
        in_hand = np.array([p['knife'] == 'hand' for p in poses])
        return np.array([f[0] for f in found]), np.array([f[1] for f in found]), np.array([f[2:] for f in found]), in_hand
