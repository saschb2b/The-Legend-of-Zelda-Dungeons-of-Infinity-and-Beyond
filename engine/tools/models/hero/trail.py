"""What trails behind a figure: chains that hang from it, pulled down by their weight, held back by the air, moved by nothing but the figure itself. The game does the same (view/hero_trail.h), here it is for
movements that go round and round."""
import numpy as np

from ways import unit


def chain(anchors, steps, long, weight=260.0, air=5.0, wind=(0, 0, 0), stiff=0.0, rest=None, rounds=3, floor=.5, inner=4):
    """`anchors(t)`: where the chain hangs at each step, a list with one place for each step. `long`: the lengths of its links. `wind`: how the air moves past the figure, in units for a second.
    `rest(i)`: which way each link likes to look then, and `stiff` how much. Gives for each step the places of all nodes, the last round only."""
    n, each = len(long) + 1, 1 / 60
    wind = np.asarray(wind, float)
    first = np.asarray(anchors[0], float)
    ways = rest(0) if rest else [(0, 0, -1)] * len(long)
    q = np.vstack([first, first + np.cumsum([unit(w) * l for w, l in zip(ways, long)], axis=0)])
    v = np.zeros_like(q)
    out = []
    for turn in range(rounds):
        for i in range(steps):
            goal, before = np.asarray(anchors[i], float), np.asarray(anchors[i - 1], float)
            for k in range(inner):
                h = each / inner
                v[1:] += (np.array((0, 0, -weight)) - air * (v[1:] - wind)) * h
                if rest and stiff:
                    likes = rest(i)
                    for j in range(1, n):
                        v[j] += (q[j - 1] + unit(likes[j - 1]) * long[j - 1] - q[j]) * stiff * h
                old = q.copy()
                q[1:] += v[1:] * h
                q[0] = before + (goal - before) * (k + 1) / inner
                for _ in range(6):
                    for j in range(1, n):
                        d = q[j] - q[j - 1]
                        far = max(np.linalg.norm(d), 1e-6)
                        pull = d * (1 - long[j - 1] / far)
                        if j == 1:
                            q[j] -= pull
                        else:
                            q[j] -= pull * .5
                            q[j - 1] += pull * .5
                    q[0] = before + (goal - before) * (k + 1) / inner
                q[1:, 2] = np.maximum(q[1:, 2], floor)
                v[1:] = (q[1:] - old[1:]) / h
            if turn == rounds - 1:
                out.append(q.copy())
    return np.array(out)
