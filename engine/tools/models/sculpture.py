"""What the scripts of this folder have in common: forms, a cage of faces around them, light and wear, the order to draw them in, and the file.

Blender runs them (its Python has numpy, and it finds what a ray hits). Nothing else is needed, and no build runs them: what they make lies in game/models.

  blender -b --factory-startup -t 4 -P engine/tools/models/NAME.py -- [OUT_FOLDER]

A figure is made by hand, face by face. Its script gives names to the corners along the lines of the drawing and says which of them are a face: that is its cage. The forms
behind it are functions that say for any places how far they are from a part, below 0 inside. They melt into each other where the script says so, and pull each corner to where
the surface is. All figures are symmetric: x is the way aside from the middle and never below 0, y goes down the drawing (on the floor to the south, on a wall down), z out of
the floor or the wall. One unit is one pixel of the game's drawing.
"""
import hashlib
import heapq
import math
import struct
import sys
import time
from pathlib import Path

import numpy as np

# --- Forms: distances of many places at once -------------------------------------------------------------------------


def length(v):
    return np.sqrt(np.einsum('...i,...i', v, v))


def ball(p, at, size):
    """An ellipsoid. `size` is half of it in each direction, or one number."""
    size = np.broadcast_to(np.asarray(size, dtype=np.float64), 3)
    q = (p - np.asarray(at, dtype=np.float64)) / size
    inner = length(q)
    return inner * (inner - 1) / np.maximum(length(q / size), 1e-6)


def bone(p, a, b, thick_a, thick_b):
    """From one ball to another, with straight sides."""
    a, b = np.asarray(a, dtype=np.float64), np.asarray(b, dtype=np.float64)
    way = b - a
    far = way @ way
    less = thick_a - thick_b
    side = far - less * less
    if side <= 1e-9:
        return np.minimum(length(p - a) - thick_a, length(p - b) - thick_b)
    from_a = p - a
    y = from_a @ way
    z = y - far
    off = from_a * far - y[:, None] * way
    x2 = np.einsum('ij,ij->i', off, off)
    y2, z2 = y * y * far, z * z * far
    k = np.sign(less) * less * less * x2
    out = (np.sqrt(np.maximum(x2 * side / far, 0) * 1.0) + y * less) / far - thick_a
    out = np.where(np.sign(z) * side * z2 > k, np.sqrt(np.maximum(x2 + z2, 0)) / far - thick_b, out)
    return np.where(np.sign(y) * side * y2 < k, np.sqrt(np.maximum(x2 + y2, 0)) / far - thick_a, out)


def curve(knots, pieces=4):
    """More knots (x, y, z, thickness, ...) between these, on a smooth line through all of them."""
    k = np.asarray(knots, dtype=np.float64)
    k = np.vstack([2 * k[0] - k[1], k, 2 * k[-1] - k[-2]])
    out = []
    for i in range(1, len(k) - 2):
        a, b, c, d = k[i - 1:i + 3]
        for step in range(pieces):
            t = step / pieces
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.vstack(out + [k[-2]])


def rod(p, knots, pieces=4, flat=None):
    """Round and bent, from the first of the knots (x, y, z, half its thickness) to the last. `flat` is a direction and how much less thick it is there."""
    k = curve(knots, pieces) if len(knots) > 2 else np.asarray(knots, dtype=np.float64)
    k = k.copy()
    if flat is not None:
        way, less = np.asarray(flat[0], dtype=np.float64), flat[1]
        way = way / np.sqrt(way @ way)
        p = p + np.outer(p @ way, way) * (1 / less - 1)
        k[:, :3] += np.outer(k[:, :3] @ way, way) * (1 / less - 1)
    out = None
    for a, b in zip(k[:-1], k[1:]):
        if np.abs(a[:3] - b[:3]).max() < 1e-9:
            continue
        one = bone(p, a[:3], b[:3], max(a[3], 0.01), max(b[3], 0.01))
        out = one if out is None else melt(out, one, 0.25)
    return out if flat is None else out * min(flat[1], 1)


def turned(p, at, ways):
    """The places as seen from `at`, along three directions (rows)."""
    return (p - np.asarray(at, dtype=np.float64)) @ np.asarray(ways, dtype=np.float64).T


def frame(out, down=(0, 0, -1)):
    """Three directions at right angles: aside, down and out."""
    out = np.asarray(out, dtype=np.float64)
    out = out / np.sqrt(out @ out)
    down = np.asarray(down, dtype=np.float64)
    down = down - out * (down @ out)
    down = down / np.sqrt(down @ down)
    return np.vstack([np.cross(down, out), down, out])


def box(p, at, half, edge=0.0, ways=None):
    q = turned(p, at, ways) if ways is not None else p - np.asarray(at, dtype=np.float64)
    q = np.abs(q) - (np.asarray(half, dtype=np.float64) - edge)
    return length(np.maximum(q, 0)) + np.minimum(q.max(axis=1), 0) - edge


def outline(q, dots):
    """How far places of a plane are from a closed outline, below 0 inside."""
    dots = np.asarray(dots, dtype=np.float64)
    near = np.full(len(q), 1e9)
    inside = np.zeros(len(q), dtype=bool)
    for a, b in zip(dots, np.roll(dots, -1, axis=0)):
        way, off = b - a, q - a
        t = np.clip((off @ way) / max(way @ way, 1e-12), 0, 1)
        rest = off - np.outer(t, way)
        near = np.minimum(near, np.einsum('ij,ij->i', rest, rest))
        crosses = (a[1] > q[:, 1]) != (b[1] > q[:, 1])
        with np.errstate(divide='ignore', invalid='ignore'):
            inside ^= crosses & (q[:, 0] < a[0] + (q[:, 1] - a[1]) * (way[0] / way[1] if way[1] else 0))
    return np.where(inside, -1, 1) * np.sqrt(near)


def near_line(p, knots, pieces=4):
    """How far places are from a bent line through (x, y, z), and how far along it, from 0 to 1."""
    k = curve(knots, pieces) if len(knots) > 2 else np.asarray(knots, dtype=np.float64)
    best, along = np.full(len(p), 1e9), np.zeros(len(p))
    for i, (a, b) in enumerate(zip(k[:-1], k[1:])):
        way = b[:3] - a[:3]
        off = p - a[:3]
        t = np.clip((off @ way) / max(way @ way, 1e-12), 0, 1)
        rest = off - np.outer(t, way)
        far = np.einsum('ij,ij->i', rest, rest)
        closer = far < best
        best = np.where(closer, far, best)
        along = np.where(closer, (i + t) / (len(k) - 1), along)
    return np.sqrt(best), along


def melt(a, b, soft):
    """Both together. Where they meet, they flow into each other that far."""
    if soft <= 0:
        return np.minimum(a, b)
    h = np.maximum(soft - np.abs(a - b), 0) / soft
    return np.minimum(a, b) - h * h * h * soft / 6


def only(a, b, soft=0.0):
    """What lies in both."""
    return -melt(-a, -b, soft)


def without(a, b, soft=0.0):
    return -melt(-a, b, soft)


def swell(far, wide):
    """1 in the middle, and softly down to nothing."""
    return np.exp(-np.square(far / wide))


