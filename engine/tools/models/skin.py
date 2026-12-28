"""One closed skin over soft forms, for figures that nobody draws face by face (sculpture.py has those).

A script says only the forms: for each part of the figure how far places are from it, below 0 inside, and how pale or dark it is there. A fine net is laid around all of them together, and then the side
goes that changes least, and the next one, until as many faces are left as the figure may have (Garland and Heckbert, "Surface simplification using quadric error metrics", 1997, and for the tone their
paper of 1998). Another tone counts like another place, so the pale edge of a brow keeps its corners as a step in the stone does. Where two parts meet there is a line, and it stays one.

What a drawing shows lies on a sheet (`Sheet`): aside, its row, and how far it stands out to the viewer. That is how a relief is made that leans back. The sheet moves each row to where it stands upright.
"""
import hashlib
import heapq
import math
from pathlib import Path

import numpy as np

import sculpture
from sculpture import STANDS, Cage, covered, curve, length, melt, near_line, outline, painters_order, rod

FOOT, DOWN, OUT = np.array((5.47, 17.9)), np.array((0.829, -0.559)), np.array((0.559, 0.829))  # y and z of the first row of a drawing, and the ways of one row down and of one out to the viewer
ROW = -FOOT @ DOWN  # the row in which one sees a place: ROW + DOWN @ (y, z)


def through(knots, row):
    """A soft line through nine numbers, one for every fourth row, and how much it changes with a row"""
    at, k = np.clip(np.asarray(row, dtype=np.float64) / 4, 0, 7.99999), np.asarray(knots, dtype=np.float64)
    i = at.astype(int)
    part, a, b = at - i, k[i], k[i + 1]
    leaves, arrives = np.where(i > 0, (b - k[np.maximum(i - 1, 0)]) / 2, b - a), np.where(i < 7, (k[np.minimum(i + 2, 8)] - a) / 2, b - a)
    square, cube = 3 * (b - a) - 2 * leaves - arrives, 2 * (a - b) + leaves + arrives
    return a + part * (leaves + part * (square + part * cube)), (leaves + part * (2 * square + part * 3 * cube)) / 4


class Sheet:
    """A drawing that stands up. What stands out of it by `at` goes through these places, each a row and how high that is over the floor. Everything moves only along the way to the viewer, so from
    above one sees each row just where it is drawn, and what covers what stays the same."""

    def __init__(self, knots, at=0.0):
        line = curve([(row, high, 0.0) for row, high in knots], 8)[:, :2]
        line = np.vstack([line[0] + 12 * unit(line[0] - line[1]), line, line[-1] + 12 * unit(line[-1] - line[-2])])
        line = line[np.argsort(line[:, 0])]
        south = (line[:, 0] - ROW - DOWN[1] * line[:, 1]) / DOWN[0]
        moved = (np.column_stack([south, line[:, 1]]) - FOOT) @ OUT - at
        # Few numbers say how far each row has moved, for the view needs them as well (`Lean`).
        knots = np.interp(np.arange(0, 33, 4.0), line[:, 0], moved).round(1)
        self.rows = np.arange(-12, 44.1, 0.25)
        more, turns = through(knots, np.clip(self.rows, 0, 32))
        self.moved = more + turns * (self.rows - np.clip(self.rows, 0, 32))
        self.asked = None, None

    def flat(self, p):
        """Where places of the room lie in the drawing: aside, row, and how far they stand out"""
        if self.asked[0] is not p:  # All parts of a figure ask for the same places, one after the other.
            row = ROW + p[:, 1:] @ DOWN
            self.asked = p, np.column_stack([p[:, 0], row, (p[:, 1:] - FOOT) @ OUT - np.interp(row, self.rows, self.moved)])
        return self.asked[1]

    def there(self, q):
        """And the other way"""
        q = np.atleast_2d(np.asarray(q, dtype=np.float64))
        return np.column_stack([q[:, 0], FOOT + np.outer(q[:, 1], DOWN) + np.outer(q[:, 2] + np.interp(q[:, 1], self.rows, self.moved), OUT)])


def unit(v):
    return v / max(math.sqrt(v @ v), 1e-12)


def beside(form, low, high, room=2.5):
    """The same form, asked only near its box: further away it is enough to know how far that is."""
    low, high = np.asarray(low, dtype=np.float64) - room, np.asarray(high, dtype=np.float64) + room

    def far(p):
        out = length(np.maximum(np.maximum(low - p, p - high), 0)) + room * 0.8
        some = np.flatnonzero(((p > low) & (p < high)).all(axis=1))
        if some.size:
            out[some] = form(p[some])
        return out
    return far


def softened(dots, times=1):
    """An outline without its corners"""
    dots = np.asarray(dots, dtype=np.float64)
    for _ in range(times):
        after = np.roll(dots, -1, axis=0)
        dots = np.stack([0.75 * dots + 0.25 * after, 0.25 * dots + 0.75 * after], axis=1).reshape(-1, 2)
    return dots


def oval(x, row, wide, high, count=20):
    at = np.arange(count) * 2 * np.pi / count
    return np.column_stack([x + wide * np.cos(at), row + high * np.sin(at)])


def few(dots, most):
    """An outline without the corners that stand out of it by less than `most`"""
    dots = [np.asarray(dot, dtype=np.float64) for dot in dots]
    while len(dots) > 4:
        off = []
        for i, dot in enumerate(dots):
            (x, y), (across, down) = dots[(i + 1) % len(dots)] - dots[i - 1], dot - dots[i - 1]
            off.append(abs(x * down - y * across) / max(math.hypot(x, y), 1e-9))
        if min(off) > most:
            break
        dots.pop(int(np.argmin(off)))
    return np.array(dots)


def round_it(left, middle=16):
    """The outline whose left half this is, from the bottom up, aside from the middle"""
    half = [(middle - x, row) for x, row in left]
    return [(-x, row) for x, row in half] + half[::-1]


def on(sheet, form):
    """A form that is said in the drawing, for places of the room"""
    return lambda p: form(sheet.flat(p))


def of(*forms, soft=0.0):
    """Several forms as one part"""
    def far(p):
        out = forms[0](p)
        for form in forms[1:]:
            out = melt(out, form(p), soft)
        return out
    return far


def raised(p, foot=3):
    """Where places stand for a camera behind the player (stand_up in sculptures.cpp). From above one sees as height how far back something lies, and a crown goes back from the brow. Seen from the
    front that height would be missing. So there all is higher the further back it is, and the crown stands above the brow: the figure looks as it is drawn. What lies behind it is made with these places. `foot` is
    how high its foot is."""
    beyond = 4.94 - foot / 1.483
    high = foot + (p[:, 2] - foot) * (28 + beyond) / np.maximum(p[:, 1] + beyond, 1)
    over = np.maximum(high - 22, 0)
    return np.column_stack([p[:, 0], p[:, 1] + 0.455 * np.where(over < 11, over * over / 22, over - 5.5), high])


def standing(*rows, at, foot=3):
    """A sheet by its rows and how far south they are for that camera"""
    given, knots = np.array(sorted(rows), dtype=np.float64), []
    every = np.unique(np.concatenate([given[:, 0], np.arange(given[0, 0], given[-1, 0], 2.0)]))
    for row, south in zip(every, np.interp(every, *given.T)):
        low, high = -2.0, 34.0
        for _ in range(40):
            y = (low + high) / 2
            low, high = (y, high) if raised(np.array([(0, y, (5.47 + 0.829 * y - row) / 0.559)]), foot)[0, 1] < south else (low, y)
        knots.append((row, (5.47 + 0.829 * low - row) / 0.559))
    return Sheet(knots, at)


class Lean:
    """How much further out than in its drawing a figure stands, row by row: as the sheet that its front stands on. From above the view takes that away (lie_back in sculptures.cpp), so its outline, its size and all
    light on it are those of the drawing. The numbers for the rows 0, 4, 8 and so on stand there, too."""

    def __init__(self, sheet):
        self.knots = np.interp(np.arange(0, 33, 4.0), sheet.rows, sheet.moved).round(1)

    def __call__(self, row):
        return through(self.knots, row)

    def drawn(self, p):
        """Where places lie in the drawing"""
        row = ROW + p[:, 1:] @ DOWN
        return np.column_stack([p[:, 0], row, (p[:, 1:] - FOOT) @ OUT - self(row)[0]])

    def back(self, p):
        """Where the view has them from above, laid back into the drawing (lie_back in sculptures.cpp). Only there does it matter in which order their faces are drawn."""
        return p - np.outer(self(ROW + p[:, 1:] @ DOWN)[0], (0, *OUT))

    def light_of_drawing(self, grade, faces):
        """What is laid by hand faces where it does in the drawing. Its faces are flat and the sheet is bent, so where they stand they are not quite as it is."""
        quads, p = grade['quads'][faces], self.drawn(grade['places'])
        q, turns = p[quads], self(p[:, 1])[1]
        flat, way = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1]), np.zeros((len(p), 3))
        for i in range(4):
            kept = slice(None) if i < 3 else quads[:, 3] != quads[:, 2]
            np.add.at(way, quads[kept, i], flat[kept])
        some = np.unique(quads)
        way = way[some] / np.maximum(length(way[some]), 1e-12)[:, None]
        way = np.column_stack([way[:, :1], np.outer(way[:, 1] - turns[some] * way[:, 2], DOWN) + np.outer(way[:, 2], OUT)])
        grade['normals'][some] = way / length(way)[:, None]


