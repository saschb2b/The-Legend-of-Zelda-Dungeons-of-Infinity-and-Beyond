"""Poses of the master, with the skeleton and the light model: python pose_show.py OUT.png HERO POSE,POSE… VIEW,VIEW… FINE. Next to the pictures of views.py one sees whether every corner hangs on the right bones."""
import sys

import numpy as np

from bones import bent, weights
from light_show import Light, on, save
from moves import worn
from bones import Skeleton
from views import row

out, hero, poses, views, fine = sys.argv[1:6]
light, skeleton = Light(hero), Skeleton(hero)
much = weights(skeleton, light)
light.wear()
cells = []
for pose in poses.split(','):
    places, turns = bent(light, much, skeleton, worn(skeleton.hero, skeleton.hero.POSES[pose]))
    cells.append([on(light.seen(v, float(fine), places, turns)) for v in views.split(',')])
wide = max(900, *(sum(q.shape[1] for q in c) + 20 for c in cells))
save(out, np.vstack([row(c, wide) for c in cells]))