def ease(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def rough(p, size, seed=0):
    """Soft unevenness between -1 and 1, the same every time."""
    q = np.asarray(p, dtype=np.float64) / size + 57.0 + 13.7 * seed
    cell = np.floor(q).astype(np.int64)
    part = q - cell
    part = part * part * (3 - 2 * part)
    out = np.zeros(len(q))
    for corner in range(8):
        step = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        c = cell + step
        number = (c[:, 0] * 73856093 ^ c[:, 1] * 19349663 ^ c[:, 2] * 83492791 ^ seed * 2654435761) & 0xffffffff
        number = (number ^ number >> 13) * 1274126177 & 0xffffffff
        out += (((number ^ number >> 16) & 0xffff) / 32767.5 - 1) * np.prod(np.where(step, part, 1 - part), axis=1)
    return out


# --- A cage around them -----------------------------------------------------------------------------------------------


class Cage:
    """The right half of a figure as faces with four corners, drawn by hand in the places of its drawing: aside from the middle, down, and out to the viewer.

    `forms` are functions by name that say for such places how far they are from a form, below 0 inside. Faces of a form without a function are flat. `there` brings them to where the figure stands or hangs, and `back`
    the other way. A form whose name begins with "=" is only a help, like the wall.
    A corner that is drawn (aside and down) stays there, and its height is where one sees the form from the front. One with three numbers is a guess: it is pulled the
    shortest way onto the forms of all its faces. Either can be given other forms than those. This is the far level. Divided once and pulled again it is the near one."""

    DEEP = np.linspace(40, -14, 217)

    def __init__(self, forms, there=lambda q: q, back=lambda p: p):
        self.forms, self.there, self.back = forms, there, back
        self.names, self.at, self.on, self.how = {}, [], [], []  # how: 'ray', 'near' or 'free'
        self.faces, self.skins, self.lines = [], [], []  # corners; form and paint; smooth lines of corners
        self.nearer, self.still, self.parts = {}, set(), {}  # another skin at a corner of a face when it is divided; sides that stay whole; how far along a side its new corner lies
        self.hard = set()  # sides at which light and tone end
        self.drawn_near, self.extra, self.pieces = {}, {}, {}  # places of corners in the near level; corners that only it has; faces that it cuts by hand
        self.near_edges = []

    # By hand

    def point(self, name, x, y, z=None, on=(), free=False):
        if name in self.names:
            raise ValueError(f'there is a corner {name} already')
        self.names[name] = len(self.at)
        self.at.append((x, y, np.nan if z is None else z))
        self.on.append(set(on.split() if isinstance(on, str) else on))
        self.how.append('free' if free else 'ray' if z is None else 'near')

    def points(self, text, on=(), free=False):
        """'name x y [z]', separated by commas"""
        for each in text.replace('\n', ' ').split(','):
            words = each.split()
            if words:
                self.point(words[0], *map(float, words[1:]), on=on, free=free)

    def place(self, text, on=(), free=False):
        """'name x y z', separated by commas: as `points`, but where the figure stands"""
        for each in text.replace('\n', ' ').split(','):
            words = each.split()
            if words:
                self.point(words[0], *self.back(np.array([[float(word) for word in words[1:]]]))[0], on=on, free=free)

    def keep(self, corners):
        """These corners stay where they are from now on, and so does what comes between them."""
        for corner in self.row(corners):
            self.how[corner], self.on[corner] = 'free', set()
        return self

    def take(self, other, corners):
        """These corners of another cage, for a line that both have"""
        for name in corners.split():
            self.point(name, *self.back(other.there(other.at[[other.names[name]]]))[0], free=True)

    def number(self, corner):
        return self.names[corner] if isinstance(corner, str) else int(corner)

    def row(self, corners):
        return [self.number(corner) for corner in (corners.split() if isinstance(corners, str) else corners)]

    def nearly(self, text, on=()):
        """Where the near level has a corner, drawn by hand: 'name x y' for one that the far level has too, 'from-to x y' for the new one of a side, 'a-b-c-d x y' for the
        middle of a face, and '=name x y' for one that only the near level has. With a third number they stay just there, or, with forms, are pulled the shortest way onto all of them."""
        on = set(on.split() if isinstance(on, str) else on)
        for each in text.replace('\n', ' ').split(','):
            words = each.split()
            if words and words[0].startswith('='):
                self.extra[words[0]] = tuple(map(float, words[1:])), on
            elif words:
                self.drawn_near[tuple(sorted(self.row(words[0].split('-'))))] = tuple(map(float, words[1:])), on

    def face(self, form, paint, corners, nearer=None, cut=None):
        """`nearer` are corners and the form and the paint of the quarter there in the near level. `cut` are all of its pieces there, by hand: (form, paint, corners), with the names
        that `nearly` knows. With none of them it is gone there: its neighbours have what lies in its place."""
        corners = self.row(corners)
        if cut is not None:
            self.pieces[len(self.faces)] = cut
        for corner in self.row(nearer[0]) if nearer else ():
            self.nearer[len(self.faces), corner] = nearer[1:]
        self.faces.append(corners + corners[2:] if len(corners) == 3 else corners)
        self.skins.append((form, paint))

    def grid(self, form, paint, *rows, still=''):
        """The faces between rows with as many corners each. What is `still` is not divided: 'across' from row to row, 'along' the rows."""
        rows = [self.row(each) for each in rows]
        for a, b in zip(rows, rows[1:]):
            if len(a) != len(b):
                raise ValueError(f'rows of {len(a)} and {len(b)} corners')
            for i in range(len(a) - 1):
                self.face(form, paint, (a[i], a[i + 1], b[i + 1], b[i]))
            if 'across' in still:
                self.whole(*zip(a, b))
        if 'along' in still:
            self.whole(*(side for row in rows for side in zip(row, row[1:])))

    def tube(self, form, paint, name, path, stations, root, tip, start, viewer):
        """A bent rod with four sides: from the four corners of its `root` (above, in front, below, behind, as the viewer sees it) over a ring at every station, counted in knots of its
        path from `start` on, to its `tip`. The near level gets a ring between each two, and twice as many sides in front."""
        end = len(path) - 1
        ring = self.row(root)
        for i, station in enumerate(stations, 1):
            before, back = ring, ring[2:] + ring[:1]
            for letter, at in zip('ufdb', rings(path, (station,), (-90, 0, 90, 180), viewer)[0]):
                self.point(f'{name}{letter}{i}', *at)
            ring = self.row([f'{name}{letter}{i}' for letter in 'ufdb'])
            self.grid(form, paint, before + before[:1], ring + ring[:1])
            half = rings(path, ((start + station) / 2,), (-90, 0, 90, 180, -45, 45), viewer)[0]
            on = rings(path, (station,), (-45, 45), viewer)[0]
            for a, b, at in zip(before, ring, half):
                self.near_by(at, a, b)
            for k in (0, 1):
                self.near_by(on[k], ring[k], ring[k + 1])
                self.near_by(half[4 + k], *before[k:k + 2], *ring[k:k + 2])
            self.whole(*zip(back, back[1:]), *zip(ring[2:] + ring[:1], (ring[2:] + ring[:1])[1:]))
            start = station
        u, f, d, b = ring
        self.face(form, paint, (u, f, d, tip))
        self.face(form, paint, (d, b, u, tip))
        half = rings(path, ((start + end) / 2,), (-90, 0, 90), viewer)[0]
        for at, corners in zip(half, ((u, tip), (u, f, d, tip), (d, tip))):
            self.near_by(at, *self.row(corners))

    def near_by(self, place, *corners):
        self.drawn_near[tuple(sorted(corners))] = tuple(place), set()

    def whole(self, *sides):
        """These sides, 'from to', are not divided."""
        for side in sides:
            a, b = self.row(side)
            self.still.add((min(a, b), max(a, b)))

    def part(self, much, *sides):
        """These sides, 'from to', get their new corner so much of the way along them instead of in the middle."""
        for side in sides:
            a, b = self.row(side)
            self.parts[min(a, b), max(a, b)] = much if a < b else 1 - much

    def line(self, corners, closed=False):
        """A smooth line through corners that stays one when it is divided: an outline, a crease, the edge of an eye"""
        self.lines.append((self.row(corners), closed))

    def edge(self, corners, closed=False):
        """A smooth line that is a hard edge: light, tone and direction of the faces on its two sides have nothing to do with each other."""
        self.line(corners, closed)
        row = self.lines[-1][0]
        self.hard |= {(min(a, b), max(a, b)) for a, b in zip(row, row[1:] + row[:1] if closed else row[1:])}

    def near_edge(self, corners):
        """The same between corners of the near level, with the names that `nearly` knows"""
        self.near_edges.append(corners.split())

    def cone(self, form, paint, base, tip):
        """A tooth or a claw on a base of three or more corners"""
        base = self.row(base)
        for a, b in zip(base, base[1:] + base[:1]):
            self.face(form, paint, (a, b, self.number(tip)))

    # Onto the forms

    def begin(self):
        self.at = np.array(self.at, dtype=np.float64)
        self.middle = self.at[:, 0] == 0
        given = [bool(on) for on in self.on]
        for face, (form, _) in zip(self.faces, self.skins):
            for corner in face:
                if not given[corner] and self.how[corner] != 'free' and form in self.forms:
                    self.on[corner].add(form)
        self.drawn = self.at.copy()
        return self.pull().turned_out()

    def both_sides(self):
        """The same on the left side, too: for a part of a figure whose halves are not the same (`Figure` with `halves=1`), after `begin`"""
        other = np.arange(len(self.at)) + len(self.at)
        other[self.middle] = np.flatnonzero(self.middle)
        self.faces = self.faces + Figure.around_again(other[np.array(self.faces)]).tolist()
        self.at, self.middle, self.skins = np.vstack([self.at, self.at * (-1, 1, 1)]), np.tile(self.middle, 2), self.skins * 2
        self.hard |= {tuple(sorted((int(other[a]), int(other[b])))) for a, b in self.hard}
        return self

    def far(self, name, q):
        return self.forms[name](np.column_stack([np.abs(q[:, 0]), q[:, 1:]]))

    def solid(self, p):
        """How far places of the figure are from all of it"""
        q = self.back(p)
        return np.min([np.full(len(q), 99.0)] + [self.far(name, q) for name in self.forms if not name.startswith('=')], axis=0)

    def way(self, name, q, step=0.02):
        """The direction away from a form"""
        out = np.zeros((len(q), 3))
        for corner in np.array([(1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)]):
            out += np.outer(self.far(name, q + step * corner), corner)
        return out / np.maximum(length(out), 1e-12)[:, None]

    def pull(self, rounds=6, most=0.6):
        groups = {}
        for i, (on, how) in enumerate(zip(self.on, self.how)):
            groups.setdefault((how, tuple(sorted(on))), []).append(i)
        for (how, on), some in sorted(groups.items()):
            some = np.array(some)
            if how == 'ray':
                q = np.repeat(self.at[some], len(self.DEEP), axis=0)
                q[:, 2] = np.tile(self.DEEP, len(some))
                best = np.full(len(some), -99.0)
                for name in on:
                    far = self.far(name, q).reshape(len(some), -1)
                    first = np.argmax(far < 0, axis=1)
                    row = np.arange(len(some))
                    a, b = far[row, np.maximum(first - 1, 0)], far[row, first]
                    z = self.DEEP[np.maximum(first - 1, 0)] + (self.DEEP[first] - self.DEEP[np.maximum(first - 1, 0)]) * a / np.where(a == b, 1, a - b)
                    best = np.maximum(best, np.where(first > 0, z, self.DEEP[far.argmin(axis=1)]))
                self.at[some, 2] = best
            elif how == 'near' and on:
                for _ in range(rounds):
                    q = self.at[some]
                    f = np.column_stack([self.far(name, q) for name in on])
                    if np.abs(f).max() < 0.002:
                        break
                    way = np.stack([self.way(name, q) for name in on], axis=1)
                    a = np.einsum('nik,njk->nij', way, way) + 0.02 * np.eye(len(on))
                    step = -np.einsum('nik,ni->nk', way, np.linalg.solve(a, f[:, :, None])[:, :, 0])
                    step[self.middle[some], 0] = 0
                    self.at[some] += step * np.minimum(1, most / np.maximum(length(step), 1e-9))[:, None]
        return self

    @staticmethod
    def around(face):
        return face if face[2] != face[3] else face[:3]

    def turned_out(self):
        """All faces go around counterclockwise as seen from outside: what shares a side goes along it in opposite directions, and most of each piece looks away from its form, or,
        without one, from its middle."""
        sides = {}
        for number, face in enumerate(self.faces):
            ring = self.around(face)
            for a, b in zip(ring, ring[1:] + ring[:1]):
                sides.setdefault((min(a, b), max(a, b)), []).append((number, a < b))
        beside = {}
        for both in sides.values():
            if len(both) == 2:
                (one, up), (other, too) = both
                beside.setdefault(one, []).append((other, up == too))
                beside.setdefault(other, []).append((one, up == too))
        q = self.at[np.array(self.faces)]
        flat = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        facing = np.zeros(len(q))
        for name in {form for form, _ in self.skins}:
            some = np.flatnonzero([form == name for form, _ in self.skins])
            facing[some] = np.einsum('ij,ij->i', flat[some], self.way(name, q[some].mean(axis=1)) if name in self.forms else 1e-3 * (q[some].mean(axis=1) - q.mean(axis=(0, 1))))
        turn = {}
        for start in range(len(self.faces)):
            if start in turn:
                continue
            turn[start], piece = False, [start]
            for one in piece:
                for other, wrong in beside.get(one, ()):
                    if other not in turn:
                        turn[other] = turn[one] != wrong
                        piece.append(other)
            if sum(-facing[i] if turn[i] else facing[i] for i in piece) < 0:
                for i in piece:
                    turn[i] = not turn[i]
        for i, wrong in turn.items():
            if wrong:
                ring = self.around(self.faces[i])[::-1]
                self.faces[i] = ring + ring[2:] if len(ring) == 3 else ring
        return self

    # Once more

    def divided(self, even=2):
        """Four faces for each. New corners on a smooth line stay on it, the others are pulled onto the form of their face, in the middle between those around them."""
        new = Cage(self.forms, self.there, self.back)
        new.names = dict(self.names)
        at, on, how, middle = list(self.at), [set(each) for each in self.on], list(self.how), list(self.middle)
        smooth, sides, between, middles, moves = {}, {}, {}, {}, []
        for chain, closed in self.lines:
            count = len(chain)
            for i in range(count if closed else count - 1):
                a, b = chain[i], chain[(i + 1) % count]
                p, q = self.at[a], self.at[b]
                mirrored = np.array([-1, 1, 1])
                before = self.at[chain[i - 1]] if closed or i > 0 else q * mirrored if self.middle[a] and not self.middle[b] else 2 * p - q
                after = self.at[chain[(i + 2) % count]] if closed or i + 2 < count else p * mirrored if self.middle[b] and not self.middle[a] else 2 * q - p
                smooth[min(a, b), max(a, b)] = (9 * (p + q) - before - after) / 16
        for face, skin in zip(self.faces, self.skins):
            ring = self.around(face)
            for a, b in zip(ring, ring[1:] + ring[:1]):
                sides.setdefault((min(a, b), max(a, b)), []).append(skin)

        def by_hand(key, corner, forms):
            place, given = self.drawn_near[key]
            at[corner] = np.array([*place, at[corner][2]])[:3]
            if corner < len(on):
                on.pop(corner), how.pop(corner)
            on.insert(corner, set(given or forms)), how.insert(corner, ('ray' if len(place) == 2 else 'near' if given else 'free') if given or forms else 'free')
        for key in self.drawn_near:
            if len(key) == 1:
                by_hand(key, key[0], self.on[key[0]])
        for name, (place, given) in self.extra.items():
            new.names[name] = len(at)
            at.append(np.array([*place, 0.0])[:3]), on.append(set(given)), how.append('ray' if len(place) == 2 else 'near' if given else 'free'), middle.append(place[0] == 0)

        def half_way(a, b):
            key = min(a, b), max(a, b)
            if key in between:
                return between[key]
            between[key] = len(at)
            much = self.parts.get(key, 0.5)
            at.append(smooth.get(key, self.at[key[0]] * (1 - much) + self.at[key[1]] * much))
            skins, common = sides[key], self.on[a] & self.on[b]
            edge = len(skins) == 1 or len(set(skins)) > 1 or key in smooth or key in self.parts
            middle.append(bool(self.middle[a] and self.middle[b] and len(skins) == 1))
            if key in self.drawn_near:
                by_hand(key, len(at) - 1, common or {form for form, _ in skins if form in self.forms})
            elif self.how[a] == self.how[b] == 'free':
                on.append(set()), how.append('free')
            elif self.how[a] == self.how[b] and edge and common:
                on.append(common), how.append(self.how[a])
            else:
                on.append({form for form, _ in skins if form in self.forms} | {name for name in common if name.startswith('=')})
                how.append('near' if on[-1] else 'free')
                if not edge and on[-1]:
                    moves.append(between[key])
            return between[key]
        def called(name):
            row = [] if name in new.names else self.row(name.split('-'))
            return new.names[name] if name in new.names else half_way(*row) if len(row) == 2 else middles[tuple(sorted(row))]
        for number, (face, skin) in enumerate(zip(self.faces, self.skins)):
            ring = self.around(face)
            kept = [(min(a, b), max(a, b)) in self.still for a, b in zip(ring, ring[1:] + ring[:1])]
            marked = {corner: self.nearer[number, corner] for corner in ring if (number, corner) in self.nearer}
            if number in self.pieces:
                for form, paint, corners in self.pieces[number]:
                    piece = [called(name) for name in corners.split()]
                    new.faces.append(piece if len(piece) == 4 else piece + piece[2:])
                    new.skins.append((form, paint))
                continue
            if not any(kept):
                halves = [half_way(a, b) for a, b in zip(ring, ring[1:] + ring[:1])]
                free, centre = skin[0] not in self.forms or all(self.how[corner] == 'free' for corner in ring), len(at)
                middles[tuple(sorted(ring))] = centre
                at.append(self.centre(ring)), middle.append(False)
                if tuple(sorted(ring)) in self.drawn_near:
                    by_hand(tuple(sorted(ring)), centre, {skin[0]})
                else:
                    on.append(set() if free else {skin[0]}), how.append('free' if free else 'near')
                    if not free:
                        moves.append(centre)
                pieces = [[corner, halves[i], centre, halves[i - 1]] for i, corner in enumerate(ring)]
            else:
                pieces = self.cut(ring, kept, half_way, at)
                new.still |= {(min(side), max(side)) for side in zip(ring, ring[1:] + ring[:1]) if (min(side), max(side)) in self.still}
            for piece in pieces:
                new.faces.append(piece if len(piece) == 4 else piece + piece[2:])
                new.skins.append(next((marked[corner] for corner in piece if corner in marked), skin))
        for chain, closed in self.lines:
            longer = []
            for i, a in enumerate(chain):
                longer.append(a)
                if closed or i + 1 < len(chain):
                    b = chain[(i + 1) % len(chain)]
                    longer += [between[key] for key in ((min(a, b), max(a, b)),) if key in between]
            new.lines.append((longer, closed))
        for a, b in self.hard:
            m = between.get((a, b))
            new.hard |= {(a, b)} if m is None else {(min(a, m), max(a, m)), (min(b, m), max(b, m))}
        for names in self.near_edges:
            row = [called(name) for name in names]
            new.hard |= {(min(side), max(side)) for side in zip(row, row[1:])}
        new.at, new.on, new.how, new.middle = np.array(at), on, how, np.array(middle)
        new.pull()
        near = {}
        for face in new.faces:
            ring = self.around(face)
            for a, b in zip(ring, ring[1:] + ring[:1]):
                near.setdefault(a, set()).add(b), near.setdefault(b, set()).add(a)
        for _ in range(even):
            before = new.at.copy()
            for i in moves:
                new.at[i] = 0.5 * before[i] + 0.5 * before[sorted(near[i])].mean(axis=0)
            new.pull(3)
        return new.turned_out()

    def centre(self, ring):
        """The middle of a face, nearer to where the new corners of its sides are"""
        much = [self.parts.get((min(a, b), max(a, b)), 0.5) for a, b in zip(ring, ring[1:] + ring[:1])]
        much = [m if a < b else 1 - m for m, a, b in zip(much, ring, ring[1:] + ring[:1])]
        q = self.at[ring]
        if len(ring) == 3:
            return np.mean([q[i] * (1 - much[i]) + q[(i + 1) % 3] * much[i] for i in range(3)], axis=0)
        u, v = (much[0] + 1 - much[2]) / 2, (much[1] + 1 - much[3]) / 2
        return (q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[3] * (1 - u) + q[2] * u) * v

    def cut(self, ring, kept, half_way, at):
        """The pieces of a face of which some sides stay whole. None of them has a corner in the middle of a straight side."""
        def shorter(a, b, c, d):  # whether it is shorter from a to b than from c to d
            return np.sum((at[a] - at[b]) ** 2) <= np.sum((at[c] - at[d]) ** 2)
        if all(kept):
            return [ring]
        count, whole = len(ring), sum(kept)
        first = kept.index(True) if whole == 1 else kept.index(False)
        if count == 4 and whole == 2 and kept[first - 1] is False:
            first -= 1
        a, b, c, d = (ring[first:] + ring[:first] + [None])[:4]
        if count == 3:
            if whole == 1:
                p, q = half_way(b, c), half_way(c, a)
                return [[a, b, p, q], [q, p, c]]
            p = half_way(a, b)
            return [[a, p, c], [p, b, c]]
        if whole == 1:
            p, q, r = half_way(b, c), half_way(c, d), half_way(d, a)
            return [[a, b, p, r], [r, p, c, q], [r, q, d]] if shorter(c, r, d, p) else [[a, b, p, r], [r, p, q, d], [p, c, q]]
        if whole == 3:
            p = half_way(a, b)
            return [[p, b, c, d], [a, p, d]] if shorter(b, d, a, c) else [[a, p, c, d], [p, b, c]]
        if kept[first - 2] is False:
            p, q = half_way(a, b), half_way(c, d)
            return [[a, p, q, d], [p, b, c, q]]
        p, q = half_way(a, b), half_way(b, c)
        return [[d, a, p, q], [d, q, c], [p, b, q]] if shorter(a, q, c, p) else [[d, p, q, c], [d, a, p], [p, b, q]]


def rings(path, stations, angles, viewer):
    """Places around a bent rod, for a cage: at every station (how far along it, counted in knots) one for each angle, from the side of the viewer around downwards"""
    k = curve(path, 16)
    out = []
    for station in stations:
        i = min(int(station * 16), len(k) - 2)
        at = k[i] + (k[i + 1] - k[i]) * (station * 16 - i)
        along = unit(k[min(i + 1, len(k) - 1), :3] - k[max(i - 1, 0), :3])
        front = unit(np.asarray(viewer) - along * (np.asarray(viewer) @ along))
        down = np.cross(front, along)
        out.append([tuple(at[:3] + at[3] * (math.cos(math.radians(a)) * front + math.sin(math.radians(a)) * down)) for a in angles])
    return out


# --- What it looks like ----------------------------------------------------------------------------------------------


def sphere(count):
    i = np.arange(count) + 0.5
    up = 1 - 2 * i / count
    turn = np.pi * (1 + 5 ** 0.5) * i
    aside = np.sqrt(1 - up * up)
    return np.column_stack([np.cos(turn) * aside, np.sin(turn) * aside, up])


def pale_and_dark(normal, on_wall=False):
    """How much each place looks to where light comes from and somebody stands, above and in front of it, and how much away from there: both from 0 to 1. Rain, hands and dust
    make a stone pale there, and what looks away stays dark. On a wall what lies on top is pale, too: on its two sides one sees it from there."""
    if on_wall:
        up, faces = -normal[:, 1], normal @ (0, -0.7, 0.714)
        return np.maximum(ease(0.52, 0.86, up), ease(0.8, 0.99, faces)), ease(0.2, -0.5, up)
    faces = normal @ (0, 0.35, 0.937)
    return ease(0.72, 0.99, faces), ease(0.3, -0.35, faces)


class Look:
    """How much light gets to a place of a figure"""

    def __init__(self, tree, up, rays=160, reach=16.0, ground=True):
        self.tree, self.up, self.reach, self.ground, self.rays = tree, unit(up), reach, ground, sphere(rays)

    def open(self, places, normals, flat):
        """How much of the light that comes from all sides, most of it from above, gets to these places. `flat` is where their faces look."""
        out = np.empty(len(places))
        light = np.clip(0.62 + 0.38 * (self.rays @ self.up), 0, 1) * (1.0 if not self.ground else np.where(self.rays @ self.up > -0.05, 1.0, 0.25))
        turned, over = normals @ self.rays.T, flat @ self.rays.T
        for i, place in enumerate(places):
            much = np.maximum(turned[i], 0) * light
            start = place + flat[i] * 0.04
            free = 0.0
            for ray in np.flatnonzero((turned[i] > 0.02) & (over[i] > 0.01)):
                hit = self.tree.ray_cast(tuple(start), tuple(self.rays[ray]), self.reach)
                free += much[ray] * (1.0 if hit[0] is None else 0.85 * ease(0.15 * self.reach, self.reach, hit[3]))
            out[i] = free / max(much[over[i] > 0.01].sum(), 1e-9)
        return out


# --- Its order: there is no depth buffer --------------------------------------------------------------------------------


def covered(places, quads, way, fine):
    """For all places that somebody sees from there: which faces lie over each other, from the far one to the near one, as rows of (place, face, depth, whether it is turned
    to him)."""
    aside = np.cross((0, 0, 1) if abs(way[2]) < 0.9 else (0, 1, 0), way)
    aside /= np.sqrt(aside @ aside)
    up = np.cross(way, aside)
    x, y, depth = places @ aside * fine, places @ up * fine, places @ way
    x0, y0 = x.min() - 2, y.min() - 2
    x, y = x - x0, y - y0
    wide = int(x.max()) + 4
    cells, faces, depths, turned_to = [], [], [], []
    for number, quad in enumerate(quads):
        for triangle in ((quad[0], quad[1], quad[2]), (quad[0], quad[2], quad[3])):
            a, b, c = triangle
            if a == b or b == c or a == c:
                continue
            ax, ay, bx, by, cx, cy = x[a], y[a], x[b], y[b], x[c], y[c]
            twice = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
            if abs(twice) <= 1e-6:
                continue
            i, j = np.meshgrid(np.arange(math.ceil(min(ax, bx, cx) - 0.5), math.floor(max(ax, bx, cx) - 0.5) + 1),
                               np.arange(math.ceil(min(ay, by, cy) - 0.5), math.floor(max(ay, by, cy) - 0.5) + 1), indexing='ij')
            if not i.size:
                continue
            i, j = i.ravel(), j.ravel()
            px, py = i + 0.5, j + 0.5
            wa = ((bx - px) * (cy - py) - (cx - px) * (by - py)) / twice
            wb = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) / twice
            wc = 1 - wa - wb
            hit = (wa >= 0) & (wb >= 0) & (wc >= 0)
            if hit.any():
                cells.append(i[hit] * 1 + j[hit] * wide)
                faces.append(np.full(hit.sum(), number))
                depths.append(wa[hit] * depth[a] + wb[hit] * depth[b] + wc[hit] * depth[c])
                turned_to.append(np.full(hit.sum(), twice > 0))
    cells, faces, depths, turned_to = [np.concatenate(each) for each in (cells, faces, depths, turned_to)]
    order = np.lexsort((depths, cells))
    return cells[order], faces[order], depths[order], turned_to[order]