def behind(sheet, form, out, north, edge, foot=3):
    """What stands behind a drawing, from so far before its sheet to so far north, with a round edge there. `form` says how far places of the drawing are from its outline."""
    def far(p):
        q = raised(p, foot)
        return np.maximum(rounded(form(np.column_stack([q[:, 0], 28.7 - 0.559 * q[:, 2]])), north - q[:, 1], edge), sheet.flat(p)[:, 2] - out)
    return far


def in_drawing(q, knots):
    """How far aside of a bent line one sees places, how far out that line is there, and how thick"""
    k = curve(knots, 4)
    far, along = near_line(q * (1, 1, 0), [(*knot[:2], 0.0) for knot in knots])
    at = np.linspace(0, 1, len(k))
    return far, np.interp(along, at, k[:, 2]), np.interp(along, at, k[:, 3])


def line(sheet, knots, more=0.0, down=0.0, two=False):
    """A soft rod through (aside, row, out, half its thickness). `down`: it stands on what lies so far behind it, and no gap is below. `two`: there is another one at the other side."""
    k = np.array(knots, dtype=np.float64)
    k[:, 3] += more
    if two and k[:, 0].sum() < 0:
        k[:, 0] *= -1
    wide = k[:, 3].max()

    def far(q):
        out = rod(q, k)
        if down:
            aside, high, thick = in_drawing(q, k)
            out = np.minimum(out, np.maximum(aside - thick, np.maximum(q[:, 2] - high, high - down - q[:, 2])))
        return out
    near = beside(far, k[:, :3].min(axis=0) - wide - np.array((0, 0, down)), k[:, :3].max(axis=0) + wide)
    return on(sheet, (lambda q: near(np.column_stack([np.abs(q[:, 0]), q[:, 1:]]))) if two else near)


def cut(sheet, dots, low, high, edge, bulge=0.0):
    """What an outline goes around (`plate`)"""
    dots = np.asarray(dots, dtype=np.float64)
    return on(sheet, beside(lambda q: plate(q, dots, low, high, edge, bulge), (*dots.min(axis=0), low), (*dots.max(axis=0), high + bulge)))


def egg(p, at, size, full=2.6):
    """As `ball`, but fuller towards its corners"""
    q = np.abs(p - np.asarray(at)) / np.asarray(size)
    far = np.maximum((q ** full).sum(axis=1), 1e-9) ** (1 / full)
    return (far - 1) / np.maximum(length((q / far[:, None]) ** (full - 1) / np.asarray(size)), 1e-3)


def rounded(a, b, edge):
    """What lies in both, with a round edge between them"""
    a, b = a + edge, b + edge
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - edge


def plate(q, dots, low, high, edge, bulge=0.0):
    """What an outline in the drawing goes around, from one number out of it to another. Its edge is round, and its middle stands out by `bulge` more."""
    inside = outline(q[:, :2], dots)
    if bulge:
        deep = -outline(np.asarray(dots).mean(axis=0)[None], dots)[0]
        high = high + bulge * (1 - np.square(1 - np.clip(-inside / deep, 0, 1)))
    return rounded(inside, np.maximum(q[:, 2] - high, low - q[:, 2]), edge)


