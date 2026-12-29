"""Round matter by distance, as a sculptor works: lumps that run into each other, and hollows. A shape is a function of places (N, 3) that is below 0 inside."""
import multiprocessing

import numpy as np
from skimage.measure import marching_cubes

from ways import unit, vec


def ball(at, radii, ways=None):
    at, r = vec(*at), np.broadcast_to(np.asarray(radii, float), 3)

    def far(p):
        q = p - at
        q = q @ ways if ways is not None else q
        k = np.linalg.norm(q / r, axis=1)
        return k * (k - 1) / np.maximum(np.linalg.norm(q / r ** 2, axis=1), 1e-9)
    return far


def limb(a, b, first, last=None, flat=None, over=(0, 0, 1)):
    """From a to b, thick `first` and `last`. `flat`: how much thinner it is along `over`."""
    a, b, last = vec(*a), vec(*b), first if last is None else last
    along = b - a
    length = along @ along
    thin = unit(vec(*over) - along * (vec(*over) @ along) / max(length, 1e-12)) if flat else None

    def far(p):
        q = p - a
        t = np.clip(q @ along / max(length, 1e-12), 0, 1)
        away = q - t[:, None] * along
        if flat:
            s = away @ thin
            away = away + thin * (s / flat - s)[:, None]
        d = np.linalg.norm(away, axis=1) - (first + (last - first) * t)
        return d * (flat ** 0.5 if flat else 1)
    return far


def both(k, *shapes):
    """All of them, run into each other over a width of k."""
    def far(p):
        d = shapes[0](p)
        for shape in shapes[1:]:
            e = shape(p)
            h = np.maximum(k - np.abs(d - e), 0) / max(k, 1e-9)
            d = np.minimum(d, e) - h * h * k / 4
        return d
    return far


def without(k, shape, *hollows):
    def far(p):
        d = shape(p)
        for hollow in hollows:
            e = -hollow(p)
            h = np.maximum(k - np.abs(d - e), 0) / max(k, 1e-9)
            d = np.maximum(d, e) + h * h * k / 4
        return d
    return far


def within(k, shape, *others):
    return without(k, shape, *[(lambda p, o=o: -o(p)) for o in others])


def near(shape, at, reach):
    """The same, but worked out only near it: `reach` is how far its surface lies from `at` at most."""
    at = vec(*at)

    def far(p):
        d = np.linalg.norm(p - at, axis=1) - reach
        close = d < reach * 0.6
        if close.any():
            d[close] = shape(p[close])
        return d
    return far


def mirrored(shape):
    """The same on his other side (x and -x)."""
    return lambda p: shape(np.column_stack([np.abs(p[:, 0]), p[:, 1:]]))


def thicker(shape, much):
    return lambda p: shape(p) - much


JOBS = []


def work(i):
    return JOBS[i]()


def worked(jobs, hands=6):
    """Surfaces that do not need each other, made side by side. Each job gives a list of pieces."""
    global JOBS
    JOBS = list(jobs)
    if len(JOBS) < 2:
        return [job() for job in JOBS]
    with multiprocessing.get_context('fork').Pool(min(hands, len(JOBS))) as pool:
        return pool.map(work, range(len(JOBS)), chunksize=1)


def slopes(shape, p, h=1e-3):
    out = np.empty_like(p)
    for axis in range(3):
        step = np.zeros(3)
        step[axis] = h
        out[:, axis] = (shape(p + step) - shape(p - step)) / (2 * h)
    return out