def painters_order(places, quads, ways, fine=7.0, say=None, wrong=None):
    """The faces somebody sees from one of these directions, in an order in which each lies over those behind it, from all of them. The rest are the second
    list: from there nobody ever sees them. Those that are turned away from one direction and seen from another are drawn all the same, so they have their place, too.
    `wrong` gets for every face in how many places it lies over one that is before it, or below one that is behind it."""
    weight, seen, layers = {}, np.zeros(len(quads), dtype=int), [covered(places, quads, way, fine) for way in ways]
    for cells, faces, depths, turned_to in layers:
        front = np.concatenate([cells[1:] != cells[:-1], [True]])
        seen += np.bincount(faces[front & turned_to], minlength=len(quads))
    for layer in layers:
        cells, faces, depths, _ = [each[seen[layer[1]] > 0] for each in layer]
        over = (cells[1:] == cells[:-1]) & (faces[1:] != faces[:-1]) & (depths[1:] - depths[:-1] > 0.02)
        pairs, count = np.unique(np.column_stack([faces[:-1][over], faces[1:][over]]), axis=0, return_counts=True)
        for (far, near), much in zip(pairs, count):
            weight[int(far), int(near)] = weight.get((int(far), int(near)), 0) + int(much)
    kept = np.flatnonzero(seen > 0)
    is_kept = set(kept.tolist())
    after, waits, blocked = {i: [] for i in is_kept}, {i: 0 for i in is_kept}, {i: 0 for i in is_kept}
    for (far, near), much in weight.items():
        if far not in is_kept or near not in is_kept:
            continue
        back = weight.get((near, far), 0)
        if much <= back and not (much == back and far < near):
            continue
        after[far].append((near, much - back))
        waits[near] += 1
        blocked[near] += much - back
    middle = np.mean(ways, axis=0)
    depth = places[quads].mean(axis=1) @ middle
    ready = [(depth[i], i) for i in is_kept if not waits[i]]
    heapq.heapify(ready)
    done, order, circled = set(), [], 0
    while len(order) < len(is_kept):
        if ready:
            _, face = heapq.heappop(ready)
            if face in done:
                continue
        else:
            # A circle. The one that the fewest places want to be later goes first.
            face = min((i for i in is_kept if i not in done), key=lambda i: (blocked[i], depth[i], i))
            circled += blocked[face]
        done.add(face)
        order.append(face)
        for near, much in after[face]:
            waits[near] -= 1
            blocked[near] -= much
            if not waits[near] and near not in done:
                heapq.heappush(ready, (depth[near], near))
    if say:
        say(f'{len(order)} of {len(quads)} faces are seen, {circled} of {int(seen.sum())} places are in a circle')
    if wrong is not None:
        rank = np.full(len(quads), -1)
        rank[order] = np.arange(len(order))
        for cells, faces, depths, _ in layers:
            here = rank[faces] >= 0
            cells, faces, depths = cells[here], faces[here], depths[here]
            starts = np.flatnonzero(np.concatenate([[True], cells[1:] != cells[:-1]]))
            ends = np.append(starts[1:], len(cells)) - 1
            top = np.maximum.reduceat(rank[faces], starts)  # what is drawn last there
            place = np.flatnonzero(rank[faces] == np.repeat(top, ends - starts + 1))
            deep = np.full(len(starts), 1e9)
            np.minimum.at(deep, np.searchsorted(starts, place, side='right') - 1, depths[place])
            bad = depths[ends] - deep > 0.02
            for one in (faces[ends][bad], np.array(order)[top[bad]]):
                wrong += np.bincount(one, minlength=len(quads))
    rest = [i for i in range(len(quads)) if i not in is_kept]
    return order, rest