def net(far, low, high, step, half):
    """A fine net where `far` is 0: its corners and its faces with four of them, which go around counterclockwise as seen from outside. Of a figure with two equal halves it is
    the right one, and its first corners lie in the middle."""
    low, high = np.array(low, dtype=np.float64), np.array(high, dtype=np.float64)
    if half:
        low[0] = -step / 2
    count = np.ceil((high - low) / step).astype(int) + 1
    axes = [low[k] + step * np.arange(count[k]) for k in range(3)]
    values, block = np.full(count, 9.0), 4
    starts = np.stack(np.meshgrid(*[np.arange(0, n, block) for n in count], indexing='ij'), axis=-1).reshape(-1, 3)
    middle = low + step * (starts + (block - 1) / 2)
    at_middle = far(middle)
    near = np.abs(at_middle) < 2.2 * step * (block - 1) / 2 * math.sqrt(3) + step
    for start, value in zip(starts[~near], at_middle[~near]):
        values[start[0]:start[0] + block, start[1]:start[1] + block, start[2]:start[2] + block] = math.copysign(9.0, value)
    inner = np.stack(np.meshgrid(*[np.arange(block)] * 3, indexing='ij'), axis=-1).reshape(-1, 3)
    some = (starts[near][:, None] + inner[None]).reshape(-1, 3)
    some = some[(some < count).all(axis=1)]
    for part in np.array_split(some, max(1, len(some) // 60000)):
        values[tuple(part.T)] = far(low + step * part)
    cells = count - 1
    number = lambda i: (i[:, 0] * cells[1] + i[:, 1]) * cells[2] + i[:, 2]
    total, sums, quads = np.zeros(cells.prod()), np.zeros((cells.prod(), 3)), []
    for axis in range(3):
        b, c = (axis + 1) % 3, (axis + 2) % 3
        one = np.take(values, np.arange(count[axis] - 1), axis=axis)
        two = np.take(values, np.arange(1, count[axis]), axis=axis)
        at = np.argwhere((one < 0) != (two < 0))
        f0, f1 = one[tuple(at.T)], two[tuple(at.T)]
        place = low + step * at
        place[:, axis] += step * f0 / (f0 - f1)
        ring = []
        for db, dc in ((-1, -1), (0, -1), (0, 0), (-1, 0)):
            cell = at.copy()
            cell[:, b] += db
            cell[:, c] += dc
            kept = ((cell >= 0) & (cell < cells)).all(axis=1)
            name = np.where(kept, number(np.clip(cell, 0, cells - 1)), -1)
            total += np.bincount(name[kept], minlength=len(total))
            for k in range(3):
                sums[:, k] += np.bincount(name[kept], place[kept, k], minlength=len(total))
            ring.append(name)
        ring = np.stack(ring, axis=1)
        ring[f0 >= 0] = ring[f0 >= 0][:, ::-1]
        quads.append(ring[(ring >= 0).all(axis=1)])
    quads = np.vstack(quads)
    used, quads = np.unique(quads, return_inverse=True)
    places = sums[used] / total[used][:, None]
    if half:
        places[np.abs(places[:, 0]) < 0.02 * step, 0] = 0
    return places, quads.reshape(-1, 4)


def ways_from(far, p, step=0.02):
    """Which way it goes out there, and how fast the distance grows that way"""
    corners = np.array([(1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)], dtype=np.float64)
    out = np.zeros((len(p), 3))
    for corner in corners:
        out += np.outer(far(p + step * corner), corner)
    return out / (4 * step)


def onto(far, p, still=None, rounds=5, most=0.25):
    """Pulls places onto where `far` is 0. `still`: those that lie in the middle and stay there"""
    for _ in range(rounds):
        value, way = far(p), ways_from(far, p)
        if still is not None:
            way[still, 0] = 0
        step = -way * (value / np.maximum(np.einsum('ij,ij->i', way, way), 0.05))[:, None]
        p = p + step * np.minimum(1, most / np.maximum(length(step), 1e-9))[:, None]
    return p


def settled(quads, part, small):
    """No part has a few loose faces in another one."""
    count = part.max() + 1
    ends = np.sort(np.stack([quads, np.roll(quads, -1, axis=1)], axis=2).reshape(-1, 2), axis=1)
    order = np.lexsort((ends[:, 1], ends[:, 0]))
    ends, of = ends[order], np.repeat(np.arange(len(quads)), 4)[order]
    beside = np.flatnonzero((ends[1:] == ends[:-1]).all(axis=1))
    one, two = of[beside], of[beside + 1]

    def votes(part):
        out = np.zeros((len(quads), count), dtype=int)
        np.add.at(out, (one, part[two]), 1)
        np.add.at(out, (two, part[one]), 1)
        return out
    for _ in range(4):
        much = votes(part)
        most = much.argmax(axis=1)
        part = np.where((much[np.arange(len(part)), part] <= 1) & (much.max(axis=1) >= 3), most, part)
    for _ in range(3):
        same = part[one] == part[two]
        piece = pieces(len(quads), one[same], two[same])
        loose = np.bincount(piece, minlength=len(quads))[piece] < small
        if not loose.any():
            break
        much = np.zeros((len(quads), count), dtype=int)
        for a, b in ((one, two), (two, one)):
            across = piece[a] != piece[b]
            np.add.at(much, (piece[a][across], part[b][across]), 1)
        part = np.where(loose & (much[piece].max(axis=1) > 0), much[piece].argmax(axis=1), part)
    return part


def shortest(places, faces):
    """The shortest side at each corner"""
    out = np.full(len(places), np.inf)
    for i in range(faces.shape[1]):
        one, two = faces[:, i], faces[:, (i + 1) % faces.shape[1]]
        for corner in (one, two):
            np.minimum.at(out, corner, length(places[one] - places[two]))
    return out


def alike(quads, part, some):
    """Each patch of these faces is one part, the one that most of it is."""
    ends = np.sort(np.stack([quads, np.roll(quads, -1, axis=1)], axis=2).reshape(-1, 2), axis=1)
    order = np.lexsort((ends[:, 1], ends[:, 0]))
    ends, of = ends[order], np.repeat(np.arange(len(quads)), 4)[order]
    same = np.flatnonzero((ends[1:] == ends[:-1]).all(axis=1))
    one, two = of[same], of[same + 1]
    both = some[one] & some[two]
    piece = pieces(len(quads), one[both], two[both])
    much = np.zeros((len(quads), part.max() + 1), dtype=int)
    np.add.at(much, (piece[some], part[some]), 1)
    return np.where(some, much[piece].argmax(axis=1), part)


def shown(quads, seen):
    """All faces but those of the hollows inside, which nobody sees any of"""
    ends = [(quads[:, i], quads[:, (i + 1) % 4]) for i in range(4)]
    piece = pieces(quads.max() + 1, np.concatenate([a for a, _ in ends]), np.concatenate([b for _, b in ends]))[quads[:, 0]]
    best = np.zeros(quads.max() + 1)
    np.maximum.at(best, piece, seen)
    return best[piece] > 0.1


def pieces(count, one, two):
    """Which of these hang together, by the lowest number in each piece"""
    piece = np.arange(count)
    while True:
        low, after = np.minimum(piece[one], piece[two]), piece.copy()
        np.minimum.at(after, one, low)
        np.minimum.at(after, two, low)
        after = after[after]
        if (after == piece).all():
            return piece
        piece = after


class Forms(Cage):
    """`forms` are the parts by name, functions that say for places where the figure stands how far they are from it. `cuts` are hollows: the name of the form that says how far it is into the stone
    around one, and the parts that it is cut out of. Without `half` its two halves are not the same."""

    def __init__(self, forms, half=True, cuts=None):
        super().__init__(forms)
        names = list(forms)
        self.half, self.cuts = half, [(names.index(wall), [names.index(name) for name in parts]) for wall, parts in (cuts or {}).items()]

    def raw(self, p):
        return np.array([form(p) for form in self.forms.values()])

    def together(self, p):
        """How far places are from the figure, and which of its parts is there"""
        raw = self.raw(p)
        far = raw.copy()
        for wall, parts in self.cuts:
            far[parts] = np.maximum(far[parts], raw[wall])
            far[wall] = 99
        which = far.argmin(axis=0)
        for wall, parts in self.cuts:
            which = np.where(np.isin(which, parts) & (raw[wall] > raw[which, np.arange(len(p))]), wall, which)
        return far.min(axis=0), which

    def solid(self, p):
        return self.together(np.column_stack([np.abs(p[:, 0]), p[:, 1:]]) if self.half else p)[0]

    def which(self, p):
        return self.together(np.column_stack([np.abs(p[:, 0]), p[:, 1:]]) if self.half else p)[1]

    def far(self, name, q):
        return self.forms[name](np.column_stack([np.abs(q[:, 0]), q[:, 1:]]) if self.half else q)


class Skin(Forms):
    """A net around its forms (`Forms`). `tone(p, part)` is how pale (0) or dark (1) a part is there, and `worth(p, normal, part)` how much a place counts, with the number of the part in `forms`.
    `counts` says how much a place counts that the game shows, one that only a camera behind the player sees, and one that has to be walked around. `box` is where the figure stands. What lies below `foot` stands on something and is left out."""

    def __init__(self, forms, tone, worth, box, faces, step=0.3, half=True, foot=None, cuts=None, small=10, say=print, counts=(1, 0.8, 0.35), **how):
        super().__init__(forms, half, cuts)
        names, self.counts = list(forms), counts
        if foot is not None:
            box = (*box[0][:2], foot - step / 2), box[1]
        places, quads = net(self.solid, *box, step, half)
        still = places[:, 0] == 0 if half else np.zeros(len(places), dtype=bool)
        ends = places[:, 2] < foot + step / 2 if foot is not None else np.zeros(len(places), dtype=bool)
        kept = ~ends[quads].all(axis=1)
        quads = quads[kept]

        def on_foot(p):  # Its lowest corners lie on what it stands on.
            p[:, 2] = np.where(ends, foot, np.maximum(p[:, 2], foot + 0.25 * step)) if foot is not None else p[:, 2]
            return p
        places = on_foot(onto(self.solid, places, still, 3, 0.5 * step))
        part = settled(quads, self.which(places[quads].mean(axis=1)), small)
        places = on_foot(self.on_borders(places, quads, part, still, 0.6 * step))
        # What nobody sees gets few faces, and no lines.
        seen = self.seen(places, quads)
        kept = shown(quads, seen)
        quads, part, seen = quads[kept], part[kept], seen[kept]
        part = alike(quads, part, seen < 0.1)
        a, b, c, d = quads.T
        short = length(places[a] - places[c]) <= length(places[b] - places[d])
        triangles = np.vstack([np.where(short[:, None], quads[:, [0, 1, 2]], quads[:, [0, 1, 3]]), np.where(short[:, None], quads[:, [0, 2, 3]], quads[:, [1, 2, 3]])])
        part, seen = np.tile(part, 2), np.tile(seen, 2)
        say(f'a net of {len(triangles)} triangles, {(seen < 0.1).mean():.1%} of them never seen')
        places, triangles, part = fewer(places, triangles, part, still, tone, lambda p, normal, its: worth(p, normal, its) * (seen if len(p) == len(seen) else 1), faces, **how)
        still = places[:, 0] == 0 if half else np.zeros(len(places), dtype=bool)
        places, triangles, part = without_short_sides(self.fitted_to(places, triangles, part, still, foot), triangles, part)
        triangles = self.turned_sides(places, triangles, part)
        for i, place in enumerate(places):
            self.point(f'v{i}', *place, free=True)
        q = places[triangles]
        sides = np.sort(np.stack([length(q[:, i] - q[:, (i + 1) % 3]) for i in range(3)]), axis=0)
        say(f'the shortest sides are {np.sort(sides[0])[:6].round(3).tolist()}, the thinnest faces {np.sort(length(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])) / sides[2])[:6].round(3).tolist()}')
        rings, part = joined(places, triangles, part)
        for corners, its in zip(rings, part.tolist()):
            self.face(names[its], its, corners)
        say(f'{len(triangles)} of them are left, in {len(rings)} faces')

    def seen(self, places, quads):
        """How much each face counts for those who look at it: 1 where the game shows it, less where only a camera behind the player does, still less where one has to walk around it, and next to
        nothing where nobody sees it."""
        from mathutils.bvhtree import BVHTree
        q = places[quads]
        middle, flat = q.mean(axis=1), np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        flat /= np.maximum(length(flat), 1e-12)[:, None]
        both = np.vstack([places, places * (-1, 1, 1)]) if self.half else places
        tree = BVHTree.FromPolygons(both.tolist(), quads.tolist() + ((quads + len(places)).tolist() if self.half else []))
        out, start = np.full(len(quads), 0.03), (middle + 0.03 * flat)
        for much, ways in zip(self.counts, ([(x, 56) for x in (-25, 0, 25)], [(x, y) for x in (-60, -30, 0, 30, 60) for y in (12, 32)], [(x, y) for x in (90, 120, 150, 180, 210, 240, 270) for y in (12, 40)] + [(0, 88)])):
            for around, above in ways:
                way = np.array([math.sin(math.radians(around)) * math.cos(math.radians(above)), math.cos(math.radians(around)) * math.cos(math.radians(above)), math.sin(math.radians(above))])
                for i in np.flatnonzero((out < much) & (flat @ way > 0.05)):
                    if tree.ray_cast(start[i], way)[0] is None:
                        out[i] = much
        return out

    def turned_sides(self, places, faces, part, rounds=4):
        """Two faces with three corners can lie along either way across the four corners they have together. They take the one that is nearer to the form, and of two equal ones that with the better faces."""
        faces = faces.copy()
        for _ in range(rounds):
            sides = {}
            for number, ring in enumerate(faces.tolist()):
                for i in range(3):
                    sides.setdefault((min(ring[i], ring[(i + 1) % 3]), max(ring[i], ring[(i + 1) % 3])), []).append((number, i))
            rows = [(*one, *two) for one, two in (both for both in sides.values() if len(both) == 2) if part[one[0]] == part[two[0]]]
            one, i, two, j = np.array(rows).T
            a, b, c, d = faces[one, i], faces[one, (i + 1) % 3], faces[one, (i + 2) % 3], faces[two, (j + 2) % 3]
            free = np.array([(min(x, y), max(x, y)) not in sides for x, y in zip(c.tolist(), d.tolist())])
            pa, pb, pc, pd = places[[a, b, c, d]]
            flat = lambda x, y, z: np.cross(y - x, z - x)
            old, new = (flat(pa, pb, pc), flat(pb, pa, pd)), (flat(pa, pd, pc), flat(pd, pb, pc))
            size = [np.maximum(length(n), 1e-12) for n in (*old, *new)]
            way = old[0] / size[0][:, None] + old[1] / size[1][:, None]
            way /= np.maximum(length(way), 1e-12)[:, None]
            free &= (np.einsum('ij,ij->i', new[0], way) > 0.5 * size[2]) & (np.einsum('ij,ij->i', new[1], way) > 0.5 * size[3])
            form = lambda x, y, z, much: 3.4641 * much / (length(y - x) ** 2 + length(z - x) ** 2 + length(z - y) ** 2 + 1e-12)
            before = np.minimum(form(pa, pb, pc, size[0]), form(pb, pa, pd, size[1]))
            after = np.minimum(form(pa, pd, pc, size[2]), form(pd, pb, pc, size[3]))
            gain = np.abs(self.solid((pa + pb) / 2)) - np.abs(self.solid((pc + pd) / 2)) + 0.12 * (np.minimum(after, 0.4) - np.minimum(before, 0.4))
            taken, turned = set(), 0
            for k in np.argsort(-gain):
                if gain[k] < 0.02:
                    break
                if free[k] and one[k] not in taken and two[k] not in taken:
                    taken |= {one[k], two[k]}
                    faces[one[k]], faces[two[k]] = (a[k], d[k], c[k]), (d[k], b[k], c[k])
                    turned += 1
            if not turned:
                break
        return faces

    @staticmethod
    def meetings(faces, part):
        """The corners where two or three parts meet, by these parts"""
        meets, out = {}, {}
        for ring, its in zip(faces.tolist(), part.tolist()):
            for corner in ring:
                meets.setdefault(corner, set()).add(its)
        for corner, its in meets.items():
            if 1 < len(its) < 4:
                out.setdefault(tuple(sorted(its)), []).append(corner)
        return out

    def on_borders(self, places, faces, part, still, most):
        """The corners between parts lie where all of these end. None goes far enough to meet its neighbour."""
        places, forms = places.copy(), list(self.forms)
        room = np.minimum(most, 0.3 * shortest(places, faces))
        for its, some in self.meetings(faces, part).items():
            some = np.array(some)
            start = p = places[some]
            for _ in range(4):
                f = np.column_stack([self.far(forms[k], p) for k in its])
                way = np.stack([ways_from(lambda q, k=k: self.far(forms[k], q), p) for k in its], axis=1)
                way[still[some], :, 0] = 0
                a = np.einsum('nik,njk->nij', way, way) + 0.03 * np.eye(len(its))
                step = -np.einsum('nik,ni->nk', way, np.linalg.solve(a, f[:, :, None])[:, :, 0])
                p = p + step * np.minimum(1, 0.1 / np.maximum(length(step), 1e-9))[:, None]
            off = p - start
            places[some] = start + off * np.minimum(1, room[some] / np.maximum(length(off), 1e-9))[:, None]
        return places

    def fitted_to(self, places, faces, part, still, foot, rounds=4):
        """A flat face lies inside of what is round. Its corners go out by half of that, so the outline is as large as that of the forms."""
        far = self.solid
        ends = still | (places[:, 2] <= foot + 1e-6 if foot is not None else np.zeros(len(places), dtype=bool))
        lines = np.zeros(len(places), dtype=bool)
        for some in self.meetings(faces, part).values():
            lines[some] = True
        parts = np.array([(1, 1, 1), (4, 1, 1), (1, 4, 1), (1, 1, 4)], dtype=np.float64)
        parts /= parts.sum(axis=1, keepdims=True)
        begun, room = places, 0.3 * shortest(places, faces)
        for _ in range(rounds):
            places = np.where(lines[:, None], places, onto(far, places, still, 1, 0.1))
            places = self.on_borders(places, faces, part, still, 0.1)
            places = begun + (places - begun) * np.minimum(1, room / np.maximum(length(places - begun), 1e-9))[:, None]
            if foot is not None:
                places[ends & ~still, 2] = foot
                places[:, 2] = np.maximum(places[:, 2], foot)
        q = places[faces]
        flat = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
        off, weight = np.zeros(len(places)), np.zeros(len(places))
        for one in parts:
            value = -far(np.einsum('j,ijk->ik', one, q)) * length(flat)
            for j in range(3):
                np.add.at(off, faces[:, j], value * one[j])
                np.add.at(weight, faces[:, j], length(flat) * one[j])
        way = ways_from(far, places)
        way[still, 0] = 0
        way[ends & ~still, 2] = 0
        way /= np.maximum(length(way), 1e-9)[:, None]
        return places + way * (np.minimum(np.clip(0.6 * off / np.maximum(weight, 1e-9), -0.05, 0.3), room) * ~lines)[:, None]


def without_short_sides(places, faces, part, least=0.06):
    """Corners that all but lie on each other are one. A face between them is gone, and so are two that would lie back to back."""
    one, two = faces.ravel(), np.roll(faces, -1, axis=1).ravel()
    short = length(places[one] - places[two]) < least
    faces = pieces(len(places), one[short], two[short])[faces]
    kept = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])
    faces, part = faces[kept], part[kept]
    _, same, count = np.unique(np.sort(faces, axis=1), axis=0, return_inverse=True, return_counts=True)
    single = count[same.ravel()] == 1
    used, faces = np.unique(faces[single], return_inverse=True)
    return places[used], faces.reshape(-1, 3), part[single]


