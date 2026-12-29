"""The head of a hero alone with its hair (and hat): python head_show.py OUT.png HERO POSE VIEWS FINE [bare: without hair and hat]"""
import importlib
import sys

import body
from cut import Cut, Openness
from show import beside, picture, save

out, name, pose, views, fine, *more = sys.argv[1:]
hero = importlib.import_module(name)
p, cut = hero.POSES[pose], Cut(hero.MATTERS)
w = body.Person(p, hero.BUILD)
body.ONLY = ('head', 'marks') if 'bare' in more else ()
hero.head_and_hat(cut, w, p, pose)
body.settle(cut)
if body.ONLY:
    names = {i: n for n, i in cut.parts.items()}
    keep = [i for i, of in enumerate(cut.of) if names[of[2]].startswith(body.ONLY)]
    cut.triangles, cut.of, cut.bends = [cut.triangles[i] for i in keep], [cut.of[i] for i in keep], {k: cut.bends[i] for k, i in enumerate(keep) if i in cut.bends}
    cut.sculpted = [one for one in cut.sculpted if names[one[3]].startswith(body.ONLY)]
openness = Openness(cut)
save(out, beside([picture(cut, openness, view, 'colour', float(fine), True) for view in views.split(',')], wide=2400))
