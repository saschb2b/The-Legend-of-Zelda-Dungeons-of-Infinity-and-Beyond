"""The model that the game draws, drawn here in the same way: python light_show.py OUT.png HERO [VIEW,VIEW… FINE]… 
One can look at it, and at every moment of its movements, without the game (play.py)."""
import importlib
import math
import pathlib
import sys

import cv2
import numpy as np

from cut import drawn
from show import KEY, VIEWS, inks, smaller
from ways import vec

OUT = pathlib.Path(__file__).parents[4] / 'build/hero/light'
BACK = np.array((0.52, 0.50, 0.48))


def looked_up(picture, u, v):
    """Between four pixels, as a graphics chip does it."""
    high, wide = picture.shape[:2]
    x, y = np.clip(u * wide - .5, 0, wide - 1.001), np.clip(v * high - .5, 0, high - 1.001)
    i, j = x.astype(int), y.astype(int)
    s, r = (x - i)[:, None], (y - j)[:, None]
    return (picture[j, i] * (1 - s) + picture[j, i + 1] * s) * (1 - r) + (picture[j + 1, i] * (1 - s) + picture[j + 1, i + 1] * s) * r


class Light:
    def __init__(self, hero, small=False):
        data = np.load(OUT / f"{hero}{'-small' * small}.npz")
        self.places, self.triangles, self.on, self.group = data['places'].astype(float), data['triangles'], data['on'], data['group']
        self.names = [str(n) for n in data['names']]
        read = lambda name: cv2.imread(str(OUT / name), cv2.IMREAD_UNCHANGED)[..., [2, 1, 0, 3]].astype(np.float32) / 255
        self.colour, self.shape = [self.smaller_ones(read(f'{hero}-{name}.png')) for name in ('colour', 'shape')]

    def wear(self, knife=1, shield=0, more=(), eyes='open', mouth='smile'):
        """Only one of each kind is seen, 0: none. Ask for the weights before. `eyes`: one name for both or 'RIGHT+LEFT'."""
        right, left = eyes.split('+') if '+' in eyes else (eyes, eyes)
        hidden = [i for i, n in enumerate(self.names) if n.startswith(('knife', 'shield')) and n not in (f'knife{knife}', f'shield{shield}') or n in ('bow', 'string', 'flame') and n not in more]
        hidden += [i for i, n in enumerate(self.names) if n.startswith(('right eye ', 'left eye ', 'mouth ')) and n not in (f'right eye {right}', f'left eye {left}', f'mouth {mouth}')]
        keep = ~np.isin(self.group, hidden)
        self.triangles, self.on, self.group = self.triangles[keep], self.on[keep], self.group[keep]
        return self

    def dye(self, hero, *levels):
        """The colours of what he has got, as the engine makes them (HeroFigure::dye): first his coat, then his glove, then the colour of his place."""
        settings, inks = importlib.import_module(f'{hero}_light').DYES, importlib.import_module(hero).MATTERS
        picture = cv2.imread(str(OUT / f'{hero}-colour.png'), cv2.IMREAD_UNCHANGED)[..., [2, 1, 0, 3]].astype(np.float32)
        kind = picture[..., 3].astype(int) & 3
        for k, (level, d) in enumerate(zip(levels, settings), 1):
            if level > 0:
                much = (picture[kind == k, :3] @ (.30, .59, .11) / (np.array(inks[d['base']][:3]) @ (.30, .59, .11))) ** .85
                picture[kind == k, :3] = np.minimum(np.array(d['to'][level - 1]) * much[:, None], 255)
        self.colour = self.smaller_ones(picture / 255)
        return self

    @staticmethod
    def smaller_ones(picture):
        out = [picture]
        while out[-1].shape[0] > 64:
            out.append(smaller(out[-1], 2))
        return out

    def seen(self, view, fine, places=None, turns=None, hidden=(), over=2, lines=True, frame=None):
        """Premultiplied, 0 to 1. `turns`: how every corner is turned, 3 by 3. `frame`: left, top, right, bottom in units of the game, or as large as it is."""
        turned, down = VIEWS[view] if isinstance(view, str) else view
        rows = 1.206 if down in (37, 56) else 1.0
        places = self.places if places is None else places
        a, e = math.radians(turned), math.radians(down)
        right, eye = vec(math.cos(a), math.sin(a), 0), vec(math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e))
        up = np.cross(eye, right)
        sharp = fine * over
        u, v, near = places @ right * sharp, -(places @ up) * rows * sharp, places @ eye
        shown = ~np.isin(self.group, [self.names.index(n) for n in hidden if n in self.names])
        triangles = self.triangles[shown]
        used = np.unique(triangles)
        if frame:
            left, top, wide, high = frame[0] * sharp, frame[1] * sharp, int((frame[2] - frame[0]) * fine) * over, int((frame[3] - frame[1]) * fine) * over
        else:
            left, top = math.floor((u[used].min() - .8 * sharp) / over) * over, math.floor((v[used].min() - .8 * sharp) / over) * over
            wide, high = math.ceil((u[used].max() + .8 * sharp - left) / over) * over, math.ceil((v[used].max() + .8 * sharp - top) / over) * over
        depth, which, first, second = drawn(u - left, v - top, near, triangles, wide, high)
        there = which >= 0
        at = np.flatnonzero(there)
        t, s, r = np.flatnonzero(shown)[which.ravel()[at]], first.ravel()[at][:, None], second.ravel()[at][:, None]
        on = self.on[t]
        on = on[:, 0] * (1 - s - r) + on[:, 1] * s + on[:, 2] * r
        level = int(np.clip(round(math.log2(max(self.colour[0].shape[0] / 47 / sharp, 1))), 0, len(self.colour) - 1))
        colour, shape = looked_up(self.colour[level], on[:, 0], on[:, 1]), looked_up(self.shape[level], on[:, 0], on[:, 1])
        normal = shape[:, :3] * 2 - 1
        if turns is not None:
            c = self.triangles[t]
            normal = sum(np.einsum('nij,nj->ni', turns[c[:, k]], normal) * w for k, w in enumerate((1 - s - r, s, r)))
        normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-6)
        normal *= np.where(normal @ eye < -.15, -1, 1)[:, None]
        metal, glows = shape[:, 3] * (shape[:, 3] < .9), shape[:, 3] > .92
        lit, is_open = np.maximum(normal @ KEY, 0), colour[:, 3]
        level_ = lit * .75 + is_open * .45
        step = np.where(level_ < .42, 2, np.where((lit < np.where(metal > .1, .80, .95)) | (is_open < .55), 3, 4))
        step = np.where((is_open < .40) & (step > 2), step - 1, step)
        step = np.where(is_open < .20, 0, np.where((is_open < .40) & (step == 2), 1, step))
        much = np.array([.24, .45, .56, 1.0, 1.16])[step]
        shade = np.where(much[:, None] < 1, np.array([.94, .95, 1.06]), 1.0)
        out = np.zeros((high, wide, 4))
        out.reshape(-1, 4)[at] = np.column_stack([np.where(glows[:, None], colour[:, :3], colour[:, :3] * much[:, None] * shade), np.ones(len(at))])
        if lines:
            thin, thick = inks(fine)
            deep = np.where(there, depth, -1e3).astype(np.float32)
            def behind(width):
                size = max(int(round(width * sharp)), 1)
                return cv2.dilate(deep, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * size + 1, 2 * size + 1))) - deep > .7
            out[behind(thin) & there, :3] *= .16
            out[behind(thick) & ~there] = (.07, .055, .07, 1)
        self.corner = left / sharp, top / sharp
        return smaller(np.clip(out, 0, 1), over)


def on(p, back=BACK):
    return p[..., :3] + back * (1 - p[..., 3:])


def save(path, rgb):
    cv2.imwrite(str(path), np.round(np.clip(rgb[..., ::-1], 0, 1) * 255).astype(np.uint8))


if __name__ == '__main__':
    from views import row
    out, hero, *more = sys.argv[1:]
    light = Light(hero).wear(shield=0)
    print(len(light.triangles), 'triangles')
    rows = [row([on(light.seen(v, float(fine), hidden=('knife',))) for v in views.split(',')], 900) for views, fine in zip(more[::2], more[1::2])]
    save(out, np.vstack(rows))