def joined(places, faces, part):
    """Two faces with three corners become one with four where the engine folds that along the side they share: between its two higher corners. Those with the fewest choices go first."""
    q = places[faces]
    flat = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    flat /= np.maximum(length(flat), 1e-12)[:, None]
    highs, sides = [(places * (1, 1, deep)) @ np.array(up, dtype=float) for up, deep in STANDS], {}
    for number, ring in enumerate(faces.tolist()):
        for i in range(3):
            a, b = ring[i], ring[(i + 1) % 3]
            sides.setdefault((min(a, b), max(a, b)), []).append((number, i))
    could = {}
    for both in sides.values():
        if len(both) != 2 or part[both[0][0]] != part[both[1][0]]:
            continue
        (one, i), (two, j) = both
        a, b, c, d = faces[one][i], faces[one][(i + 1) % 3], faces[one][(i + 2) % 3], faces[two][(j + 2) % 3]
        p = places[[a, d, b, c]]
        whole = np.cross(p[2] - p[0], p[3] - p[1])
        lies = min(np.cross(p[2] - p[0], p[3] - p[0]) @ whole, np.cross(p[1] - p[0], p[2] - p[0]) @ whole) > 0.04 * (whole @ whole)
        if flat[one] @ flat[two] > 0.3 and lies and min(h[a] + h[b] - h[c] - h[d] for h in highs) > 0.02:
            could.setdefault(one, {})[two] = (a, d, b, c)
            could.setdefault(two, {})[one] = (a, d, b, c)
    rings, of, taken = [], [], set()
    ready = [(len(others), number) for number, others in could.items()]
    heapq.heapify(ready)
    while ready:
        count, one = heapq.heappop(ready)
        if one in taken or count != len(could[one]) or not count:
            continue
        two = min(could[one], key=lambda other: (len(could[other]), -(flat[one] @ flat[other])))
        rings.append([int(corner) for corner in could[one][two]])
        of.append(part[one])
        for gone in (one, two):
            taken.add(gone)
            for other in could[gone]:
                if other not in taken:
                    could[other].pop(gone, None)
                    heapq.heappush(ready, (len(could[other]), other))
    left = [number for number in range(len(faces)) if number not in taken]
    return rings + faces[left].tolist(), np.array(of + part[left].tolist(), dtype=int)


