"""From the master to the model that the game draws: python light.py HERO [SIDE] [near|far]

The master has nearly a million triangles, the game wants a few thousand. So the parts are put together to groups (HERO_light.py says which), each gets one closed skin with few triangles, and all that is
finer than these (seams, laces, buttons, the wick around the hat) becomes a picture on them: its colours with the shade that parts throw on each other, and which way every place looks.
Small pictures get a second skin with a quarter of the triangles, on the same picture.
Writes build/hero/light/HERO.npz, HERO-small.npz, HERO-colour.png and HERO-shape.png."""
import importlib
import json
import multiprocessing
import pathlib
import subprocess
import sys
import time

import cv2
import numpy as np

from cut import Openness
from made import made
from show import EYES, flushed, shaded

HERE = pathlib.Path(__file__).parent
SKIN = ('skin', 'blush', 'lip')
OUT = HERE.parents[3] / 'build/hero/light'


class Source:
    """A figure, or a thing of its own, as arrays."""

    def __init__(self, cut, floor=True):
        self.cut = cut
        self.corners, self.triangles, self.planes, self.matters, self.parts, self.normals = cut.arrays()
        self.of, self.rows = cut.bent()
        self.names = {i: name for name, i in cut.parts.items()}
        self.openness = Openness(cut, floor)

    def chosen(self, group, parts):
        """Which triangles belong to it. A name with a star stands for all that begin so."""
        wanted = [i for i, name in self.names.items() if any(name == p or p.endswith('*') and name.startswith(p[:-1]) for p in parts)]
        good = np.isin(self.parts, wanted)
        matter = np.array(self.cut.names)[self.matters]
        if group.get('matters'):
            good &= np.isin(matter, group['matters'])
        if group.get('without'):
            good &= ~np.isin(matter, group['without'])
        if group.get('where'):
            good &= group['where'](self.corners[self.triangles].mean(axis=1))
        return np.flatnonzero(good)

    def mesh(self, chosen):
        corners, which = np.unique(self.triangles[chosen], return_inverse=True)
        return self.corners[corners], which.reshape(-1, 3)


def shares(p, a, b, c):
    """Where in a triangle a place lies."""
    u, v, w = b - a, c - a, p - a
    uu, uv, vv, wu, wv = ((x * y).sum(axis=1) for x, y in ((u, u), (u, v), (v, v), (w, u), (w, v)))
    whole = np.maximum(uu * vv - uv * uv, 1e-12)
    s, r = np.clip((wu * vv - wv * uv) / whole, 0, 1), np.clip((wv * uu - wu * uv) / whole, 0, 1)
    k = np.maximum(s + r, 1)
    return (s / k)[:, None], (r / k)[:, None]


