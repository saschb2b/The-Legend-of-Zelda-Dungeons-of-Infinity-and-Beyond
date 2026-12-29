"""How a hat lies round the bald skull below it: python hat_fit.py HERO [POSE]
In front, at both ears and behind: how high its rim is (0 the chin, 1 the top of the skull), and how much room there is, in parts of the skull's own radius. Hair pressed flat needs .05 to .15.
More than .2 looks like air: one wants to pat the hat down."""
import importlib
import sys

import numpy as np

from body import Person
from faces import FACES
from head import Head
from ways import vec

name, pose = sys.argv[1], (sys.argv[2:] or ['neutral'])[0]
hero = importlib.import_module(name)
w = Person(hero.POSES[pose], hero.BUILD)
face, size = Head(**dict(FACES[name], neck_form=w.neck_in_head())).face, w.b['head']
at, ways = hero.hat_at(w)
at, ways = (at - w.head_at) @ w.head_ways / size, w.head_ways.T @ ways
rise = np.linspace(.4, 1.2, 401)
middle = np.linspace(-.5, .7, 60)
top = max(z for z in rise if (face(np.column_stack([np.zeros(60), middle, np.full(60, z)])) < 0).any())
for side, angle in (('front', 0), ('her left', 90), ('behind', 180), ('her right', -90)):
    a = np.radians(angle)
    out = ways @ vec(np.sin(a), -np.cos(a), 0)
    far = np.linspace(0, 1.2, 1200)
    skull = far[face(at + far[:, None] * out) < 0].max()
    rim = (hero.drum(0) - .15) / 7.7 * (hero.OVAL if angle in (0, 180) else 1)
    print(f'{side:10} rim at {(at + out * rim)[2] / top:.2f} of the head, room {rim / skull - 1:.2f}')
print(f'the skull goes {(vec(0, .078, top) - at) @ ways[:, 2] * 7.7:.2f} above the rim, the crown {hero.HIGH:.2f}')