def fewer(places, faces, part, still, tone, worth, count, tone_counts=1.6, border=3.0, even=6e-3, shape=0.25, turn=0.45, most=9, limit=1e9, close=0.45):
    """Takes away the corner that changes least, again and again, until `count` faces are left. No face gets thinner than `shape` if there is another way (1 has three equal sides), none turns by more
    than the angle with the cosine `turn`, and no more than `most` meet in a corner, half as many in the middle. What would change the figure by more than `limit` stays, even if more faces are left. Two corners at which lines meet become one if they are as near as `close`."""
    q = places[faces]
    flat = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    size = np.maximum(length(flat), 1e-12)
    flat = flat / size[:, None]
    much_worth = worth(q.mean(axis=1), flat, part)
    weigh = much_worth * size / 2
    # The tone is a fourth number beside a place, counted from the middle tone of its part.
    inside = q + 0.1 * (q.mean(axis=1, keepdims=True) - q)
    tones = np.column_stack([tone(inside[:, j], part) for j in range(3)])
    middle_tone = np.bincount(part, tones.mean(axis=1) * size) / np.maximum(np.bincount(part, size), 1e-12)
    tones -= middle_tone[part][:, None]
    shade, times = np.zeros(len(places)), np.zeros(len(places))
    for j in range(3):
        np.add.at(shade, faces[:, j], tones[:, j] * size)
        np.add.at(times, faces[:, j], size)
    at = np.column_stack([places, tone_counts * shade / np.maximum(times, 1e-12)])
    # How far off the plane of each face a place is, in all four numbers
    c = at[faces]
    e1 = c[:, 1] - c[:, 0]
    e1 /= np.maximum(length(e1), 1e-12)[:, None]
    e2 = c[:, 2] - c[:, 0]
    e2 -= np.einsum('ij,ij->i', e2, e1)[:, None] * e1
    e2 /= np.maximum(length(e2), 1e-12)[:, None]
    square = np.eye(4)[None] - np.einsum('ni,nj->nij', e1, e1) - np.einsum('ni,nj->nij', e2, e2)
    line = -np.einsum('nij,nj->ni', square, c[:, 0])
    rest = -np.einsum('ni,ni->n', line, c[:, 0])
    a, b, k = np.zeros((len(places), 4, 4)), np.zeros((len(places), 4)), np.zeros(len(places))
    for j in range(3):
        np.add.at(a, faces[:, j], square * weigh[:, None, None])
        np.add.at(b, faces[:, j], line * weigh[:, None])
        np.add.at(k, faces[:, j], rest * weigh)
    sides = {}
    for number, ring in enumerate(faces.tolist()):
        for i in range(3):
            one, two = ring[i], ring[(i + 1) % 3]
            sides.setdefault((min(one, two), max(one, two)), []).append(number)
    # Borders: planes that stand on the faces along them
    ends = {}
    for (one, two), of in sides.items():
        middle = len(of) == 1 and still[one] and still[two]
        if middle or (len(of) == 2 and part[of[0]] == part[of[1]]):
            continue
        ends.setdefault(one, set()).add(two)
        ends.setdefault(two, set()).add(one)
        way = places[two] - places[one]
        for number in of:
            up = np.append(unit(np.cross(flat[number], way)), 0.0)
            much = border * (way @ way) * max(much_worth[number] for number in of)
            for corner in (one, two):
                a[corner] += much * np.outer(up, up)
                b[corner] -= much * (up @ at[one]) * up
                k[corner] += much * (up @ at[one]) ** 2
    around = [set() for _ in places]
    for number, ring in enumerate(faces.tolist()):
        for corner in ring:
            around[corner].add(number)
    rings, normal = faces.tolist(), flat.tolist()
    near = lambda corner: {other for number in around[corner] for other in rings[number]} - {corner}
    # A corner where a border ends or three of them meet stays.
    fixed = [corner in ends and (len(ends[corner]) != 2 or bool(still[corner])) for corner in range(len(places))]
    still, here = still.tolist(), at[:, :3].tolist()
    version, heap, left = [0] * len(places), [], len(rings)

    def ask(one, others):
        """What it costs to put each of these corners and this one together, and where that is best"""
        others = [other for other in others if may(one, other)]
        if not others:
            return
        many = np.array(others)
        sa, sb, sk = a[one] + a[many], b[one] + b[many], k[one] + k[many]
        middle = (at[one] + at[many]) / 2
        far = np.einsum('ij,ij->i', at[one] - at[many], at[one] - at[many])
        hold = 1e-4 * np.trace(sa, axis1=1, axis2=2) + 1e-9
        ga, gb = sa + hold[:, None, None] * np.eye(4), -sb + hold[:, None] * middle
        kept = np.array([still[one] or still[other] for other in others])
        if kept.any():  # it stays in the middle
            ga[kept, 0, :] = 0
            ga[kept, 0, 0] = 1
            gb[kept, 0] = 0
        best = np.linalg.solve(ga, gb[:, :, None])[:, :, 0]
        for i, other in enumerate(others):
            if fixed[one] or (one in ends and other not in ends):
                best[i, :3] = at[one, :3]
            elif fixed[other] or (other in ends and one not in ends):
                best[i, :3] = at[other, :3]
        wide = length(best[:, :3] - middle[:, :3])
        lost = wide > 1.5 * np.sqrt(far) + 1e-6
        best[lost] = middle[lost]
        cost = np.einsum('ni,nij,nj->n', best, sa, best) + 2 * np.einsum('ni,ni->n', sb, best) + sk
        cost = np.maximum(cost, 0) + even * far * np.trace(sa, axis1=1, axis2=2) * far
        for other, much, place in zip(others, cost.tolist(), best.tolist()):
            heapq.heappush(heap, (much, 0, one, other, version[one], version[other], place))

    def may(one, other):
        if one in ends and other in ends and (other not in ends[one] or ends[one] & ends[other] or (fixed[one] and fixed[other] and sum((x - y) ** 2 for x, y in zip(here[one], here[other])) > close * close)):
            return False  # nor does a patch with three corners go
        if still[one] and still[other] and len(around[one] & around[other]) != 1:
            return False
        return not (still[one] and other in ends and not fixed[other] and not still[other]) and not (still[other] and one in ends and not fixed[one] and not still[one])

    def of_three(p):
        """Which way a face looks, not yet as long as 1, and its form: 1 for three equal sides, 0 for a hair"""
        (px, py, pz), (qx, qy, qz), (rx, ry, rz) = p
        ux, uy, uz, vx, vy, vz = qx - px, qy - py, qz - pz, rx - px, ry - py, rz - pz
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        much = math.sqrt(nx * nx + ny * ny + nz * nz)
        return nx, ny, nz, much, 3.4641 * much / max(ux * ux + uy * uy + uz * uz + vx * vx + vy * vy + vz * vz + (rx - qx) ** 2 + (ry - qy) ** 2 + (rz - qz) ** 2, 1e-12)

    def worst(one, other, place, gone):
        """The worst form that a face would have if its corners went there, below 0 if it would look another way"""
        out = 1.0
        for corner in (one, other):
            for number in around[corner] - gone:
                before = [here[v] for v in rings[number]]
                nx, ny, nz, much, form = of_three([place if v == corner else here[v] for v in rings[number]])
                old = normal[number]
                if much < 1e-9 or nx * old[0] + ny * old[1] + nz * old[2] < turn * much:
                    return -1.0
                if form < shape:
                    was = of_three(before)[4]
                    if form < 0.9 * was:
                        out = min(out, form)
        return out

    asked = {}
    for one, two in sides:
        asked.setdefault(one, []).append(two)
    for one, others in asked.items():
        ask(one, others)
    while left > count and heap:
        much, tried, one, other, v1, v2, place = heapq.heappop(heap)
        if much > limit:
            break
        if version[one] != v1 or version[other] != v2:
            continue
        gone = around[one] & around[other]
        if not gone or len(near(one) & near(other)) != len(gone):
            continue
        if len(around[one] | around[other]) - len(gone) > (most / 2 if still[one] or still[other] else most):
            continue
        form = worst(one, other, place[:3], gone)
        if form < 0.02:
            continue
        if form < shape and not tried:  # later, when all else changes as much
            heapq.heappush(heap, (much * (shape / form) ** 2 + 1e-7, 1, one, other, v1, v2, place))
            continue
        # `one` stays, at its new place.
        if other in ends:
            for end in ends.pop(other):
                ends[end].discard(other)
                if end != one:
                    ends[end].add(one)
                    ends.setdefault(one, set()).add(end)
            fixed[one] = fixed[one] or fixed[other]
        still[one] = still[one] or still[other]
        for number in gone:
            for corner in rings[number]:
                around[corner].discard(number)
        left -= len(gone)
        for number in around[other]:
            rings[number] = [one if corner == other else corner for corner in rings[number]]
            around[one].add(number)
        around[other] = set()
        at[one] = place
        here[one] = place[:3]
        a[one], b[one], k[one] = a[one] + a[other], b[one] + b[other], k[one] + k[other]
        version[other] = -1
        version[one] += 1
        for number in around[one]:
            nx, ny, nz, size_of, _ = of_three([here[v] for v in rings[number]])
            normal[number] = [nx / max(size_of, 1e-12), ny / max(size_of, 1e-12), nz / max(size_of, 1e-12)]
        ask(one, near(one))
    kept = sorted({number for numbers in around for number in numbers})
    faces = np.array([rings[number] for number in kept])
    used, faces = np.unique(faces, return_inverse=True)
    places = at[used, :3]
    places[np.array(still)[used], 0] = 0
    return places, faces.reshape(-1, 3), part[kept]