def skin(shape, low, high, each):
    """Its surface: places, triangles, the way each place faces."""
    low, high = vec(*low), vec(*high)
    sizes = np.ceil((high - low) / each).astype(int) + 1
    block = 5
    sizes = np.ceil(sizes / block).astype(int) * block
    axes = [low[i] + np.arange(sizes[i]) * each for i in range(3)]
    middles = np.stack(np.meshgrid(*[low[i] + (np.arange(sizes[i] // block) * block + (block - 1) / 2) * each for i in range(3)], indexing='ij'), axis=-1)
    rough = shape(middles.reshape(-1, 3)).reshape(middles.shape[:3])
    grid = rough.repeat(block, 0).repeat(block, 1).repeat(block, 2).astype(np.float32)  # far from the surface a rough value does
    close = (np.abs(rough) < each * block * 1.35).repeat(block, 0).repeat(block, 1).repeat(block, 2)
    i, j, k = np.nonzero(close)
    grid[i, j, k] = shape(np.column_stack([axes[0][i], axes[1][j], axes[2][k]]))
    places, triangles, _, _ = marching_cubes(grid, 0.0)
    places = places * each + low
    for _ in range(2):
        way = slopes(shape, places)
        size = np.maximum(np.linalg.norm(way, axis=1), 0.2)
        places = places - way * np.clip(shape(places) / size ** 2, -each / 2, each / 2)[:, None]
    normal = slopes(shape, places)
    normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
    a, b, c = (places[triangles[:, i]] for i in range(3))
    turned = np.sum(np.cross(b - a, c - a) * normal[triangles].mean(axis=1), axis=1) < 0
    triangles = triangles.copy()
    triangles[turned] = triangles[turned][:, ::-1]
    return places, triangles, normal


def first(shape, start, way, reach, steps=48):
    """Where lines from `start` along `way` first meet a shape."""
    start = np.atleast_2d(start)
    ts = np.linspace(0, reach, steps)
    d = np.array([shape(start + t * way) for t in ts])
    hit = np.argmax(d < 0, axis=0)
    low, high = ts[np.maximum(hit - 1, 0)], ts[hit]
    for _ in range(14):
        half = (low + high) / 2
        inside = shape(start + half[:, None] * way) < 0
        low, high = np.where(inside, low, half), np.where(inside, half, high)
    return start + ((low + high) / 2)[:, None] * way


def outward(ring, much):
    """A closed line in a plane (n, 2), moved outwards. `much` may differ from corner to corner."""
    ahead = np.roll(ring, -1, axis=0) - np.roll(ring, 1, axis=0)
    ahead /= np.maximum(np.linalg.norm(ahead, axis=1, keepdims=True), 1e-9)
    side = np.column_stack([ahead[:, 1], -ahead[:, 0]])
    side *= np.sign(np.sum(side * (ring - ring.mean(axis=0))))
    return ring + side * np.broadcast_to(much, len(ring))[:, None]


def inside(ring, points):
    """Which points of a plane lie within a closed line."""
    a, b = ring, np.roll(ring, -1, axis=0)
    x, y = points[:, None, 0], points[:, None, 1]
    cross = (a[:, 1] > y) != (b[:, 1] > y)
    at = a[:, 0] + (y - a[:, 1]) * (b[:, 0] - a[:, 0]) / np.where(b[:, 1] == a[:, 1], 1e-12, b[:, 1] - a[:, 1])
    return (np.sum(cross & (x < at), axis=1) % 2) == 1


def borders(triangles):
    """The open edges of a surface as closed lines of places."""
    edges = np.vstack([triangles[:, [0, 1]], triangles[:, [1, 2]], triangles[:, [2, 0]]])
    there = set(map(tuple, edges.tolist()))
    after = {a: b for a, b in there if (b, a) not in there}
    out = []
    while after:
        a, b = after.popitem()
        line = [a]
        while b != a and b in after:
            line.append(b)
            b = after.pop(b)
        out.append(line)
    return out


def sewn(places, line, ring):
    """Triangles between two closed lines, by always taking the shorter way across. The line runs as `borders` gives it, the ring the same way."""
    a, b = places[line], places[ring]
    start = np.unravel_index(np.argmin(np.linalg.norm(a[:, None] - b[None], axis=2)), (len(a), len(b)))
    line, ring = list(np.roll(line, -start[0])), list(np.roll(ring, -start[1]))
    i, j, out = 0, 0, []
    while i < len(line) or j < len(ring):
        p, q = line[i % len(line)], ring[j % len(ring)]
        p2, q2 = line[(i + 1) % len(line)], ring[(j + 1) % len(ring)]
        far_p = np.linalg.norm(places[p2] - places[q]) if i < len(line) else 1e9
        far_q = np.linalg.norm(places[q2] - places[p]) if j < len(ring) else 1e9
        if far_p <= far_q:
            out.append((p2, p, q))
            i += 1
        else:
            out.append((p, q, q2))
            j += 1
    return np.array(out)


def smoothed(places, triangles):
    a, b, c = (places[triangles[:, i]] for i in range(3))
    face = np.cross(b - a, c - a)
    out = np.zeros_like(places)
    for i in range(3):
        np.add.at(out, triangles[:, i], face)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


def painted(places, triangles, normals, name_of, levels=2):
    """Gives each triangle the matter that lies there, and splits those that lie across a border, so that borders run smoothly. `name_of(places, ways they face)`."""
    for _ in range(levels):
        known, of = np.unique(name_of(places, normals), return_inverse=True)
        mixed = (of[triangles] != of[triangles[:, :1]]).any(axis=1)
        if not mixed.any():
            break
        t = triangles[mixed]
        edges = np.sort(np.vstack([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1)
        some, at = np.unique(edges, axis=0, return_inverse=True)
        a, b, c = (at.reshape(-1)[i * len(t):(i + 1) * len(t)] + len(places) for i in range(3))
        places = np.vstack([places, places[some].mean(axis=1)])
        middle = normals[some].mean(axis=1)
        normals = np.vstack([normals, middle / np.maximum(np.linalg.norm(middle, axis=1, keepdims=True), 1e-9)])
        triangles = np.vstack([triangles[~mixed], np.column_stack([t[:, 0], a, c]), np.column_stack([a, t[:, 1], b]), np.column_stack([c, b, t[:, 2]]), np.column_stack([a, b, c])])
    return places, triangles, normals, name_of(places[triangles].mean(axis=1), normals[triangles].mean(axis=1))


def block(at, half, ways=None, edge=0.1):
    """A box with round edges."""
    at, half = vec(*at), vec(*half) - edge

    def far(p):
        q = p - at
        q = np.abs(q @ ways if ways is not None else q) - half
        return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(axis=1), 0) - edge
    return far


def side(at, way):
    """Everything that lies behind a plane: `way` leads out of it."""
    at, way = vec(*at), unit(vec(*way))
    return lambda p: (p - at) @ way


def chain(points, thick, k=0.02, flat=None, over=None):
    """A line of limbs. `thick`: one number for each point."""
    pieces = [limb(points[i], points[i + 1], thick[i], thick[i + 1], flat, over[i] if over is not None else (0, 0, 1)) for i in range(len(points) - 1)]
    middle = np.mean(points, axis=0)
    reach = max(np.linalg.norm(np.asarray(p) - middle) + t for p, t in zip(points, thick))
    return near(both(k, *pieces), middle, reach * 1.05)


def moved(shape, at, ways, size=1.0):
    """The shape, set to a place, turned and made larger."""
    at, ways = vec(*at), np.asarray(ways)
    return lambda p: shape((p - at) @ ways / size) * size
