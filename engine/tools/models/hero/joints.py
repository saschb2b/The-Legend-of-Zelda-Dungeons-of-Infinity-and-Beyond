"""How far her shoulders, elbows and wrists turn in each movement, and which of them no arm could do: joints.py [MOVE…]
raised: upper arm from hanging, wrung: turned round itself against the shoulder, elbow: 0 is a straight arm, fastest: the upper arm (degrees) and the hand (pixels) in a step, as the chest has them."""
import sys

import numpy as np

from bones import NAMES, shortest
from moves import Moves
from ways import unit

WRUNG, STRAIGHT, WRIST, FASTEST, FAR = 105, 25, 97, 60, 2.5  # Who throws or strikes may do more (skeleton.md)


def degrees(cosine):
    return np.degrees(np.arccos(np.clip(cosine, -1, 1)))


def of(moves, name, side):
    """Raised, wrung, elbow and wrist in every step, and how far the upper arm and the hand got since the last one."""
    turns, places, _, _ = moves.of(name)
    collar, arm, fore, hand = (NAMES.index(part + side) for part in ('collar', 'arm', 'fore', 'hand'))
    chest = NAMES.index('chest')
    rest = unit(moves.skeleton.at_rest[fore] - moves.skeleton.at_rest[arm])
    rows, before, was = [], None, None
    for r, p in zip(turns, places):
        here = r[collar].T @ r[arm]
        along = here @ rest
        left = shortest(rest, along).T @ here  # what is left of it when it points there the shortest way
        axis = np.array((left[2, 1] - left[1, 2], left[0, 2] - left[2, 0], left[1, 0] - left[0, 1]))
        upper, lower = unit(p[fore] - p[arm]), unit(p[hand] - p[fore])
        fast = 0 if before is None else degrees((np.trace(before.T @ here) - 1) / 2)
        at = r[chest].T @ (p[hand] - p[chest])
        far = 0 if was is None else np.linalg.norm(at - was)
        rows.append((degrees(-upper[2]), np.degrees(np.arctan2(axis @ rest, np.trace(left) - 1)), degrees(upper @ lower), degrees((np.trace(r[fore].T @ r[hand]) - 1) / 2), fast, far))
        before, was = here, at
    return np.array(rows).T


if __name__ == '__main__':
    all_moves, wrong = Moves('taper'), 0
    for name in sys.argv[1:] or all_moves.all:
        for side, who in (('_l', 'glove'), ('_r', 'other')):
            raised, wrung, elbow, wrist, fast, far = of(all_moves, name, side)
            faults = [text for bad, text in ((np.abs(wrung).max() > WRUNG, 'WRUNG'), (elbow.min() < STRAIGHT, 'STRAIGHT'), (wrist.max() > WRIST, 'WRIST'), (fast.max() > FASTEST or far.max() > FAR, 'JUMPS')) if bad]
            wrong += bool(faults)
            print(f'{name:18s} {who}  raised {raised.min():4.0f} to {raised.max():3.0f}  wrung {wrung.min():4.0f} to {wrung.max():3.0f}  elbow {elbow.min():3.0f} to {elbow.max():3.0f}  wrist {wrist.max():3.0f}  fastest {fast.max():3.0f} {far.max():4.1f}  {" ".join(faults)}')
    print(f'{wrong} arms with something that no arm does')