# --- All of it together ----------------------------------------------------------------------------------------------


class Figure:
    """One model in the making. It stands on the floor, or hangs on a wall. `views` are lists of directions to the viewer, one for every way it can be there, and each
    gets an order of its own. `flats` says how much of its depth is left there. With `halves=2` only its right half is made, and the other one is the same as in a mirror."""

    def __init__(self, name, on_wall=False, aside=True, rays=160, halves=2):
        self.name, self.halves = name, halves
        self.up, self.views, self.flats, self.rows = ((0, 0, 1), [south()], [1.0], 1.0) if not on_wall else (WALL_UP, *walls(), ROW)
        self.stands = STANDS if not on_wall else HANGS
        if not aside:  # only on northern walls
            self.views, self.flats, self.stands = self.views[:1], self.flats[:1], self.stands[:1]
        self.rays, self.ground = rays, not on_wall
        self.begun, self.grades = time.time(), []

    def say(self, text):
        print(f'[{self.name} {time.time() - self.begun:6.1f}s] {text}', flush=True)

    @staticmethod
    def mirrored(places, faces, middle):
        """Both halves. The corners in the middle belong to both."""
        other = np.arange(len(places)) + len(places)
        other[middle] = np.flatnonzero(middle)
        return np.vstack([places, places * (-1, 1, 1)]), np.vstack([faces, Figure.around_again(other[faces])])

    @staticmethod
    def around_again(faces):
        """Mirrored faces go around the other way."""
        out = faces[:, [0, 3, 2, 1]]
        three = faces[:, 2] == faces[:, 3]
        out[three] = faces[three][:, [0, 2, 1, 1]]
        return out

    def build(self, cages, tone, crease=0.70, soft=(), same=None, lit=None):
        """Adds a level from these cages. `tone(p, normal, open, out, paint)` is a number from 0 to 1 for the colour: from the light end of a paint to its dark one. `lit` is how
        much light gets to a place, as a function for each paint where the forms do not say it. The ridges of the forms in `soft` are round.
        `same` says which paints are only another polish of another one: between them light and tone go on."""
        first, places, faces, ways, paints, middle, hard = 0, [], [], [], [], [], set()
        round_ones = np.array([form in soft for cage in cages for form, _ in cage.skins])
        for cage in cages:
            q, f = cage.at, np.array(cage.faces)
            p = cage.there(q)
            corners = q[f]
            inside = corners + 0.12 * (corners.mean(axis=1, keepdims=True) - corners)
            way = np.zeros(corners.shape)
            for form in {form for form, _ in cage.skins}:
                some = np.flatnonzero([name == form for name, _ in cage.skins])
                if form not in cage.forms:
                    continue
                at = inside[some].reshape(-1, 3)
                for _ in range(2):
                    at = at - np.clip(cage.far(form, at), -0.4, 0.4)[:, None] * cage.way(form, at)
                # Its direction where the figure stands: from two places there
                step = cage.way(form, at, 0.05)
                aside = np.cross(step, np.where(np.abs(step[:, :1]) < 0.7, (1.0, 0, 0), (0, 1.0, 0)))
                other = np.cross(step, aside)
                here = cage.there(at)
                out = np.cross(cage.there(at + 0.01 * aside) - here, cage.there(at + 0.01 * other) - here)
                out *= np.sign(np.einsum('ij,ij->i', out, cage.there(at + 0.01 * step) - here))[:, None]
                way[some] = (out / np.maximum(length(out), 1e-12)[:, None]).reshape(-1, 4, 3)
            places.append(p), faces.append(f + first), ways.append(way), paints.append(np.array([paint for _, paint in cage.skins])), middle.append(cage.middle)
            hard |= {(a + first, b + first) for a, b in cage.hard}
            first += len(p)
        places, faces, ways, paints, middle = np.vstack(places), np.vstack(faces), np.vstack(ways), np.concatenate(paints), np.concatenate(middle) & (self.halves == 2)
        # What two cages share has one place, to the last bit.
        places = places[np.argmax(np.abs(places[:, None] - places[None]).max(axis=2) < 0.012, axis=1)]
        faces, ways, of = self.paired(places, *self.folded(places, faces, ways, paints), paints, hard)
        own, round_ones = paints[of], round_ones[of]
        paints = np.array([(same or {}).get(int(paint), int(paint)) for paint in own])
        self.whole, self.all_faces = self.mirrored(places, faces, middle) if self.halves == 2 else (places, faces)
        self.tree(self.whole, self.all_faces)
        flat = normals_of_faces(places, faces)
        part = self.parted(faces, hard)
        ways = self.smooth(places, faces, paints, flat, ways, round_ones, part)
        # Corners of one place and paint with about the same direction are one.
        groups, corner_of, by_place = [], np.empty((len(faces), 4), dtype=int), {}
        for number, (face, paint) in enumerate(zip(faces, paints)):
            for i, vertex in enumerate(face):
                if i == 3 and face[2] == face[3]:
                    corner_of[number, 3] = corner_of[number, 2]
                    continue
                for group in by_place.setdefault((int(vertex), int(paint), part[number, i]), []):
                    if groups[group][1] @ ways[number, i] / np.sqrt(max(groups[group][1] @ groups[group][1], 1e-12)) > crease:
                        groups[group][1] = groups[group][1] + ways[number, i]
                        break
                else:
                    group = len(groups)
                    by_place[int(vertex), int(paint), part[number, i]].append(group)
                    groups.append([int(vertex), ways[number, i].copy(), int(paint)])
                corner_of[number, i] = group
        place = places[[group[0] for group in groups]]
        normal = np.array([group[1] for group in groups])
        normal[middle[[group[0] for group in groups]], 0] = 0
        normal /= np.maximum(length(normal), 1e-12)[:, None]
        light, colour, normal = self.fitted(place, corner_of, paints, normal, flat, tone, cages)
        for paint, light_there in (lit or {}).items():
            some = np.array([group[2] == paint for group in groups])
            light[some] = np.clip(light_there(place[some], light[some]), 0, 1)
        count = len(place)
        both, quads = place, corner_of
        whole_quads = quads
        if self.halves == 2:
            both, whole_quads = np.vstack([place, place * (-1, 1, 1)]), np.vstack([quads, self.other_side(place, quads)])
        orders, wrong = [], np.zeros(len(whole_quads), dtype=int)
        for view, flat_there in zip(self.views, self.flats):
            orders.append(painters_order(both * (1, 1, flat_there), whole_quads, view, say=self.say, wrong=wrong))
        three = int((quads[:, 2] == quads[:, 3]).sum())
        triangles = self.halves * (2 * len(quads) - three)
        self.say(f'{triangles} triangles in {len(whole_quads)} faces ({self.halves * three} with three corners), {count} different corners{" of the right half" * (self.halves == 2)}, {int(wrong.sum() / 2)} places are drawn wrong')
        self.grades.append({'places': place, 'normals': normal, 'open': light, 'tone': colour, 'quads': quads, 'paints': own, 'orders': orders, 'triangles': triangles, 'rows': self.rows, 'halves': self.halves})

    @staticmethod
    def parted(faces, hard):
        """Hard edges divide the faces around a corner into parts: the number of its part for each corner of each face"""
        out, around = np.zeros((len(faces), 4), dtype=int), {}
        ends = {corner for side in hard for corner in side}
        for number, face in enumerate(faces.tolist()):
            ring = face if face[2] != face[3] else face[:3]
            for i, vertex in enumerate(ring):
                if vertex in ends:
                    around.setdefault(vertex, []).append((number, i, {ring[i - 1], ring[(i + 1) % len(ring)]}))
        for vertex, all_ in around.items():
            left, part = list(range(len(all_))), 0
            while left:
                part, some = part + 1, [left.pop(0)]
                for one in some:
                    for other in [k for k in left if any((min(vertex, w), max(vertex, w)) not in hard for w in all_[one][2] & all_[k][2])]:
                        left.remove(other)
                        some.append(other)
                for one in some:
                    out[all_[one][0], all_[one][1]] = part
        three = faces[:, 2] == faces[:, 3]
        out[three, 3] = out[three, 2]
        return out

    @staticmethod
    def smooth(places, faces, paints, flat, ways, round_ones, part):
        """Where the corners look: the way of the form there, or, where the few faces have left it, that of the faces of one paint around them, the large ones most"""
        q = places[faces]
        area, centre = length(np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])) / 2, q.mean(axis=1)
        around = {}
        for number, (face, paint) in enumerate(zip(faces, paints)):
            for vertex, its in {(vertex, its) for vertex, its in zip(face.tolist(), part[number].tolist())}:
                around.setdefault((vertex, int(paint), its), []).append(number)
        out = np.empty(ways.shape)
        for number, (face, paint) in enumerate(zip(faces, paints)):
            for i, vertex in enumerate(face):
                form, beside = ways[number, i], around[int(vertex), int(paint), int(part[number, i])]
                some = [other for other in beside if flat[other] @ flat[number] > 0.35 or (round_ones[number] and (centre[other] - places[vertex]) @ flat[number] < -0.02)]
                mean, all_of_them = unit((flat[some] * area[some, None]).sum(axis=0)), unit((flat[beside] * area[beside, None]).sum(axis=0))
                much = np.clip((max(form @ mean, form @ all_of_them if (flat[beside] @ form).min() > 0.15 else 0) - 0.6) / 0.25, 0, 1)
                out[number, i] = unit(form * much + mean * (1.0001 - much))
        return out

    def folded(self, places, faces, ways, paints):
        """The engine folds a face between its higher corners. They are the first and the third one here, wherever that is the same in all ways in which the figure can hang.
        Where the other fold is the right one, because half of the face would lie on its neighbours or the bend would go into the form, the face becomes two with three corners."""
        faces, ways = faces.copy(), ways.copy()
        up, deep = self.stands[0]
        high = (places * (1, 1, deep)) @ unit(up)
        h = high[faces]
        four = faces[:, 2] != faces[:, 3]
        turn = (h[:, 0] + h[:, 2] < h[:, 1] + h[:, 3]) & four
        faces[turn], ways[turn] = np.roll(faces[turn], -1, axis=1), np.roll(ways[turn], -1, axis=1)
        q = places[faces]
        apart = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        area = np.maximum(length(apart), 1e-9)

        def halves(corners):  # the smaller part of a half that looks the way of the whole: below 0 it lies on its neighbours
            return np.min([np.einsum('ij,ij->i', np.cross(q[:, b] - q[:, a], q[:, c] - q[:, a]), apart) / area ** 2 for a, b, c in corners], axis=0)
        here, there = halves(((0, 1, 2), (0, 2, 3))), halves(((1, 2, 3), (1, 3, 0)))
        # Where all its corners are equally high, the engine folds it between the other two.
        level = four & (np.abs(h[:, 0] + h[:, 2] - h[:, 1] - h[:, 3]) < 1e-3) & (there < 0.02) & (here > there)
        faces[level], ways[level], q[level] = np.roll(faces[level], -1, axis=1), np.roll(ways[level], -1, axis=1), np.roll(q[level], -1, axis=1)
        here[level], there[level] = there[level], here[level]
        # Corners look away from the form: two of them that look apart lie on a ridge, and a fold belongs along it.
        bend = np.abs(np.einsum('ij,ij->i', q[:, 1] - q[:, 0], apart)) / area * four
        along, across = np.einsum('ij,ij->i', ways[:, 0], ways[:, 2]), np.einsum('ij,ij->i', ways[:, 1], ways[:, 3])
        split = four & (((here < 0.02) & (there > here)) | ((bend > 0.12) & (across > along + 0.08) & (there > 0.05)))
        some = np.flatnonzero(split)
        both = [np.concatenate([kind[~split], kind[some][:, [1, 2, 3, 3]], kind[some][:, [1, 3, 0, 0]]]) for kind in (faces, ways)]
        self.say(f'{int((bend > 0.3).sum())} of {len(faces)} faces are bent by more than 0.3, the most {bend.max():.2f}, and {len(some)} are folded the other way')
        for i in np.flatnonzero(four & (np.maximum(here, there) < 0.02)):
            self.say(f'** half of a face lies on its neighbours either way, around {q[i].mean(axis=0).round(1).tolist()}')
        return both[0], both[1], np.concatenate([np.flatnonzero(~split), some, some])

    def paired(self, places, faces, ways, of, paints, hard):
        """Two faces with three corners that share a side become one with four, wherever the engine folds that along this side in every way in which the figure can stand or hang,
        or both lie in one plane: the same surface, and two corners fewer."""
        three, sides = faces[:, 2] == faces[:, 3], {}
        q = places[faces]
        flat = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
        flat /= np.maximum(length(flat), 1e-12)[:, None]
        highs = [(places * (1, 1, deep)) @ unit(np.array(up, dtype=float)) for up, deep in self.stands]
        for number in np.flatnonzero(three):
            for i in range(3):
                a, b = int(faces[number, i]), int(faces[number, (i + 1) % 3])
                sides.setdefault((min(a, b), max(a, b)), []).append((number, i, a < b))
        pairs = []
        for (low, high), both in sides.items():
            if len(both) != 2 or both[0][2] == both[1][2] or (low, high) in hard or paints[of[both[0][0]]] != paints[of[both[1][0]]]:
                continue
            (one, i, _), (two, j, _) = both
            a, b, c, d = faces[one, i], faces[one, (i + 1) % 3], faces[one, (i + 2) % 3], faces[two, (j + 2) % 3]
            level, more = flat[one] @ flat[two], [h[a] + h[b] - h[c] - h[d] for h in highs]
            p = places[[a, d, b, c]]
            whole = np.cross(p[2] - p[0], p[3] - p[1])
            convex = min(np.cross(p[1] - p[0], p[3] - p[0]) @ whole, np.cross(p[3] - p[2], p[1] - p[2]) @ whole) > 0.05 * (whole @ whole)
            if level > 0.35 and (min(more) > 0.02 or (level > 0.998 and convex)):
                pairs.append((-level, int(one), int(two), i, j, more[0] < 0))
        taken, new = set(), []
        for _, one, two, i, j, turned in sorted(pairs):
            if one in taken or two in taken:
                continue
            taken |= {one, two}
            a, b, c, d = (one, i), (one, (i + 1) % 3), (one, (i + 2) % 3), (two, (j + 2) % 3)
            ring = [a, d, b, c]
            way = [ways[one, i] + ways[two, (j + 1) % 3], ways[d], ways[one, (i + 1) % 3] + ways[two, j], ways[c]]
            way = [each / max(math.sqrt(each @ each), 1e-12) for each in way]  # flat ones have none yet
            if turned:
                ring, way = ring[1:] + ring[:1], way[1:] + way[:1]
            new.append(([faces[at] for at in ring], way, of[one]))
        if not new:
            return faces, ways, of
        left = np.array([number not in taken for number in range(len(faces))])
        self.say(f'{len(new)} pairs of the {int(three.sum())} faces with three corners are one face now')
        return np.vstack([faces[left], [each[0] for each in new]]), np.concatenate([ways[left], [each[1] for each in new]]), np.concatenate([of[left], [each[2] for each in new]])

    def tree(self, places, faces):
        from mathutils.bvhtree import BVHTree
        corners, sides = [tuple(p) for p in places], [tuple(int(i) for i in (f if f[2] != f[3] else f[:3])) for f in faces]
        sides = [t for f in sides for t in ((f,) if len(f) == 3 else ((f[0], f[1], f[2]), (f[0], f[2], f[3])))]
        if not self.ground:  # but a wall behind it
            sides.append(tuple(range(len(corners), len(corners) + 4)))
            corners += [(-90, -90, 0), (90, -90, 0), (90, 90, 0), (-90, 90, 0)]
        self.look = Look(BVHTree.FromPolygons(corners, sides), self.up, self.rays, ground=self.ground)

    def fitted(self, place, quads, paints, normal, flat, tone, cages):
        """The light, the tone and the directions of the corners with which all of the surface between them looks most like it should"""
        triangles = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
        of = np.tile(np.arange(len(quads)), 2)
        q = place[triangles]
        area = length(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])) / 2
        kept = area > 1e-6
        triangles, of, q, area = triangles[kept], of[kept], q[kept], area[kept]
        many = np.clip(np.ceil(area / 0.35), 3, 16).astype(int)
        number = np.repeat(np.arange(len(triangles)), many)
        step = np.arange(len(number)) + 0.5
        a, b = step * 0.7548776662466927 % 1, step * 0.5698402909980532 % 1
        over = a + b > 1
        a, b = np.where(over, 1 - a, a), np.where(over, 1 - b, b)
        parts = np.column_stack([1 - a - b, a, b])
        p, face, row = np.einsum('ij,ijk->ik', parts, q[number]), of[number], triangles[number]
        way = np.einsum('ij,ijk->ik', parts, normal[row])
        way /= np.maximum(length(way), 1e-9)[:, None]
        light = self.look.open(p, way, flat[face])
        colour = np.clip(tone(p, way, light, self.stands_out(p, cages, 0.9), paints[face]), 0, 1)
        weight, count = (area / many)[number], len(place)
        wanted = np.column_stack([light, colour])
        square, sums = np.zeros((count, count)), np.zeros((count, 2))
        for i in range(3):
            np.add.at(sums, row[:, i], (weight * parts[:, i])[:, None] * wanted)
            for j in range(3):
                np.add.at(square, (row[:, i], row[:, j]), weight * parts[:, i] * parts[:, j])
        # What is around each corner holds it a little.
        near = np.zeros((count, 3))
        for i in range(3):
            for j, one in enumerate((np.ones(len(p)), light, colour)):
                np.add.at(near[:, j], row[:, i], weight * parts[:, i] ** 2 * one)
        start = near[:, 1:] / np.maximum(near[:, :1], 1e-12)
        hold = 0.12 * np.diag(square) + 1e-6
        found = np.linalg.solve(square + np.diag(hold), sums + hold[:, None] * start)
        return np.clip(found[:, 0], 0, 1), np.clip(found[:, 1], 0, 1), normal

    @staticmethod
    def stands_out(places, cages, wide, count=40):
        """Above 0 for edges, below 0 for grooves, and 0 for what is even as far as `wide` around it. A face lies a little below its form in the middle, that does not count."""
        rays = sphere(count)
        q = np.vstack([places, (places[:, None] + rays[None] * wide).reshape(-1, 3)])
        far = np.min([cage.solid(q) for cage in cages], axis=0)
        return np.clip((far[len(places):].reshape(len(places), -1) - far[:len(places), None]) / wide, -1, 1).mean(axis=1)

    @staticmethod
    def other_side(place, quads):
        """The faces of the left half. Its corners have the numbers after those of the right one."""
        return Figure.around_again(quads + len(place))