def tube(there, knots, sides=8, pieces=2, loop=False, ends=2, viewer=(0, 0.559, 0.829)):
    """A round rod laid by hand (`Laid`): rows of places around it, one within each row, how thick it is there, and whether the last row meets the first. `there` brings its knots (aside, row, out, half
    its thickness) to the room. One corner of each row looks at the viewer. Its ends are round, or pointed where they are thin or with `ends=1`. With `ends=0` it gets thinner from its second knot to its tip, like the stroke of a brush."""
    k = np.asarray(knots, dtype=np.float64) if loop else curve(knots, pieces)
    at, thick = there(k[:, :3]), k[:, 3]
    along = np.roll(at, -1, axis=0) - np.roll(at, 1, axis=0) if loop else np.gradient(at, axis=0)
    along /= np.maximum(length(along), 1e-9)[:, None]
    if not loop and ends == 0:
        at, thick = at.copy(), thick.copy()
        at[0], at[-1] = at[0] - 0.95 * thick[0] * along[0], at[-1] + 0.95 * thick[-1] * along[-1]
        thick[[0, -1]] = 0
    elif not loop:
        point, bent = (0.95, 0), (0.6, 0.78)
        ends = [(0, -1, *each) for each in ((point, bent) if ends > 1 and thick[0] > 0.4 else (point,))], [(-1, 1, *each) for each in ((bent, point) if ends > 1 and thick[-1] > 0.4 else (point,))]
        rows = [[(at[i] + side * much * thick[i] * along[i], along[i], wide * thick[i]) for i, side, much, wide in end] for end in ends]
        at, along, thick = (np.array([row[i] for row in rows[0]] + list(kind) + [row[i] for row in rows[1]]) for i, kind in enumerate((at, along, thick)))
    front = np.asarray(viewer) - along * (along @ np.asarray(viewer))[:, None]
    front /= np.maximum(length(front), 1e-9)[:, None]
    angle = np.arange(sides) * 2 * np.pi / sides
    around = front[:, None] * np.cos(angle)[None, :, None] + np.cross(along, front)[:, None] * np.sin(angle)[None, :, None]
    return at[:, None] + around * thick[:, None, None], at, thick, loop


def dome(there, at, size, turns=(0, 32, 62, 95), sectors=12):
    """A round lens that looks out of the drawing, or a ball if its `turns` go on to 180"""
    turn, angle = np.radians(turns)[:, None], np.arange(sectors) * 2 * np.pi / sectors
    ways = np.stack(np.broadcast_arrays(np.sin(turn) * np.cos(angle), np.sin(turn) * np.sin(angle), np.cos(turn)), axis=2)
    places = there((np.asarray(at) + ways * np.asarray(size)).reshape(-1, 3)).reshape(len(turns), sectors, 3)
    return places, np.repeat(there(np.asarray(at, dtype=np.float64)[None]), len(turns), axis=0), None, False


def centre(dots):
    """The middle of what an outline goes around, and how large that is, below 0 if it goes the other way around"""
    after = np.roll(dots, -1, axis=0)
    weigh = dots[:, 0] * after[:, 1] - after[:, 0] * dots[:, 1]
    return ((dots + after) * weigh[:, None]).sum(axis=0) / (3 * weigh.sum()), weigh.sum() / 2


def risen(dots, q, high, bulge):
    """How far out the top of a cushion comes at places of the drawing (`slab`)"""
    dots = np.asarray(dots, dtype=np.float64)
    deep = -outline(centre(dots)[0][None], dots)[0]
    return high + bulge * (1 - np.square(1 - np.clip(-outline(np.atleast_2d(np.asarray(q, dtype=np.float64)), dots) / deep, 0, 1)))


def cornered(dots, wide, count=3):
    """An outline whose corners are round, and that begin so far before each of them"""
    dots, out = np.asarray(dots, dtype=np.float64), []
    for before, dot, after in zip(np.roll(dots, 1, axis=0), dots, np.roll(dots, -1, axis=0)):
        a, b = dot + wide * unit(before - dot), dot + wide * unit(after - dot)
        out += [(1 - t) ** 2 * a + 2 * t * (1 - t) * dot + t * t * b for t in np.linspace(0, 1, count)]
    return np.array(out)


def through_it(dots, way):
    """How far it is from each corner of an outline to its other side, against `way`"""
    out, side = np.full(len(dots), 1e9), np.roll(dots, -1, axis=0) - dots
    for i, (dot, (x, y)) in enumerate(zip(dots, -way)):
        off, turn = dots - dot, x * side[:, 1] - y * side[:, 0]
        turn = np.where(np.abs(turn) > 1e-9, turn, 1e-9)
        far, at = (off[:, 0] * side[:, 1] - off[:, 1] * side[:, 0]) / turn, (off[:, 0] * y - off[:, 1] * x) / turn
        out[i] = far[(far > 1e-6) & (at > -1e-6) & (at < 1 + 1e-6)].min(initial=1e9)
    return out


def slab(there, dots, low, high, edge, bulge=0.0, fine=True, sides=None):
    """A flat plate with a round edge, inside of an outline without dents. With `bulge` it is a cushion: its middle stands out by so much more (`plate` is the same as a form). In the far level it has no sides, for
    from above nobody sees them, unless it lies on the floor and `sides` says so."""
    dots = np.asarray(dots, dtype=np.float64)
    after, (middle, size) = np.roll(dots, -1, axis=0), centre(dots)
    along = after - np.roll(dots, 1, axis=0)
    way = np.column_stack([along[:, 1], -along[:, 0]]) / length(along)[:, None] * np.sign(size)
    inner, deep = dots - np.minimum(edge, 0.42 * through_it(dots, way))[:, None] * way, -outline(middle[None], dots)[0]
    for _ in range(4):  # Where it is narrow, two of these would pass each other. They become one.
        step = np.einsum('ij,ij->i', np.roll(inner, -1, axis=0) - inner, after - dots) / length(after - dots) ** 2
        for i in np.flatnonzero(step < 0.12):
            inner[[i, (i + 1) % len(dots)]] = (inner[i] + inner[(i + 1) % len(dots)]) / 2

    def top(far):
        return high + bulge * (1 - np.square(1 - np.clip(far / deep, 0, 1)))
    rows = [(dots, low)] if (fine if sides is None else sides) else []
    rows += [(dots, high - edge)] + ([(dots - 0.3 * edge * way, high - 0.3 * edge)] if fine and edge > 0.45 else []) + [(inner, top(edge) if bulge else high)]
    rows += ([((inner + middle) / 2, top((edge + deep) / 2))] if bulge and fine else []) + [(np.tile(middle, (len(dots), 1)), high + bulge)]
    places = there(np.vstack([np.column_stack([at, np.full(len(at), out)]) for at, out in rows])).reshape(len(rows), len(dots), 3)
    return places, there([(*middle, (low + high) / 2 - 1)] * len(rows)), None, False


def closed(fine, shape, row=0):
    """A plate, or with row -1 a lens, and strips across its open end. From above nobody sees that end, and the far level is only there. Behind Link everybody does."""
    if not fine:
        return [shape]
    ends = shape[0][[row, 1 if row == 0 else row - 1]]  # its open end and what is next to that
    half = (ends.shape[1] + 1) // 2
    ends = min((np.roll(ends, -i, axis=1) for i in range(ends.shape[1])), key=lambda at: np.abs(at[0, :half, 2] - at[0, ::-1][:half, 2]).sum())  # The strips lie level, for a sheet is bent only from row to row.
    strips, within = np.stack([ends[:, :half], ends[:, ::-1][:, :half]], axis=2)
    return [shape, (strips, within.mean(axis=1), None, None)]


def other_side(shape):
    """The same on the other side of the figure"""
    places, within, thick, loop = shape
    return places * (-1, 1, 1), within * (-1, 1, 1), thick, loop


def from_rod(p, at, thick, loop):
    """How far places are from a rod that has been laid"""
    a, b = (at, np.roll(at, -1, axis=0)) if loop else (at[:-1], at[1:])
    c, d = (thick, np.roll(thick, -1)) if loop else (thick[:-1], thick[1:])
    way, off = b - a, p[:, None] - a
    much = np.clip(np.einsum('ijk,jk->ij', off, way) / np.maximum(np.einsum('ij,ij->i', way, way), 1e-12), 0, 1)
    return (np.sqrt(np.square(off - much[:, :, None] * way).sum(axis=2)) - c - much * (d - c)).min(axis=1)


def both(shapes):
    """On both sides of the figure"""
    return [each for shape in shapes for each in (shape, other_side(shape))]


def rods(fine, there, *lines, sides=6, pieces=1, more=0.0, far=4, stroke=False):
    """Several of them. In the far level they have `far` sides, are thicker by `more`, and end like the stroke of a brush if they are a `stroke`."""
    return [tube(there, line, sides, pieces) if fine else tube(there, [(*knot[:3], knot[3] + more) for knot in line], far, 1, ends=0 if stroke else 1) for line in lines]


def lens(fine, there, at, size, count=12):
    """What is small, with less than ten sides, is one fan in the far level."""
    return [dome(there, at, size, (0, 35, 64, 90) if fine else (0, 50, 92) if count > 9 else (0, 80), count if fine else 7)]


