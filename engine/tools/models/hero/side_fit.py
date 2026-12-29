"""What goes wrong when one sees a figure from the side, in numbers: python side_fit.py HERO [MOVE]
nose: does it have a bone, or is it a peg? neck: does it carry the head, or lean into the back? sheath: does it lie on the body, or float beside it?"""
import importlib
import sys

import numpy as np
from scipy.spatial import cKDTree

from body import Person
from bones import NAMES, Skeleton, aside, corners, weights
from light_show import Light
from moves import Moves
from ways import unit

name, move = sys.argv[1], (sys.argv[2:] or ['stand'])[0]
hero, light, moves = importlib.import_module(name), Light(name), Moves(name)
carried, chance = weights(moves.skeleton, light), np.random.default_rng(2)


def on(groups, places, many=400):
    """Places all over the triangles of these groups."""
    a, b, c = (places[light.triangles[np.isin(light.group, [i for i, n in enumerate(light.names) if n in groups])][:, k]] for k in range(3))
    r = chance.random((many, 2))
    r = np.where(r.sum(axis=1, keepdims=True) > 1, 1 - r, r)
    return (a[:, None] + (b - a)[:, None] * r[None, :, :1] + (c - a)[:, None] * r[None, :, 1:]).reshape(-1, 3)


# Her line from brow to chin, as the game shows it from the side, in heights of her head
at, ways = moves.skeleton.rest['head']
back, ahead, _ = aside(hero)
slid = light.places + ((carried[:, NAMES.index('eyes')] * back - carried[:, NAMES.index('nose')] * ahead)[:, None] * ways[:, 1] * hero.BUILD['head'])
face = (on(('face', 'mouth smile', 'right eye open', 'left eye open'), slid) * (-1, 1, 1) - at) @ ways / hero.BUILD['head']
face = face[(np.abs(face[:, 0]) < .012) & (face[:, 1] < 0)]
line = lambda high: float(-face[np.abs(face[:, 2] - high) < .008][:, 1].min())
root, tip, lip, chin, brow = (line(high) for high in (.44, .285, .19, .07, .54))
slant = lambda upper, lower, far: np.degrees(np.arctan2(lower - upper, far))
ridge = np.hypot(tip - root, .155)
print(f'nose    its ridge stands {slant(root, tip, .155) - slant(brow, chin, .47):.0f} degrees off the face (21 to 42), its tip {(tip - line(.205)) / ridge:.2f} of the ridge before the lip (a peg is .6 and more)')
print(f'lips    {line(.19) - chin - (tip - chin) * .12 / .215:+.3f} before the line from tip to chin (-.02 to +.01; far behind it is a mouth that is pushed in)')

# Front and back of the bare neck
person = Person(hero.POSES['neutral'], hero.BUILD)
bare, ys, middles = person.bare(), np.linspace(-4, 4.5, 851), []
for high in np.arange(16.2, 13.7, -.4):
    inside = ys[bare(np.column_stack([np.zeros_like(ys), ys, np.full_like(ys, high)])) < 0]
    middles.append((inside.min() + inside.max()) / 2)
print(f'neck    its foot lies {middles[-1] - middles[0]:+.2f} behind its upper end (has to be more than 0)')

# How much air there is between a sheath and what it hangs on, all along it
if 'sheath' in NAMES:
    turns, places, large, _ = moves.of(move, 60)
    moved, _ = corners(light, carried, moves.skeleton, turns[0], places[0], large[0])
    body, sheath = cKDTree(on(('body', 'legs', 'skirt', 'tail1', 'tail-1', 'boot1', 'boot-1'), moved, 60)), on(('sheath',), moved)
    middle = sheath.mean(axis=0)
    way = np.linalg.svd(sheath[::50] - middle)[2][0]
    way = way if way[2] < 0 else -way
    along = (sheath - middle) @ way
    along = (along - along.min()) / np.ptp(along)
    air = [body.query(sheath[(along >= a) & (along < a + .1)])[0].min() for a in np.arange(0, 1, .1)]
    print(f'sheath  {np.degrees(np.arcsin(-way[2])):.0f} degrees below level; air from its mouth to its tip:', ' '.join(f'{a:.1f}' for a in air), 'pixels')