def normals_of_faces(places, faces):
    q = places[faces]
    out = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
    return out / np.maximum(length(out), 1e-12)[:, None]


def south(beside=0.38, above=0.16):
    """Where the viewer is, as seen from something on the floor: in the south and high above, now a little to its left and now to its right."""
    return [unit((x, 0.559 + y, 0.829 - 0.6 * y)) for y in (-above, 0, above) for x in (-beside, -beside / 2, 0, beside / 2, beside)]


def unit(v):
    v = np.asarray(v, dtype=np.float64)
    return v / np.sqrt(v @ v)


# On a wall the drawing's rows are further apart than its columns. The scripts work with even pixels, so one row is so many of them.
ROW = 1.455
# A northern wall leans back a little, so up is not straight along it.
WALL_UP = unit((0, -1.4167, 0.3333))
# Up, and how much of its depth is left there. For what stands on the floor. For what hangs on a wall: on a northern one, on one at a side, where one looks along it, and on
# a southern one, which lies nearly flat.
STANDS = [((0, 0, 1), 1)]
HANGS = [(WALL_UP, 1), ((0, -1.4167, -0.253), 0.55), ((0, -0.24, 1), 1)]


def walls():
    """The same from what hangs on a wall: along it to the right, down it and out of it. One order is for the walls that one looks at, the other for those at the sides.
    There most of its depth is taken away (hangings.cpp), and at the western one it is the same as at the eastern one, but the other way round."""
    def ways(along, down, sides):
        along, down = np.asarray(along, dtype=np.float64), unit(down)
        out = np.cross(along, down)
        return [unit((v @ along, v @ down, v @ out)) for v in (np.array([x, 0.559 + y, 0.829 - 0.6 * y]) for y in (-0.16, 0, 0.16) for x in sides)]
    front = ways((1, 0, 0), (0, 0.3333, -1.4167), (-0.38, -0.19, 0, 0.19, 0.38)) + ways((-1, 0, 0), (0, -1, -0.3317), (-0.38, 0, 0.38))
    return [front, ways((0, 1, 0), (-0.5, 0, -1.4167), (-0.38, -0.25, -0.12, 0))], [1.0, 0.4]