def lying(sheet, form, knots, more=0.0):
    """(aside, row, half its thickness) of a rod that lies on a form: how far out that is there, and `more`"""
    k, outs = np.asarray(knots, dtype=np.float64), np.arange(12, -6.1, -0.5)
    first = np.stack([form(sheet.there(np.column_stack([k[:, :2], np.full(len(k), out)]))) < 0 for out in outs]).argmax(axis=0)  # from outside, for below a rod there is nothing again
    low, high = np.where(first, outs[first], -6.0), np.where(first, outs[first] + 0.5, 12.0)
    for _ in range(24):
        middle = (low + high) / 2
        inside = form(sheet.there(np.column_stack([k[:, :2], middle]))) < 0
        low, high = np.where(inside, middle, low), np.where(inside, high, middle)
    return np.column_stack([k[:, :2], low + more, k[:, 2]]).tolist()


def net_on(sheet, form, rows, outs=(-1, -3), more=0.05, over=()):
    """The front of a form with even faces, for light that is painted on it: rows of places (aside, row) from the left to the right. It goes on around both sides to where these are so far out (`outs`). It is open
    behind, so it is laid without its last column. `over`: and over its top, to so far south, and each time at least 1.2 further back. There the skin has a part that is left out (`carve`), and its last places lie a
    little below the skin around that. Before them it stands out by `more`, or one would look past its sides into the head. How it is lit comes from that form, and so nobody sees where it ends."""
    rows = np.asarray(rows, dtype=np.float64)
    q = np.array(lying(sheet, form, np.column_stack([rows.reshape(-1, 2), np.zeros(rows.shape[0] * rows.shape[1])])))[:, :3].reshape(*rows.shape[:2], 3)
    q[:, :, 2] += more
    q[[-1] if over else [0, -1], :, 2] -= 0.08 + more
    for out in outs:
        for side in (-1, 1):
            last = q[:, 0 if side < 0 else -1]
            near, far = np.abs(last[:, 0]) - 0.5, np.abs(last[:, 0]) + 6
            for _ in range(24):
                middle = (near + far) / 2
                inside = form(sheet.there(np.column_stack([side * middle, last[:, 1], np.full(len(last), out)]))) < 0
                near, far = np.where(inside, middle, near), np.where(inside, far, middle)
            one = np.column_stack([side * (near - 0.08 if out == outs[-1] else near + more), last[:, 1], np.full(len(last), out)])[:, None]
            q = np.concatenate([one, q] if side < 0 else [q, one], axis=1)
    p, within = sheet.there(q.reshape(-1, 3)).reshape(q.shape), sheet.there(q.mean(axis=1) - (0, 0, 4))
    for number, south in enumerate(over, 1):
        aside, y = p[0, :, 0], np.minimum(south, p[0, :, 1] - 1.2)
        low, high = p[0, :, 2] - 9, p[0, :, 2] + 9
        for _ in range(24):
            middle = (low + high) / 2
            inside = form(np.column_stack([aside, y, middle])) < 0
            low, high = np.where(inside, middle, low), np.where(inside, high, middle)
        one = np.column_stack([aside, y, low + (more if number < len(over) else -0.08)])
        p, within = np.concatenate([one[None], p]), np.vstack([one.mean(axis=0) - (0, 0, 4), within])
    return p, within, None, None


def solid_of(rows):
    """The room behind all faces of a plate or a lens, by its rows of places: the ways they look, how far out they are, and between which places all of it lies. Its open ends count as closed. Nothing if it has dents."""
    p, middle = rows.reshape(-1, 3), rows.mean(axis=(0, 1))
    a, b = rows[:-1], rows[1:]
    faces = [*np.stack([a, np.roll(a, -1, axis=1), np.roll(b, -1, axis=1), b], axis=2).reshape(-1, 4, 3), rows[0], rows[-1]]
    ways = np.array([np.cross(face - middle, np.roll(face, -1, axis=0) - middle).sum(axis=0) for face in faces])
    kept = length(ways) > max(1e-2, 0.05 * np.median(length(ways)))
    faces, ways = [face for face, its in zip(faces, kept) if its], ways[kept] / length(ways[kept])[:, None]
    ways *= np.sign([(face.mean(axis=0) - middle) @ way for face, way in zip(faces, ways)])[:, None]
    ends = np.array([(face @ way).max() for face, way in zip(faces, ways)])
    return (ways, ends, p.min(axis=0), p.max(axis=0)) if (p @ ways.T - ends).max() < 0.2 else None


class Laid(Cage):
    """What is laid on a skin by hand: rods, rims, plates and lenses with few and even faces. A net has no edge as straight as they need it. `under` says how far places are from what they lie on, and what has been
    laid before lies there, too. `to_drawing` says where places lie in the drawing (`Lean`). Faces that would be hidden are left out, and the lowest corners lie a little below the surface."""

    DEEP = 0.12

    def __init__(self, under, to_drawing):
        super().__init__({})
        self.under, self.to_drawing, self.rods, self.solids, self.at, self.middle, self.count = under, to_drawing, [], [], np.empty((0, 3)), np.empty(0, dtype=bool), {}

    def solid(self, p):
        return np.full(len(p), 99.0)

    def far_below(self, p):
        out = self.under(p)
        for rod in self.rods:
            out = np.minimum(out, from_rod(p, *rod))
        q = self.to_drawing(p)
        for solid in self.solids:
            out = np.minimum(out, self.from_solid(q, solid))
        return out

    @staticmethod
    def from_solid(p, solid):
        """How far places are from a plate or a lens, which is the room behind all of its faces"""
        ways, ends, low, high = solid
        out = np.maximum(p - high, low - p).max(axis=1)
        near = out < 1
        out[near] = (p[near] @ ways.T - ends).max(axis=1)
        return out

    def inside(self, p, faces=None):
        """Whether places lie deep in one of these solids, so nobody sees what is there. With `faces`: whether all corners of a face lie in one of them"""
        out, q = np.zeros(len(p) if faces is None else len(faces), dtype=bool), self.to_drawing(p)
        for solid in self.solids:
            deep = self.from_solid(q, solid) < -0.06
            out |= deep if faces is None else deep[faces].all(axis=1)
        return out

    def lay(self, name, number, *shapes, some=None):
        """`some`: only these columns of their faces. What is laid at once does not lie on each other."""
        before = len(self.faces)
        for shape in shapes:
            self.lay_one(name, number, shape, some)
        self.rods += [(within, thick, loop) for _, within, thick, loop in shapes if thick is not None]
        self.solids += [solid for places, _, thick, loop in shapes if thick is None and loop is not None for solid in [solid_of(self.to_drawing(places.reshape(-1, 3)).reshape(places.shape))] if solid]
        self.count[name] = len(self.faces) - before

    def lay_one(self, name, number, shape, some):
        places, within, thick, loop = shape
        if some is None and thick is not None and places.shape[1] == 3:
            some = [0, 2]  # A rod with three sides is one for the far level. Nobody sees the one that looks away.
        elif places.shape[1] == 2:
            some = [0]  # strips (`closed`)
        rows, columns = places.shape[:2]
        p = places.reshape(-1, 3).copy()
        points = (np.abs(places - places[:, :1]).max(axis=(1, 2)) < 1e-9)[:, None]  # rows that are one place
        corner = np.where(points, np.arange(rows)[:, None] * columns, np.arange(rows * columns).reshape(rows, columns))
        a, b = corner if loop else corner[:-1], np.roll(corner, -1, axis=0) if loop else corner[1:]
        faces = np.stack([a, np.roll(a, -1, axis=1), np.roll(b, -1, axis=1), b], axis=2)
        middle = np.broadcast_to((within + np.roll(within, -1, axis=0))[: len(faces), None] / 2, (*faces.shape[:2], 3))
        if some is not None:
            faces, middle = faces[:, some], middle[:, some]
        faces, middle = faces.reshape(-1, 4), middle.reshape(-1, 3)
        q = p[faces]
        if np.einsum('ij,ij->i', np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1]), q.mean(axis=1) - middle).sum() < 0:
            faces = faces[:, ::-1]
        deep = self.far_below(p)
        faces = faces[(deep[faces] > -0.02).any(axis=1)]
        low = deep < -self.DEEP
        for _ in range(3):
            if low.any():
                way = ways_from(self.far_below, p[low])
                p[low] -= way * ((self.far_below(p[low]) + self.DEEP) / np.maximum(np.einsum('ij,ij->i', way, way), 0.25))[:, None]
        q = p[faces]
        for face in faces[length(np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])) > 0.004].tolist():
            ring = [vertex for i, vertex in enumerate(face) if vertex != face[i - 1] and length(p[vertex] - p[face[i - 1]]) > 0.013]
            if len(ring) > 2:
                self.faces.append([len(self.at) + vertex for vertex in (ring + ring[2:])[:4]])
                self.skins.append((name, number))
        self.at, self.middle = np.vstack([self.at, p]), np.zeros(len(self.at) + len(p), dtype=bool)

    def done(self):
        """Without what lies in a plate that came later, and without the corners that no face has"""
        kept = np.flatnonzero(~self.inside(self.at, np.array(self.faces)))
        self.faces, self.skins = [self.faces[i] for i in kept], [self.skins[i] for i in kept]
        used, faces = np.unique(np.array(self.faces), return_inverse=True)
        self.at, self.middle, self.faces = self.at[used], self.middle[used], faces.reshape(-1, 4).tolist()
        return self


