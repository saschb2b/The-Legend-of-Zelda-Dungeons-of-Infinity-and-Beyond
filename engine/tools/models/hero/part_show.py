"""Some parts of a hero alone, quick, for rounds on them: python part_show.py OUT.png HERO POSE part,part VIEWS FINE [at which place x,y,z, how wide]"""
import importlib
import sys

import body
from cut import Openness
from show import beside, picture, save

out, hero, pose, parts, views, fine = sys.argv[1:7]
body.ONLY = tuple(parts.split(','))
cut = importlib.import_module(hero).build(pose)
names = {i: name for name, i in cut.parts.items()}
keep = [i for i, of in enumerate(cut.of) if names[of[2]].startswith(body.ONLY)]
cut.triangles, cut.of, cut.bends = [cut.triangles[i] for i in keep], [cut.of[i] for i in keep], {k: cut.bends[i] for k, i in enumerate(keep) if i in cut.bends}
cut.sculpted = [one for one in cut.sculpted if names[one[3]].startswith(body.ONLY)]
openness = Openness(cut)
save(out, beside([picture(cut, openness, view, 'colour', float(fine), True) for view in views.split(',')], wide=2400))