def looking_up(p, tilt, foot=0.3):
    """The places as seen from a face on a wall that looks up to the viewer by so much: aside from its middle, down from its top, and out of it."""
    c, s = math.cos(tilt), math.sin(tilt)
    y, z = p[:, 1], p[:, 2] - foot
    return np.column_stack([p[:, 0], y * c + z * s, z * c - y * s])


def from_looking_up(q, tilt, foot=0.3):
    """The other way"""
    c, s = math.cos(tilt), math.sin(tilt)
    return np.column_stack([q[:, 0], q[:, 1] * c - q[:, 2] * s, q[:, 1] * s + q[:, 2] * c + foot])


# --- The file --------------------------------------------------------------------------------------------------------

MAGIC, VERSION = b'BEYM', 1
UNIT = 256  # of a pixel is the last bit of a place


def as_bytes_of_ways(normals):
    """A direction as two numbers: its place on an octahedron that is folded open."""
    n = normals / np.maximum(np.abs(normals).sum(axis=1), 1e-12)[:, None]
    x, y = n[:, 0].copy(), n[:, 1].copy()
    below = n[:, 2] < 0
    x[below], y[below] = ((1 - np.abs(n[:, 1])) * np.where(n[:, 0] < 0, -1, 1))[below], ((1 - np.abs(n[:, 0])) * np.where(n[:, 1] < 0, -1, 1))[below]
    return np.clip(np.rint(np.column_stack([x, y]) * 127), -127, 127).astype(np.int8)


