"""Cut forms: flat planes with hard edges, kept as arrays, and a camera that says of every pixel which plane it sees. Needs numpy, cv2 and scipy."""
import ctypes
import math
import subprocess
import tempfile

import cv2
import numpy as np
from scipy.spatial import cKDTree

from ways import between, frame, unit, vec


def chamfered(cut=0.5):
    """A square with cut corners. It begins at the front, on his right."""
    c = 1 - cut
    return np.array([(-c, -1), (c, -1), (1, -c), (1, c), (c, 1), (-c, 1), (-1, c), (-1, -c)], dtype=np.float64)


def cut_up(flat):
    """The triangles of a polygon that may have dents."""
    left, out = list(range(len(flat))), []
    area = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    if sum(area(flat[0], flat[i], flat[i + 1]) for i in range(1, len(flat) - 1)) < 0:
        left.reverse()
    while len(left) > 3:
        for k in range(len(left)):
            i, j, l = left[k - 1], left[k], left[(k + 1) % len(left)]
            a, b, c = flat[i], flat[j], flat[l]
            if area(a, b, c) <= 1e-12:
                continue
            if any(min(area(a, b, flat[m]), area(b, c, flat[m]), area(c, a, flat[m])) >= -1e-12 for m in left if m not in (i, j, l)):
                continue
            out.append((i, j, l))
            left.pop(k)
            break
        else:
            break
    return out + [tuple(left[:3])] if len(left) >= 3 else out