def left_after(grade, number):
    """Only these faces, and only the corners that they have"""
    used, quads = np.unique(grade['quads'][number], return_inverse=True)
    grade.update({name: grade[name][used] for name in ('places', 'normals', 'open', 'tone')}, quads=quads.reshape(-1, 4), paints=grade['paints'][number])
    return number


def ever_seen(grade, poses, close=0.12):
    """Leaves out the faces that nobody ever sees, from wherever one looks. `poses` are places, and the ways to all who look at them there. What lies only so `close` below something stays."""
    seen = np.zeros(len(grade['quads']), dtype=bool)
    for places, ways in poses:
        for way in ways:
            cells, faces, depths, turned = covered(places, grade['quads'], way, 7.0)
            ends = np.flatnonzero(np.concatenate([cells[1:] != cells[:-1], [True]]))
            seen[faces[turned & (depths > np.repeat(depths[ends], np.diff(ends, prepend=-1)) - close)]] = True
    return left_after(grade, np.flatnonzero(seen))


def folded(grade, poses, most):
    """The engine folds a face between its higher corners, and which ones these are depends on how the figure stands. Where that is not the fold with which the face was made, in one of these `poses`, two faces
    with three corners take its place: if one half would lie on its neighbours, or if both folds are further apart than `most`. It gives back from which face each one is."""
    quads = grade['quads']
    four, wrong, first, second = quads[:, 2] != quads[:, 3], np.zeros(len(quads), dtype=bool), np.full(len(quads), 9.0), np.full(len(quads), 9.0)
    for places in poses:
        q = places[quads]
        whole = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        size = np.maximum(length(whole), 1e-9)

        def least(*halves):
            return np.min([np.einsum('ij,ij->i', np.cross(q[:, b] - q[:, a], q[:, c] - q[:, a]), whole) for a, b, c in halves], axis=0) / size ** 2
        here, there, rise = least((0, 1, 2), (0, 2, 3)), least((1, 2, 3), (1, 3, 0)), (q[:, 0] + q[:, 2] - q[:, 1] - q[:, 3])[:, 2]
        wrong |= four & (((rise < 0.01) & ((there < 0.01) | (np.abs(np.einsum('ij,ij->i', q[:, 0] - q[:, 1], whole)) / size > most))) | ((rise > -0.01) & (here < 0.01)))
        first, second = np.minimum(first, here), np.minimum(second, there)
    one, other = np.flatnonzero(wrong & ((first > 0.01) | (first >= second))), np.flatnonzero(wrong & (first <= 0.01) & (first < second))
    grade['quads'] = np.vstack([quads[~wrong]] + [quads[some][:, ring] for some, ring in ((one, [0, 1, 2, 2]), (one, [0, 2, 3, 3]), (other, [1, 2, 3, 3]), (other, [1, 3, 0, 0]))])
    number = np.concatenate([np.flatnonzero(~wrong), one, one, other, other])
    grade['paints'] = grade['paints'][number]
    return number


def carve(figure, parts, strips, tones, box, faces, step, sheet, foot=3, half=True, cuts=None, shaded=None, flat=(), lies=None, hidden=(), lit=None, under=('ground',), fold=0.2, **how):
    """A level of a figure: its skin, `parts` by name (their form, paint, how dark they are, and how much they count), and what lies on that, `strips` (name, paint, how dark, shapes, and which columns of
    their faces). `tones(names, dark)` makes the function that says how dark a place is. `sheet` is the one that its front stands on (`Lean`). `shaded` changes the tone by where a surface looks. The faces of those in
    `flat` are even, with an edge between them, as those of a blade. `lies` says for strips that are a piece of a form's surface (`net_on`) which form that is, and `hidden` names the parts of the skin that they take the
    place of. `lit` is how much light gets at least to a part, by its name. `under` names what all the rest stands on. `fold`: from there on a wrong fold counts (`folded`)."""
    names, dark, lean = list(parts) + [row[0] for row in strips], np.array([row[2] for row in parts.values()] + [row[2] for row in strips], dtype=np.float64), Lean(sheet)
    paints, much, tone = np.array([row[1] for row in parts.values()] + [row[1] for row in strips]), np.array([row[3] for row in parts.values()]), tones(names, dark)
    figure.say(f'lean {lean.knots.tolist()}')
    forms = {name: row[0] for name, row in parts.items()}
    solid, lies = Forms(forms, half, cuts).solid, lies or {}
    on_it = Laid(lambda p: np.min([form(p) for form in (solid, *lies.values())], axis=0), lean.drawn)
    for number, (name, _, _, shapes, *some) in enumerate(strips, len(parts)):
        on_it.lay(name, number, *shapes, some=some[0] if some else None)
    on_it = on_it.done()
    figure.say(f'{len(on_it.faces)} faces are laid by hand, first {on_it.count}')
    on_it.forms.update(lies)

    def worth(p, normal, part):
        return (0.3 + 0.7 * np.clip((np.maximum(normal @ (0, 0.559, 0.829), normal @ (0, 0.97, 0.24)) + 0.2) / 0.55, 0, 1)) * much[part] * np.where(on_it.inside(p), 0.02, 1)
    skin = Skin(forms, tone, worth, box, faces, step, half=half, foot=foot, cuts=cuts, say=figure.say, **how).begin()
    skin = skin.both_sides() if half else skin
    # Its faces that lie in a plate are never seen, and a strip that is a piece of its surface has the place of a whole part.
    kept = np.flatnonzero(~on_it.inside(skin.there(skin.at), np.array(skin.faces)) & np.array([name not in hidden for name, _ in skin.skins]))
    skin.faces, skin.skins = [skin.faces[i] for i in kept], [skin.skins[i] for i in kept]
    figure.say(f'{len(kept)} faces of the skin are left')
    least = {names.index(name): lambda p, light, much=much: np.maximum(light, much) for name, much in (lit or {}).items()}
    figure.build([skin, on_it], lambda p, normal, light, out, part: tone(p, part) + (shaded(normal) if shaded else 0), soft=[name for name in names if name not in flat], lit=least)
    grade = figure.grades[-1]
    lean.light_of_drawing(grade, np.isin(grade['paints'], [number for number, name in enumerate(names) if number >= len(parts) and name not in lies]))
    if not np.isfinite(grade['open']).all():
        raise ValueError('around a corner the faces look to all sides, so it has no light')
    # The lowest corners of what is laid are in the dark crack below it. One sees only the very edge of that, as a black line around it. So no corner is much darker than the lightest one of its face.
    light, laid = grade['open'].copy(), grade['quads'][grade['paints'] >= len(parts)]
    np.maximum.at(grade['open'], laid, 0.8 * light[laid].max(axis=1)[:, None])
    all_around = [np.array((math.sin(turn) * math.cos(up), math.cos(turn) * math.cos(up), math.sin(up))) for up in np.radians((-12, 8, 30, 56, 80)) for turn in np.radians(np.arange(0, 360, 30))]
    before = len(grade['quads'])
    ever_seen(grade, [(lean.back(grade['places']), figure.views[0]), (raised(grade['places'], foot), all_around)])
    left = len(grade['quads'])
    folded(grade, [lean.back(grade['places'])] + ([raised(grade['places'], foot)] if len(figure.grades) == 1 else []), fold)  # Behind Link one sees the near level only.
    figure.say(f'{before - left} faces are never seen and left out, {len(grade["quads"]) - left} are two now, for the engine would fold them wrongly')
    # Where two are in each other's way by a hair, what was laid later is drawn later. So each of them shows its whole outline, as in a drawing.
    nearer, ahead = np.zeros(len(grade['places'])), np.array([-2 if name in under else 0 if number < len(parts) or name in lies else 0.12 + 0.025 * (number - len(parts)) for number, name in enumerate(names)])
    nearer[grade['quads']] = ahead[grade['paints']][:, None]
    grade['orders'] = [painters_order(lean.back(grade['places']) * (1, 1, high) + np.outer(nearer, unit(np.mean(view, axis=0))), grade['quads'], view) for view, high in zip(figure.views, figure.flats)]
    grade['paints'] = paints[grade['paints']]


def write(path, grades, views, script):
    """As in sculpture.py. The file knows this one, too: whoever changes it makes again all that use it."""
    size, scripts = sculpture.write(path, grades, views, script), (script, __file__, sculpture.__file__)
    file = bytearray(Path(path).read_bytes())
    file[8:16] = hashlib.sha256(b''.join(Path(each).read_bytes() for each in scripts)).digest()[:8]
    Path(path).write_bytes(file)
    return size