def spread(picture, there):
    """The colours of the islands run on around them, so that nothing of the ground between them is seen from far away."""
    _, near = cv2.distanceTransformWithLabels((~there).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    of = np.zeros(near.max() + 1, np.int64)
    of[near[there]] = np.flatnonzero(there)
    return picture.reshape(-1, picture.shape[-1])[of[near]]


WORK = {}


def blender(script, *more):
    said = subprocess.run(['/snap/bin/blender', '-b', '--factory-startup', '-P', str(HERE / script), '--', *map(str, more)], capture_output=True, text=True)
    print('\n'.join(line for line in (said.stdout + said.stderr[-3000:]).splitlines() if '->' in line or 'went below' in line or 'picture used' in line or 'Error' in line or 'error' in line or 'line ' in line))


def looked_at(i):
    """What the picture shows of one group: which of its places were asked how open they are, how light they are at least, their colours, the way of the surface, and which cloth it is that gets
    another colour with what he has on (`DYES`)."""
    seen, of, found, where, which, outward, fine = (WORK[k] for k in ('seen', 'of', 'found', 'where', 'which', 'outward', 'fine'))
    source, all_of_it = seen[i]
    at = np.flatnonzero(of.ravel() == i)
    if not len(at):
        return at, np.zeros(0, bool), np.zeros(0), np.zeros((0, 4)), np.zeros((0, 4)), np.zeros(0, int)
    t = all_of_it[found.ravel()[at]]
    places = where.reshape(-1, 3)[at].astype(float)
    a, b, c = (source.corners[source.triangles[t, k]] for k in range(3))
    s, r = shares(places, a, b, c)
    normals = source.normals[source.planes[t]].astype(float).copy()
    bent = source.of[t] >= 0
    rows = source.rows[source.of[t][bent]]
    normals[bent] = rows[:, 0] * (1 - s - r)[bent] + rows[:, 1] * s[bent] + rows[:, 2] * r[bent]
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)
    normals *= np.where((normals * outward[which.ravel()[at]]).sum(axis=1) < 0, -1, 1)[:, None]
    names = source.cut.names
    matter = np.array([tuple(source.cut.matters[n]) + (0,) * (5 - len(source.cut.matters[n])) for n in names], float)[source.matters[t]]
    few = np.flatnonzero((at // fine % 4 == 1) & (at % fine % 4 == 1))  # how open it is there changes slowly
    open_there = np.full(len(at), -1.0)
    open_there[few] = source.openness.of(places[few], normals[few], 28)
    name = np.array(names)[source.matters[t]]
    eye = np.isin(name, EYES)
    veil = getattr(source.cut, 'veil', None)
    if veil:
        under = np.isin(source.parts[t], [source.cut.parts[n] for n in veil[0] if n in source.cut.parts])
        open_there = np.where(under, np.where(eye | ((places - veil[1]) @ veil[2] < 0), .95, .36), open_there)
    open_there = shaded(source.cut, source.parts[t], places, open_there, normals)
    colour = flushed(source.cut, source.parts[t], source.matters[t], places, matter[:, :3] / 255, normals)
    return (at, open_there >= 0, np.where(np.isin(name, SKIN), .27, 0), np.column_stack([colour, open_there]),
            np.column_stack([normals * .5 + .5, np.where(matter[:, 4] > 0, 1.0, matter[:, 3] * .8)]), sum((np.isin(name, d['of']) * k for k, d in enumerate(WORK['dyes'], 1)), np.zeros(len(at), int)))


def main(hero, side=1024, again=False):
    """again: only the colours are new, the form is what Blender made of it the last time."""
    started, fine = time.time(), side * 2
    settings = importlib.import_module(f'{hero}_light')
    sources = {'figure': Source(made(hero, 'neutral')), **{name: Source(cut, False) for name, cut in settings.things().items()}}
    job, groups, seen = {}, [], []
    for i, group in enumerate(settings.GROUPS):
        source = sources[group.get('of', 'figure')]
        shape = source.chosen(group, group['parts'])
        all_of_it = source.chosen({k: v for k, v in group.items() if k not in ('matters', 'without')} if group.get('bake_all') else group, group['parts'] + group.get('bake', []))
        job[f'{i}_places'], job[f'{i}_triangles'] = group['form']() if 'form' in group else source.mesh(shape)
        job[f'{i}_all_places'], job[f'{i}_all_triangles'] = source.mesh(all_of_it)
        job[f'{i}_all_flat'] = source.of[all_of_it] < 0
        seen.append((source, all_of_it))
        groups.append({k: v for k, v in group.items() if k not in ('where', 'parts', 'bake', 'matters', 'without', 'form')})
    print(f'master read: {time.time() - started:.0f} s')
    OUT.mkdir(parents=True, exist_ok=True)
    np.savez(OUT / 'job.npz', groups=json.dumps(groups), **job)
    if not again:
        blender('light_blender.py', OUT / 'job.npz', OUT / 'found.npz', fine)
    print(f'Blender is done: {time.time() - started:.0f} s')
    light = np.load(OUT / 'found.npz')
    found, where, on = light['found'], light['where'], light['on']
    # Which group a pixel belongs to is found again by its triangle: draw them once more
    from cut import drawn
    p = on.reshape(-1, 2) * fine
    _, which, _, _ = drawn(p[:, 0], p[:, 1], np.zeros(len(p)), np.arange(len(p)).reshape(-1, 3), fine, fine)
    there = (which >= 0) & (found >= 0)
    of = np.where(there, light['group'][np.maximum(which, 0)], -1)
    colour, shape = np.zeros((fine, fine, 4), np.float32), np.zeros((fine, fine, 4), np.float32)
    known = np.zeros((fine, fine), bool)
    least = np.zeros(there.shape)  # bare skin moves: a place that lies in the dark in the neutral pose does not stay there
    corner = light['places'][light['triangles']].astype(float)
    outward = np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0])
    dyed = np.zeros(there.shape, np.uint8)
    WORK.update(dyes=getattr(settings, 'DYES', []), seen=seen, of=of, found=found, where=where, which=which, outward=outward, fine=fine)
    order = np.argsort(-np.bincount(of[of >= 0], minlength=len(seen)))  # each group by itself, the largest first
    with multiprocessing.get_context('fork').Pool(4) as pool:
        for at, *told in pool.imap_unordered(looked_at, [int(i) for i in order]):
            for to, part in zip((known, least, colour, shape, dyed), told):
                to.reshape(-1, *to.shape[2:])[at] = part
    # From the places that were asked to all others of the same island
    soft = cv2.GaussianBlur(np.where(known, colour[..., 3], 0).astype(np.float32), (0, 0), 2.6) / np.maximum(cv2.GaussianBlur(known.astype(np.float32), (0, 0), 2.6), 1e-4)
    near = cv2.GaussianBlur(known.astype(np.float32), (0, 0), 2.6) > 2e-4
    colour[..., 3] = np.where(there, np.where(near, soft, .8), 0)
    colour[..., 3] = np.maximum(colour[..., 3], least)
    colour, shape, dyed = spread(colour, there), spread(shape, there), spread(dyed[..., None], there)[..., 0]
    half = lambda q: q.reshape(side, 2, side, 2, -1).mean(axis=(1, 3))
    colour, shape = half(colour), half(shape)
    n = shape[..., :3] * 2 - 1
    shape[..., :3] = n / np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6) * .5 + .5
    whole = lambda q: np.round(np.clip(q[..., [2, 1, 0, 3]], 0, 1) * 255).astype(np.uint8)
    picture = whole(colour)
    picture[..., 3] = picture[..., 3] & 252 | dyed.reshape(side, 2, side, 2).max(axis=(1, 3))  # which cloth, in the two bits of the openness that nobody sees
    cv2.imwrite(str(OUT / f'{hero}-colour.png'), picture)
    cv2.imwrite(str(OUT / f'{hero}-shape.png'), whole(shape))
    count = np.bincount(light['group'], minlength=len(groups))
    np.savez(OUT / f'{hero}.npz', places=light['places'], triangles=light['triangles'], on=on, group=light['group'], names=[g['name'] for g in groups],
             fewer=[g.get('small', round(1.5 * n ** .7)) for g, n in zip(groups, count)])  # what has few of them keeps more of these
    blender('fewer_blender.py', OUT / f'{hero}.npz', OUT / f'{hero}-small.npz')
    for g, n in zip(groups, count):
        print(f"{g['name']}: {n}", end='; ')
    print(f"\n{len(light['triangles'])} triangles in all, {time.time() - started:.0f} s")


if __name__ == '__main__':
    main(sys.argv[1], *(int(v) for v in sys.argv[2:3] if v != 'again'), again='again' in sys.argv)