class Cut:
    """A figure: triangles, each with the plane, the matter and the part that it belongs to."""

    def __init__(self, matters):
        self.names, self.matters = list(matters), matters
        self.corners, self.triangles, self.of = [], [], []
        self.planes, self.normals, self.parts, self.part = 0, [], {}, None
        self.bends = {}  # of triangles that are round: a normal for each corner
        self.later = []  # surfaces that are not made yet (body.put)
        self.sculpted = []  # whole surfaces: corners, triangles, matters, part, normals

    def begin(self, part):
        self.part = self.parts.setdefault(part, len(self.parts))

    def plane(self, places, matter):
        p = np.asarray(places, dtype=np.float64)
        q = np.roll(p, -1, axis=0)
        normal = np.array([np.sum((p[:, i] - q[:, i]) * (p[:, j] + q[:, j])) for i, j in ((1, 2), (2, 0), (0, 1))])
        if np.linalg.norm(normal) < 1e-9:
            return
        normal = unit(normal)
        start = len(self.corners)
        self.corners.extend(p)
        if len(p) == 3:
            pieces = [(0, 1, 2)]
        elif len(p) == 4:
            pieces = [(0, 1, 2), (0, 2, 3)] if np.linalg.norm(p[0] - p[2]) <= np.linalg.norm(p[1] - p[3]) else [(0, 1, 3), (1, 2, 3)]
        else:
            ways = frame(normal, vec(0.31, 0.17, 0.93))
            pieces = cut_up(p @ ways[:, :2])
        for piece in pieces:
            self.triangles.append([start + i for i in piece])
            self.of.append((self.planes, self.names.index(matter), self.part))
        self.normals.append(normal)
        self.planes += 1

    def loft(self, rings, matter, first=True, last=True, closed=True):
        """Planes between rings of corners. `matter` may be a function of ring and corner."""
        rings = [np.asarray(ring, dtype=np.float64) for ring in rings]
        of = matter if callable(matter) else lambda i, j: matter
        n = len(rings[0])
        for i in range(len(rings) - 1):
            for j in range(n if closed else n - 1):
                k = (j + 1) % n
                self.plane([rings[i][j], rings[i][k], rings[i + 1][k], rings[i + 1][j]], of(i, j))
        if first:
            self.plane(rings[0], of(0, 0))
        if last:
            self.plane(rings[-1], of(len(rings) - 2, 0))

    def mesh(self, places, triangles, normals, names):
        """Something sculpted (see sculpt.py), with light that runs on. `names`: the matter of each triangle, or one for all."""
        triangles = np.asarray(triangles)
        if not len(triangles):
            return
        names = np.broadcast_to(np.asarray(names), len(triangles))
        known, of = np.unique(names, return_inverse=True)
        self.sculpted.append((np.asarray(places, float), triangles, np.array([self.names.index(n) for n in known])[of], self.part, np.asarray(normals, float)))

    def cloth(self, grid, thick, matter, lining=None, rim=None, closed=False):
        """Something thin and smooth, with an edge: rows of places. `matter` and `lining` may be functions of row and column. Seen from outside, rows go down and columns to the right."""
        g = np.asarray(grid, float)
        rows, columns = g.shape[:2]
        across = np.roll(g, -1, axis=1) - np.roll(g, 1, axis=1) if closed else np.gradient(g, axis=1)
        normal = np.cross(np.gradient(g, axis=0), across)
        normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-9)
        i, j = (a.ravel() for a in np.meshgrid(np.arange(rows - 1), np.arange(columns if closed else columns - 1), indexing='ij'))
        k = (j + 1) % columns
        at = lambda a, b: a * columns + b
        one, two = np.column_stack([at(i, j), at(i + 1, j), at(i + 1, k)]), np.column_stack([at(i, j), at(i + 1, k), at(i, k)])
        name = lambda m: [m(a, b) for a, b in zip(i, j)] if callable(m) else [m] * len(i)
        for sign, m in ((1, matter), (-1, lining if lining is not None else matter)):
            t = np.vstack([one, two])
            self.mesh((g + normal * thick / 2 * sign).reshape(-1, 3), t if sign > 0 else t[:, ::-1], (normal * sign).reshape(-1, 3), np.array(name(m) * 2))
        top, low = g + normal * thick / 2, g - normal * thick / 2
        edges = [((a, b) for a, b in zip(np.zeros(columns, int), np.arange(columns))), ((a, b) for a, b in zip(np.full(columns, rows - 1), np.arange(columns)[::-1]))]
        if not closed:
            edges += [((a, b) for a, b in zip(np.arange(rows)[::-1], np.zeros(rows, int))), ((a, b) for a, b in zip(np.arange(rows), np.full(rows, columns - 1)))]
        for edge in edges:
            edge = list(edge) + ([(0, 0)] if closed and False else [])
            p, q = np.array([top[a, b] for a, b in edge]), np.array([low[a, b] for a, b in edge])
            along = np.gradient(p, axis=0)
            out = np.cross(along, p - q)
            out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
            n = len(p)
            quads = np.array([(a, a + 1, n + a + 1, n + a) for a in range(n - 1)])
            t = np.vstack([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
            m = rim or (lambda a, b: matter(min(a, rows - 2), min(b, columns - 2)) if callable(matter) else matter)
            names = [m(*edge[a]) if callable(m) else m for a in range(n - 1)] * 2
            places = np.vstack([p, q])
            normals = np.vstack([out, out])
            a, b, c = (places[t[:, x]] for x in range(3))
            if np.sum(np.cross(b - a, c - a) * normals[t[:, 0]]) < 0:
                t = t[:, ::-1]
            self.mesh(places, t, normals, np.array(names))

    def lathe(self, rings, matter):
        """Something round: rows of places in closed rings, from below upwards, without a bottom or a lid."""
        g = np.asarray(rings, float)
        rows, columns = g.shape[:2]
        across = np.roll(g, -1, axis=1) - np.roll(g, 1, axis=1)
        normal = np.cross(across, np.gradient(g, axis=0))
        normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-9)
        if np.sum(normal * (g - g.mean(axis=(0, 1)))) < 0:
            normal = -normal
        i, j = (a.ravel() for a in np.meshgrid(np.arange(rows - 1), np.arange(columns), indexing='ij'))
        k = (j + 1) % columns
        at = lambda a, b: a * columns + b
        t = np.vstack([np.column_stack([at(i, j), at(i, k), at(i + 1, k)]), np.column_stack([at(i, j), at(i + 1, k), at(i + 1, j)])])
        names = np.array([matter(a, b) for a, b in zip(i, j)] * 2) if callable(matter) else matter
        self.mesh(g.reshape(-1, 3), t, normal.reshape(-1, 3), names)

    def tube(self, line, thick, matter, around=12, flat=1.0, ends=True):
        """A round bar along a line. `thick`: one number, or one for each place."""
        line = np.asarray(line, float)
        thick = np.broadcast_to(np.asarray(thick, float), len(line))
        ahead = np.gradient(line, axis=0)
        ahead /= np.maximum(np.linalg.norm(ahead, axis=1, keepdims=True), 1e-9)
        side = unit(np.cross(ahead[0], vec(.31, .17, .93)))
        rings = []
        turns = np.linspace(0, 2 * math.pi, around, endpoint=False)
        for p, z, r in zip(line, ahead, thick):
            side = unit(side - z * (side @ z))
            other = np.cross(z, side)
            rings.append([p + (math.cos(a) * side + math.sin(a) * other * flat) * r for a in turns])
        if ends:
            rings = [[line[0]] * around] + rings + [[line[-1]] * around]
        self.lathe(rings, (lambda i, j: matter(i)) if callable(matter) else matter)

    def soft(self, grid, matter, closed=True):
        """Something round: rows of places whose light runs on from plane to plane."""
        g = np.asarray(grid, dtype=np.float64)
        rows, columns = g.shape[:2]
        across = np.roll(g, -1, axis=1) - np.roll(g, 1, axis=1) if closed else np.gradient(g, axis=1)
        normal = np.cross(across, np.gradient(g, axis=0))
        normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-9)
        of = matter if callable(matter) else lambda i, j: matter
        for i in range(rows - 1):
            for j in range(columns if closed else columns - 1):
                k = (j + 1) % columns
                first, places = len(self.triangles), ((i, j), (i, k), (i + 1, k), (i + 1, j))
                start = len(self.corners)
                self.plane([g[q] for q in places], of(i, j))
                for t in range(first, len(self.triangles)):
                    self.bends[t] = np.array([normal[places[c - start]] for c in self.triangles[t]])

    def bone(self, a, b, steps, front, matter, cut=0.55, first=True, last=True):
        """Something along a line. `steps`: how far along (0 to 1), half its width and depth, and how far beside and before the line it lies."""
        a, b = np.asarray(a, dtype=np.float64), np.asarray(b, dtype=np.float64)
        ways, shape, rings = frame(b - a, -np.asarray(front, dtype=np.float64)), chamfered(cut), []
        for step in steps:
            t, wide, deep, beside, before = (list(step) + [0, 0])[:5]
            middle = a + (b - a) * t + ways[:, 0] * beside - ways[:, 1] * before
            rings.append(middle + shape[:, :1] * wide * ways[:, 0] + shape[:, 1:] * deep * ways[:, 1])
        self.loft(rings, matter, first, last)

    def slab(self, outline, thick, ways, at, matter, edge=None, back=None):
        """A flat shape with a thickness. `outline` in its first two directions, the third one is its front."""
        flat, at = np.asarray(outline, dtype=np.float64), np.asarray(at, dtype=np.float64)
        front = at + flat @ ways[:, :2].T + ways[:, 2] * thick / 2
        behind = front - ways[:, 2] * thick
        self.plane(front, matter)
        self.plane(behind, back or matter)
        for i in range(len(flat)):
            j = (i + 1) % len(flat)
            self.plane([front[i], front[j], behind[j], behind[i]], edge or matter)

    def box(self, at, half, ways, matter, taper=1.0, cut=0.0):
        """`taper`: how large its far end is in the third direction."""
        shape = chamfered(cut) if cut else np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)], dtype=np.float64)
        rings = [np.asarray(at) + (np.column_stack([shape * np.asarray(half[:2]) * much, np.full(len(shape), high * half[2])])) @ ways.T
                 for high, much in ((-1, 1), (1, taper))]
        self.loft(rings, matter)

    def sheet(self, grid, thick, matter, lining=None):
        """Cloth or leather: rows of places, with a thickness. `lining` is what lies on the side to which its normals do not point."""
        g = np.asarray(grid, dtype=np.float64)
        across, down = np.gradient(g, axis=1), np.gradient(g, axis=0)
        normal = np.cross(across, down)
        normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-9)
        out, inside = g + normal * thick / 2, g - normal * thick / 2
        rows, columns = g.shape[:2]
        of = matter if callable(matter) else lambda i, j: matter
        within = (lining if callable(lining) else lambda i, j: lining) if lining else of
        for i in range(rows - 1):
            for j in range(columns - 1):
                self.plane([out[i, j], out[i, j + 1], out[i + 1, j + 1], out[i + 1, j]], of(i, j))
                self.plane([inside[i, j], inside[i, j + 1], inside[i + 1, j + 1], inside[i + 1, j]], within(i, j))
        for i in range(rows - 1):
            for j, k in ((0, 0), (columns - 1, columns - 2)):
                self.plane([out[i, j], out[i + 1, j], inside[i + 1, j], inside[i, j]], of(i, k))
        for j in range(columns - 1):
            for i, k in ((0, 0), (rows - 1, rows - 2)):
                self.plane([out[i, j], out[i, j + 1], inside[i, j + 1], inside[i, j]], of(k, j))

    def strap(self, points, over, wide, thick, matter, count=0):
        """A belt along some places. `over`: the way its outer side looks, one for each or one for all."""
        p = between(points, count) if count else np.asarray(points, dtype=np.float64)
        over = np.asarray(over, dtype=np.float64)
        if over.ndim == 1:
            over = np.repeat(over[None], len(p), axis=0)
        elif len(over) != len(p):
            over = between(over, len(p))
        along, rings = np.gradient(p, axis=0), []
        wide = np.broadcast_to(np.asarray(wide, dtype=np.float64), (len(p),)) if np.ndim(wide) == 0 or len(wide) == len(p) else np.interp(np.linspace(0, 1, len(p)), np.linspace(0, 1, len(wide)), wide)
        for i in range(len(p)):
            ways = frame(along[i], over[i])
            rings.append([p[i] + ways[:, 0] * x * wide[i] / 2 + ways[:, 1] * y * thick / 2 for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        self.loft(rings, matter)

    def arrays(self):
        of = np.array(self.of).reshape(-1, 3).astype(int)
        parts = [(np.array(self.corners).reshape(-1, 3), np.array(self.triangles).reshape(-1, 3).astype(int), of[:, 0], of[:, 1], of[:, 2], np.array(self.normals).reshape(-1, 3))]
        corners, planes = len(self.corners), self.planes
        for places, triangles, matters, part, _ in self.sculpted:
            a, b, c = (places[triangles[:, i]] for i in range(3))
            normal = np.cross(b - a, c - a)
            parts.append((places, triangles + corners, planes + np.arange(len(triangles)), matters, np.full(len(triangles), part), normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-12)))
            corners, planes = corners + len(places), planes + len(triangles)
        return tuple(np.concatenate([p[i] for p in parts]) for i in range(6))

    def mirrored(self):
        """Left and right changed over: the heroes are built right-handed, and the game counts on somebody left-handed."""
        over = np.array((-1.0, 1.0, 1.0))
        self.corners = [np.asarray(q) * over for q in self.corners]
        self.normals = [np.asarray(q) * over for q in self.normals]
        self.triangles = [[a, c, b] for a, b, c in self.triangles]
        self.bends = {t: np.asarray(n)[[0, 2, 1]] * over for t, n in self.bends.items()}
        self.sculpted = [(places * over, np.asarray(triangles)[:, [0, 2, 1]], matters, part, normals * over) for places, triangles, matters, part, normals in self.sculpted]
        for name in ('face', 'veil', 'shade', 'ears', 'flush'):
            if getattr(self, name, None):
                setattr(self, name, tuple(q * (over[:, None] if q.ndim == 2 else over) if isinstance(q, np.ndarray) else q for q in getattr(self, name)))
        return self

    def bent(self):
        """Of every triangle: which row of the normals is its own (-1: it is flat), and the normals of its corners."""
        of = np.full(len(self.triangles) + sum(len(p[1]) for p in self.sculpted), -1)
        rows = [np.array(list(self.bends.values())).reshape(-1, 3, 3)] + [p[4][p[1]] for p in self.sculpted]
        of[list(self.bends)] = np.arange(len(self.bends))
        of[len(self.triangles):] = len(self.bends) + np.arange(len(of) - len(self.triangles))
        return of, np.concatenate(rows)


CODE = """
void drawn(long n, const long *t, const double *u, const double *v, const double *f, long wide, long high, double *near_, int *seen, float *first, float *second) {
    for (long i = 0; i < n; i++) {
        long a = t[3 * i], b = t[3 * i + 1], c = t[3 * i + 2];
        double ux = u[b] - u[a], uy = v[b] - v[a], wx = u[c] - u[a], wy = v[c] - v[a], whole = ux * wy - uy * wx;
        if (whole < 1e-9 && whole > -1e-9) continue;
        double lx = u[a], hx = lx, ly = v[a], hy = ly;
        if (u[b] < lx) lx = u[b]; if (u[c] < lx) lx = u[c]; if (u[b] > hx) hx = u[b]; if (u[c] > hx) hx = u[c];
        if (v[b] < ly) ly = v[b]; if (v[c] < ly) ly = v[c]; if (v[b] > hy) hy = v[b]; if (v[c] > hy) hy = v[c];
        long x0 = lx < 0 ? 0 : (long)lx, y0 = ly < 0 ? 0 : (long)ly, x1 = (long)hx + 1, y1 = (long)hy + 1;
        if (x1 >= wide) x1 = wide - 1; if (y1 >= high) y1 = high - 1;
        for (long y = y0; y <= y1; y++) for (long x = x0; x <= x1; x++) {
            double px = x + 0.5 - u[a], py = y + 0.5 - v[a];
            double s = (px * wy - py * wx) / whole, r = (ux * py - uy * px) / whole;
            if (s < 0 || r < 0 || s + r > 1) continue;
            double d = f[a] + s * (f[b] - f[a]) + r * (f[c] - f[a]);
            long k = y * wide + x;
            if (d > near_[k]) { near_[k] = d; seen[k] = (int)i; first[k] = (float)s; second[k] = (float)r; }
        }
    }
}
"""
LIBRARY = None


def drawn(u, v, near, triangles, wide, high):
    """Which triangle is in front at every pixel, and where in it. The compiler of this machine makes it fast."""
    global LIBRARY
    if LIBRARY is None:
        folder = tempfile.mkdtemp()
        open(folder + '/drawn.c', 'w').write(CODE)
        subprocess.run(['cc', '-O3', '-shared', '-fPIC', '-o', folder + '/drawn.so', folder + '/drawn.c'], check=True)
        LIBRARY = ctypes.CDLL(folder + '/drawn.so')
    out = np.full((high, wide), -1e9), np.full((high, wide), -1, np.int32), np.zeros((high, wide), np.float32), np.zeros((high, wide), np.float32)
    held = [np.ascontiguousarray(triangles, np.int64), *(np.ascontiguousarray(a, np.float64) for a in (u, v, near))]
    to = lambda a: a.ctypes.data_as(ctypes.c_void_p)
    LIBRARY.drawn(ctypes.c_long(len(held[0])), *map(to, held), ctypes.c_long(wide), ctypes.c_long(high), *map(to, out))
    return out


class Seen:
    """What a camera sees of a figure: of every pixel its plane, matter, part, normal and place."""

    def __init__(self, cut, turned=0.0, down=56.0, fine=15.0, over=3, rows=1.0, margin=0.8):
        self.cut, self.over, self.fine, self.rows = cut, over, fine, rows
        a, e = math.radians(turned), math.radians(down)
        self.right = vec(math.cos(a), math.sin(a), 0)
        self.eye = vec(math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e))
        self.up = np.cross(self.eye, self.right)
        corners, triangles, planes, matters, parts, normals = cut.arrays()
        sharp = fine * over
        u, v, near = corners @ self.right * sharp, -(corners @ self.up) * rows * sharp, corners @ self.eye
        edge = margin * sharp
        self.left, self.top = math.floor((u.min() - edge) / over) * over, math.floor((v.min() - edge) / over) * over
        wide = math.ceil((u.max() + edge - self.left) / over) * over
        high = math.ceil((v.max() + edge - self.top) / over) * over
        u, v = u - self.left, v - self.top
        self.near, seen, first, second = drawn(u, v, near, triangles, wide, high)
        self.there = seen >= 0
        safe = np.maximum(seen, 0)
        self.plane, self.matter, self.part, self.which = planes[safe], matters[safe], parts[safe], safe
        normal = normals[self.plane]
        if cut.bends or cut.sculpted:
            of, bends = cut.bent()
            at = np.where(self.there, of[safe], -1)
            here = at >= 0
            s, r = first[here][:, None], second[here][:, None]
            round_ones = bends[at[here]]
            normal[here] = round_ones[:, 0] * (1 - s - r) + round_ones[:, 1] * s + round_ones[:, 2] * r
            normal[here] /= np.maximum(np.linalg.norm(normal[here], axis=1, keepdims=True), 1e-9)
        self.normal = normal * np.where(normal @ self.eye < 0, -1, 1)[..., None]
        y, x = np.mgrid[0:high, 0:wide]
        self.place = ((x + 0.5 + self.left) / sharp)[..., None] * self.right - ((y + 0.5 + self.top) / sharp / rows)[..., None] * self.up + np.where(self.there, self.near, 0)[..., None] * self.eye

    def lines(self, wide, step=0.7):
        """Where something lies closely behind the edge of something else, or beside the figure."""
        size = max(int(round(wide * self.fine * self.over)), 1)
        disc = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * size + 1, 2 * size + 1))
        near = np.where(self.there, self.near, -1e3).astype(np.float32)
        return cv2.dilate(near, disc) - near > step

    def creases(self, wide=0.045, least=0.62):
        """The furrows of round matter, where two locks or two fingers meet: how much the light bends inwards there, 0 to 1."""
        d = max(int(round(wide * self.fine * self.over)), 1)
        out = np.zeros(self.near.shape)
        for axis, way in ((1, self.right), (0, -self.up)):
            along = self.normal @ way
            a, b = np.roll(along, d, axis), np.roll(along, -d, axis)
            near_a, near_b = np.roll(self.near, d, axis), np.roll(self.near, -d, axis)
            alike = self.there & (np.abs(near_a - self.near) < 0.5) & (np.abs(near_b - self.near) < 0.5)
            out = np.maximum(out, np.where(alike, a - b, 0))
        return np.clip((out - least) / 0.35, 0, 1)

    def ridges(self, least=0.42):
        """The edges between planes of one part: 1 where they stand out, -1 where they go in. `least`: how much they have to bend."""
        out = np.zeros(self.near.shape, dtype=np.int8)
        for y, x in ((0, 1), (1, 0)):
            a, b = (slice(None, -y or None), slice(None, -x or None)), (slice(y, None), slice(x, None))
            both = self.there[a] & self.there[b] & (self.part[a] == self.part[b]) & (self.plane[a] != self.plane[b]) & (np.abs(self.near[a] - self.near[b]) < 0.25)
            bend = np.sum((self.normal[a] - self.normal[b]) * (self.place[a] - self.place[b]), axis=2) * self.fine * self.over
            both &= np.linalg.norm(self.normal[a] - self.normal[b], axis=2) > least
            for part in (a, b):
                target = out[part]
                target[both & (bend > 0.05)] = 1
                target[both & (bend < -0.05)] = -1
        return out


