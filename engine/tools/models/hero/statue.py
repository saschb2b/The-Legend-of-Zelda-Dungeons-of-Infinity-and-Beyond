"""A hero as a statue for clay.py, with only what covers her: python statue.py OUT.npz HERO POSE [upper] [bald]"""
import importlib
import sys

import numpy as np

import head
import looks
from faces import FACES
from body import Person, piece
from sculpt import both, side, thicker, within, without, worked
from ways import vec

out, who, pose, *more = sys.argv[1:]
hero = importlib.import_module(who)
p = Person(hero.POSES[pose], hero.BUILD)
size, spine = p.b['head'], np.array(p.places)
face = head.Head(**dict(FACES[who], neck_form=p.neck_in_head()))
trunk, upper = p.trunk(), 'upper' in more
arms = [p.arm(s) for s in (1, -1)]
body = both(0.32, both(0.35, p.bare(), *[a[0] for a in arms]), *[a[1] for a in arms])
hip = p.wear(vec(0, 0, 13.4)), p.ways(14.0) @ vec(0, 0, 1)
ends = [a[k] for a in p.arms.values() for k in ('shoulder', 'elbow', 'wrist', 'at')]
low, high = np.vstack([spine, ends]).min(axis=0) - 2.4, np.vstack([spine, ends]).max(axis=0) + 2.4
neck_end = p.on_head(0, .1, -.02), p.head_ways @ vec(0, 0, 1)
skin_ = within(.02, body, side(neck_end[0], neck_end[1]))
top = without(.07, within(.07, thicker(trunk, .13), side(p.wear(vec(0, 0, 15.5)), -p.ways(15.6)[:, 2]), side(p.wear(vec(0, -.7, 19.35)), p.ways(19.5) @ vec(0, -.28, 1))), *[thicker(a[0], .10) for a in arms])
legs = both(0.35, both(0.10, p.leg(1), p.leg(-1)), trunk)
belt = p.wear(vec(0, 0, 15.7)), p.ways(15.7) @ vec(0, 0, 1)
trousers = within(.08, thicker(legs, .10), side(*belt))
if upper:
    trousers = within(.05, trousers, side(hip[0], -hip[1]))
    low[2] = hip[0][2] - 1


def the_head():
    return [(p.head_at + (a * size) @ p.head_ways.T, b, c @ p.head_ways.T, d) for a, b, c, d in face.pieces(.011, low=-.03)]


def on_her(job):
    return lambda: [(p.head_at + (a * size) @ p.head_ways.T, b, c @ p.head_ways.T, d) for a, b, c, d in job()]


jobs = [the_head, lambda: [piece(skin_, [low, high], 0, .10, 'skin')], lambda: [piece(top, spine, 2.6, .10, 'cloth')]]
joints = [l[k] for l in p.legs.values() for k in ('hip', 'knee', 'ankle')]
jobs.append(lambda: [piece(trousers, np.vstack([[p.legs[1]['hip'], p.legs[-1]['hip']] if upper else joints, [belt[0]]]), 2.6, .12, 'cloth')])
if 'bald' not in more:
    jobs += [on_her(job) for job in looks.HAIR[who]()]
if not upper:
    for s in (1, -1):
        boot, sole, _ = p.boot(s)
        l = p.legs[s]
        around = [l['ankle'], l['knee'], l['foot'], l['foot'] + l['way'] * p.b['foot'][0] * .75]
        jobs += [lambda boot=boot, around=around: [piece(boot, around, 1.9, .13, 'boot')], lambda sole=sole, around=around: [piece(sole, around[2:], 1.9, .13, 'line')]]
pieces = [piece_ for some in worked(jobs) for piece_ in some]
head.kept(pieces, out)
print(sum(len(q[1]) for q in pieces), 'triangles')
