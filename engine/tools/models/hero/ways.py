"""Places and directions for the figures. x goes to his left, he looks to -y, z goes up. One unit is one pixel of the game."""
import math

import numpy as np


def vec(*v):
    return np.array(v, dtype=np.float64)


def unit(v):
    v = np.asarray(v, dtype=np.float64)
    return v / max(np.linalg.norm(v), 1e-9)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, dtype=np.float64) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def turn(axis, degrees):
    a = unit(axis)
    r = math.radians(degrees)
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(r) * k + (1 - math.cos(r)) * (k @ k)


def angles(yaw=0, pitch=0, roll=0):
    """Turned to his left, bent forward, tilted to his left (degrees)."""
    return turn((0, 0, 1), yaw) @ turn((1, 0, 0), pitch) @ turn((0, 1, 0), roll)


def frame(ahead, over):
    """Three directions as columns: beside, over, ahead."""
    z = unit(ahead)
    y = np.asarray(over, dtype=np.float64)
    y = unit(y - z * np.dot(y, z))
    return np.stack([np.cross(y, z), y, z], axis=1)


def reach(a, b, upper, lower, pole, soft=False):
    """Elbow or knee between two ends. `pole` is the way it points. The second end comes nearer if it is too far away, or if it is `soft` a little before that."""
    a, b = np.asarray(a, dtype=np.float64), np.asarray(b, dtype=np.float64)
    ahead = unit(b - a)
    far = softly(np.linalg.norm(b - a), upper + lower) if soft else min(np.linalg.norm(b - a), (upper + lower) * 0.997)
    b = a + ahead * far
    x = (upper ** 2 - lower ** 2 + far ** 2) / (2 * far)
    side = np.asarray(pole, dtype=np.float64)
    side = unit(side - ahead * np.dot(side, ahead))
    return a + ahead * x + side * math.sqrt(max(upper ** 2 - x * x, 0)), b


def off_floor(top, end, least, behind=(0, 0, 0)):
    """The end of something of fixed length that hangs from `top`, laid on the floor where it would go through it: as far around as it was going, or `behind` if it hangs straight."""
    top, end = np.asarray(top, dtype=np.float64), np.asarray(end, dtype=np.float64)
    if end[2] >= least:
        return end
    long = np.linalg.norm(end - top)
    up = min(max(least - top[2], -long), long)
    along = (end - top) * (1, 1, 0) + np.asarray(behind, dtype=np.float64) * (1, 1, 0) * .25 * long
    return top + unit(along) * math.sqrt(max(long * long - up * up, 0)) + vec(0, 0, up)


def knee_up(hip, knee, ankle, least):
    """The knee turned around the line from hip to ankle as little as it takes to keep it so high."""
    ahead = unit(ankle - hip)
    middle = hip + ahead * ((knee - hip) @ ahead)
    out = knee - middle
    beside = np.cross(ahead, out)
    a, b, need = out[2], beside[2], least - middle[2]
    most = math.hypot(a, b)
    if a >= need or most < 1e-6:
        return knee
    best, wide = math.atan2(b, a), math.acos(min(max(need / most, -1), 1))
    angle = best - wide if best > 0 else best + wide
    return middle + out * math.cos(angle) + beside * math.sin(angle)


def softly(far, long):
    """How far a hand really gets that wants to be so far away: an arm that is nearly stretched gives less and less, and it never locks."""
    free, rest = .88 * long, .085 * long
    return far if far <= free else free + rest * (1 - math.exp(-(far - free) / rest))


def quaternion(r):
    """x, y, z, w of turns."""
    r = np.asarray(r, float)
    trace = np.trace(r, axis1=-2, axis2=-1)
    choice = np.stack([r[..., 0, 0], r[..., 1, 1], r[..., 2, 2], trace], axis=-1).argmax(axis=-1)
    out = np.empty((*r.shape[:-2], 4))
    for i in range(3):
        j, k = (i + 1) % 3, (i + 2) % 3
        one = np.empty_like(out)
        one[..., i], one[..., j], one[..., k], one[..., 3] = 1 - trace + 2 * r[..., i, i], r[..., j, i] + r[..., i, j], r[..., k, i] + r[..., i, k], r[..., k, j] - r[..., j, k]
        out = np.where((choice == i)[..., None], one, out)
    last = np.stack([r[..., 2, 1] - r[..., 1, 2], r[..., 0, 2] - r[..., 2, 0], r[..., 1, 0] - r[..., 0, 1], 1 + trace], axis=-1)
    out = np.where((choice == 3)[..., None], last, out)
    return out / np.linalg.norm(out, axis=-1, keepdims=True)


def between(points, count):
    """A smooth line through some points."""
    p = np.asarray(points, dtype=np.float64)
    q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for t in np.linspace(0, len(p) - 1, count):
        i = min(int(t), len(p) - 2)
        f, (a, b, c, d) = t - i, q[i:i + 4]
        out.append(0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3))
    return np.array(out)


def finer(grid, rows, columns):
    """More rows and columns between those of a grid, on smooth lines."""
    g = np.array([between(row, columns) for row in np.asarray(grid, dtype=np.float64)])
    return np.array([between(g[:, j], rows) for j in range(columns)]).transpose(1, 0, 2)