def write(path, grades, views, script):
    """All numbers have the lowest byte first.

    "BEYM", version, grades, orders, halves (1 or 2: then the other half is the same, mirrored in the plane where x is 0), the first 8 bytes of the SHA-256 of
    the script and of this file; for each order the direction to the viewer (3 bytes). For each grade: corners and faces (16 bits each), then for every order how many faces are
    in it; all x, y and z of the corners (16 bits, 1/256 of a pixel), their directions, how open they are, their tones; the paints of the faces; their corners;
    and for every order the numbers of its faces, those of the mirrored half with the highest bit. Whatever no order has comes only in the views from other
    sides."""
    halves = grades[0].get('halves', 2)
    out = bytearray(MAGIC + bytes([VERSION, len(grades), len(views), halves]) + hashlib.sha256(Path(script).read_bytes() + Path(__file__).read_bytes()).digest()[:8])
    for view in views:
        out += np.rint(unit(np.mean(view, axis=0)) * 127).astype(np.int8).tobytes()
    out += bytes(-len(out) % 2)
    for grade in grades:
        count, faces = len(grade['places']), len(grade['quads'])
        out += struct.pack('<HH', count, faces)
        out += struct.pack(f'<{len(views)}H', *[len(order) for order, _ in grade['orders']])
        # What has other ways along its rows faces other ways there, too.
        rows = np.array([1, grade['rows'], 1])
        places = np.rint(grade['places'] / rows * UNIT)
        if np.abs(places).max() > 32767 or count > 32767 or faces > 32767:
            raise ValueError('it is too large')
        for axis in range(3):
            out += places[:, axis].astype('<i2').tobytes()
        ways = as_bytes_of_ways(grade['normals'] * rows)
        out += ways[:, 0].tobytes() + ways[:, 1].tobytes()
        out += np.rint(np.clip(grade['open'], 0, 1) * 255).astype(np.uint8).tobytes()
        out += np.rint(np.clip(grade['tone'], 0, 1) * 255).astype(np.uint8).tobytes()
        out += grade['paints'].astype(np.uint8).tobytes()
        out += bytes(faces % 2)
        out += grade['quads'].astype('<u2').tobytes()
        for order, _ in grade['orders']:
            order = np.array(order, dtype=np.int64)
            out += np.where(order >= faces, order - faces + 32768, order).astype('<u2').tobytes()
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_bytes(out)
    return len(out)


def arguments():
    return sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