class Openness:
    """How much of the sky the places of a figure see, and whether something of him keeps a light from them."""

    def __init__(self, cut, floor=True, each=0.22):
        corners, triangles, planes, _, _, normals = cut.arrays()
        a, b, c = (corners[triangles[:, i]] for i in range(3))
        area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
        count = np.maximum((area / each ** 2 * 1.6).astype(int), 1)
        of = np.repeat(np.arange(len(triangles)), count)
        chance = np.random.default_rng(3)
        s, r = chance.random(len(of)), chance.random(len(of))
        s, r = np.where(s + r > 1, 1 - s, s), np.where(s + r > 1, 1 - r, r)
        self.places = a[of] + (b[of] - a[of]) * s[:, None] + (c[of] - a[of]) * r[:, None]
        self.normals = normals[planes[of]]
        self.each = each
        self.tree = cKDTree(self.places)
        self.floor, self.known = floor, {}

    def hidden(self, way, places, slack=0.45):
        """Which places have something of him before them on the way to a light, by samples. Good enough for the light from everywhere."""
        ways = frame(way, vec(0.13, 0.31, 0.94))
        own, far = np.floor(self.places @ ways[:, :2] / self.each).astype(int), self.places @ ways[:, 2]
        low = own.min(axis=0) - 2
        size = own.max(axis=0) - low + 3
        grid = np.full(size, -1e9)
        np.maximum.at(grid, tuple((own - low).T), far)
        grid = cv2.morphologyEx(np.maximum(grid, -1e3).astype(np.float32), cv2.MORPH_CLOSE, np.ones((2, 2), np.uint8))
        at = np.floor(places @ ways[:, :2] / self.each).astype(int) - low
        inside = np.all((at >= 0) & (at < size), axis=1)
        at = np.clip(at, 0, size - 1)
        return inside & (grid[at[:, 0], at[:, 1]] > places @ ways[:, 2] + slack)

    def light(self, count=40):
        """How much light from all around, more from above, gets to each sample, on both of its sides. Worked out once."""
        if count in self.known:
            return self.known[count]
        ways = []
        for i in range(count):
            z = 1 - 1.25 * (i + 0.5) / count
            r, turned = math.sqrt(max(1 - z * z, 0)), i * 2.39996
            ways.append((r * math.cos(turned), r * math.sin(turned), z))
        points, face = self.places, self.normals
        got, most = np.zeros((2, len(points))), np.zeros(2)
        for way in np.array(ways):
            much = 0.55 + 0.45 * way[2]
            free, fall = ~self.hidden(way, points), face @ way
            for i, sign in enumerate((1, -1)):  # both sides of cloth
                got[i] += np.maximum(fall * sign, 0) * much * free
                most[i] += much * 0.25
        self.known[count] = got / most[:, None]
        return self.known[count]

    def of(self, places, normals, count=40):
        """0 to 1."""
        got, face = self.light(count), self.normals
        far, near = self.tree.query(places, k=40, workers=4)
        side = (np.sum(face[near] * normals[:, None], axis=2) < 0).astype(int)
        alike = np.abs(np.sum(face[near] * normals[:, None], axis=2)) + 0.05
        weight = alike ** 6 * np.exp(-(far / 0.55) ** 2) + 1e-9
        return np.sum(got[side, near] * weight, axis=1) / np.sum(weight, axis=1)


class Shadow:
    """What a light far away sees. A place lies in the shade if something else is nearer to it."""

    def __init__(self, cut, way, fine=10.0):
        way = unit(way)
        self.seen = Seen(cut, math.degrees(math.atan2(way[0], -way[1])), math.degrees(math.asin(way[2])), fine, 1)

    def on(self, places, slack=0.35):
        s = self.seen
        u = (places @ s.right * s.fine - s.left).astype(int).clip(0, s.near.shape[1] - 1)
        v = (-(places @ s.up) * s.fine - s.top).astype(int).clip(0, s.near.shape[0] - 1)
        return s.near[v, u] > places @ s.eye + slack
