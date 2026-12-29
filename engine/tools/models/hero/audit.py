"""Goes through every step of every movement and names what no eye would find in fifty films: audit.py [MOVE…]
floor: a boot, the coat, the plait or the sheath goes below it, or both boots hang over it; jumps: a joint is somewhere else one step later; loops: the last step does not lead back to the first one.
Pixels, as the game has them."""
import sys

import numpy as np

from bones import NAMES, corners, weights
from light_show import Light
from moves import Moves

IN_AIR = ('fall', 'hurt', 'hurt_first', 'doomed', 'dead', 'star', 'down_1', 'down_2', 'down_3', 'down_4')  # the ones in which she leaves the ground or lies on it
BELOW, OVER, JUMP = .35, .45, 2.6
PARTS = {'boots': ('boot',), 'plait': ('hair',), 'coat': ('tail',), 'sheath': ('sheath',), 'glove': ('glove',), 'body': ('body', 'legs')}


def main(names):
    light, moves = Light('taper'), Moves('taper')
    much = weights(moves.skeleton, light)
    light.wear()
    group = np.zeros(len(light.places), int) - 1
    group[light.triangles.reshape(-1)] = np.repeat(light.group, 3)
    of = {part: np.isin(group, [i for i, n in enumerate(light.names) if str(n).startswith(begins)]) for part, begins in PARTS.items()}
    side = {s: np.isin(group, [i for i, n in enumerate(light.names) if str(n) == f'boot{s}']) for s in (1, -1)}
    found = 0
    for name in names or moves.all:
        turns, places, large, _ = moves.of(name)
        low, feet, said = {part: [] for part in PARTS}, [], []
        for t, p, l in zip(turns, places, large):
            q, _ = corners(light, much, moves.skeleton, t, p, l)
            for part, who in of.items():
                low[part].append(q[who, 2].min())
            feet.append([q[who, 2].min() for who in side.values()])
        low, feet = {k: np.array(v) for k, v in low.items()}, np.array(feet)
        for part, z in low.items():
            if z.min() < -BELOW:
                said.append(f'{part} {-z.min():.1f} below the floor at {z.argmin()} of {len(z) - 1}')
        if name not in IN_AIR and not moves.all[name].get('ahead') and feet.min(axis=1).max() > OVER:
            said.append(f'both boots {feet.min(axis=1).max():.1f} over the floor at {feet.min(axis=1).argmax()}')
        chest = NAMES.index('chest')
        at = np.array([(p - p[chest]) @ t[chest] for t, p in zip(turns, places)])  # as the chest has them
        far = np.linalg.norm(np.diff(at, axis=0), axis=2)
        aside = [i for i, n in enumerate(NAMES) if n.startswith(('knife', 'string', 'sheath', 'flame', 'root', 'finger', 'tip', 'thumb'))]  # carried by a hand, or by what carries that
        far[:, aside] = 0
        for bone in np.flatnonzero(far.max(axis=0) > JUMP):
            said.append(f'{NAMES[bone]} jumps {far[:, bone].max():.1f} at {far[:, bone].argmax()}')
        if moves.all[name].get('loop') and len(at) > 2:
            back = np.linalg.norm(at[0] - at[-1], axis=1)
            back[aside] = 0
            usual = np.percentile(far, 95, axis=0) + .15
            for bone in np.flatnonzero((back > usual * 1.8) & (back > .5)):
                said.append(f'{NAMES[bone]} does not come round: {back[bone]:.1f}')
        found += len(said)
        for line in said:
            print(f'{name:18s} {line}')
    print(f'{found} things to look at')


if __name__ == '__main__':
    main(sys.argv[1:])
