"""My own look at a figure without the game: python show.py OUT.png HERO POSE VIEW,VIEW… [clay|tones|colour|black] [FINE] [lines]
VIEW: above, aboveN, aboveE, aboveW, front, behind, side, fore, face."""
import copy
import importlib
import sys
import time

import cv2
import numpy as np

import ears
from cut import Openness, Seen
from made import made
from ways import smooth, unit

VIEWS = {'above': (0, 56), 'game': (0, 37), 'gameE': (32, 37), 'aboveN': (180, 56), 'aboveE': (90, 56), 'aboveW': (-90, 56), 'front': (0, 12), 'behind': (180, 12), 'side': (90, 8), 'sideW': (-90, 8), 'fore': (-32, 16), 'face': (-14, 8), 'left': (34, 10), 'back': (160, 24), 'below': (20, -45), 'profile': (90, 0)}
KEY = unit((-0.62, -0.50, 0.80))


def tones(seen, openness, how='colour', lines=True, key=KEY, steps=(0.56, 1.0, 1.16)):
    """Colours with light in three steps, premultiplied, 0 to 1."""
    cut, there = seen.cut, seen.there
    where = np.flatnonzero(there)
    places, normals = seen.place.reshape(-1, 3)[where], seen.normal.reshape(-1, 3)[where]
    flat = np.array([cut.matters[name][:3] for name in cut.names]) / 255
    colour = flat[seen.matter.reshape(-1)[where]] if how != 'clay' else np.full((len(where), 3), 0.72)
    if how == 'colour':
        colour = flushed(cut, seen.part.reshape(-1)[where], seen.matter.reshape(-1)[where], places, colour, normals)
    lit = np.maximum(normals @ key, 0)  # like the game: no part throws a shadow on another one, but for how open it is there
    open_there = veiled(cut, seen, where, places, openness.of(places, normals))
    level = lit * 0.75 + open_there * 0.45
    metal = np.array([len(cut.matters[name]) > 3 and cut.matters[name][3] > 0 for name in cut.names])[seen.matter.reshape(-1)[where]]
    of, _ = cut.bent()
    soft = (of[seen.which.reshape(-1)[where]] >= 0) & ~metal  # skin, hair and cloth: hardly a highlight
    step = np.where(level < 0.42, 2, np.where((lit < np.where(soft, 0.95, 0.80)) | (open_there < 0.55), 3, 4))
    step = np.where((open_there < 0.40) & (step > 2), step - 1, step)
    step = np.where(open_there < 0.20, 0, np.where((open_there < 0.40) & (step == 2), 1, step))  # black where hardly any light gets
    steps_ = clean(step, there, where, seen)
    if 'head' in cut.parts:  # a face has finer forms
        face = seen.part.reshape(-1)[where] == cut.parts['head']
        steps_ = np.where(face, clean(step, there, where, seen, 0.16), steps_)
    much = np.array([0.24, 0.45, steps[0], steps[1], steps[2]])[steps_]
    if how == 'clay':
        much = 0.35 + 0.75 * level
    glows = np.array([len(cut.matters[name]) > 4 and cut.matters[name][4] for name in cut.names])[seen.matter.reshape(-1)[where]] if how != 'clay' else np.zeros(len(where), bool)
    out = np.zeros((*there.shape, 4))
    shade = np.where(much[:, None] < 1, np.array([0.94, 0.95, 1.06]), 1.0)
    colour = np.where(glows[:, None], colour, colour * much[:, None] * shade)
    out.reshape(-1, 4)[where] = np.column_stack([colour, np.ones(len(where))])
    ridge = seen.ridges()
    out[..., :3] *= np.where(ridge > 0, 1.12, np.where(ridge < 0, 0.82, 1.0))[..., None]
    out[..., :3] *= (1 - 0.62 * furrows(seen))[..., None]
    if lines:
        thin, thick = inks(seen.fine)
        inside, outside = seen.lines(thin) & there, seen.lines(thick) & ~there
        out[inside, :3] *= ink(cut, seen)[inside]
        out[outside] = (0.07, 0.055, 0.07, 1)
    return np.clip(out, 0, 1)


def inks(fine):
    """How wide lines are, inside and around: as wide as the eye needs them far away, finer near."""
    k = float(np.interp(fine, (15, 24), (1, .66)))
    return 0.18 * k, 0.34 * k


def ink(cut, seen):
    """How dark a line inside a figure is: nearly black, but between nose, mouth and cheeks only a deeper tone of the skin, as one draws a face. `cut.face`: where the head is, how it is turned, how high."""
    much = np.full((*seen.there.shape, 3), 0.16)
    if getattr(cut, 'face', None):
        at, ways, size = cut.face
        q = (seen.place - at) @ ways / size
        much[(np.abs(q[..., 0]) < .15) & (q[..., 1] < -.20) & (q[..., 2] > .10) & (q[..., 2] < .40)] = (.56, .44, .42)
    return much


EYES = ('white', 'iris', 'iris dark', 'iris light', 'pupil', 'glint', 'spark')


def veiled(cut, seen, where, places, is_open):
    """The shade of a hat on a face in one clean form instead of what the brim happens to cover: `cut.veil` = (parts, a place, a way): what lies beyond it is in shade. Eyes stay bright."""
    if getattr(cut, 'veil', None):
        parts, at, way = cut.veil
        of = np.isin(seen.part.reshape(-1)[where], [cut.parts[n] for n in parts if n in cut.parts])
        eyes = np.isin(seen.matter.reshape(-1)[where], [cut.names.index(n) for n in EYES if n in cut.names])
        is_open = np.where(of, np.where(eyes | ((places - at) @ way < 0), 0.95, 0.36), is_open)
    return shaded(cut, seen.part.reshape(-1)[where], places, is_open, seen.normal.reshape(-1, 3)[where])


HOLLOW = (.64, .54, .52)  # what is left of the colour of the skin inside an ear. It lies in the colour: how open it is there was washed out by the lamps of the game


def eared(cut, part, places, out):
    """Where an ear may be, and what is drawn there, see `ears.drawn`: `cut.ears` = (part, place, ways and size of the head, on which sides, how large, how narrow the face is)."""
    if not getattr(cut, 'ears', None):
        return np.zeros(0, int), np.zeros(0, bool), np.zeros(0, bool)
    of, at, ways, size, *ear = cut.ears
    here = np.flatnonzero(part == cut.parts[of])
    return here, *ears.drawn((places[here] - at) @ ways / size, out[here] @ ways, *ear)


def shaded(cut, part, places, is_open, out):
    """The chin throws one clean shade on the neck: `cut.shade` = (parts, place, ways and size of the head). Worked out it was dirt, for between chin and breast it is just as open as where one tone
    changes into the next. Ears are drawn as well. `out`: the way of the surface."""
    here, is_ear, hollow = eared(cut, part, places, out)
    is_open = is_open.copy()
    is_open[here[is_ear]], is_open[here[hollow]] = .95, .60
    if not getattr(cut, 'shade', None):
        return is_open
    parts, at, ways, size = cut.shade
    x, y, z = ((places - at) @ ways / size).T
    neck = (np.hypot(x, y - .03) < .18) & (z < .15) & (z > -.135 + .06 * (x / .15) ** 2)
    calm = (np.hypot(x, y) < .42) & (z < .03)
    return np.where(np.isin(part, [cut.parts[n] for n in parts if n in cut.parts]) & (neck | calm), np.where(neck, .36, .95), is_open)


def flushed(cut, part, matter, places, colour, out):
    """Warmth under the skin: `cut.flush` = (part, matter, a place, ways, size, the spots), each spot (its middle, its size, its colour, how much), in the head's own measures. Life sits where
    the blood is near: cheeks, tip of the nose, ears."""
    if not getattr(cut, 'flush', None):
        return colour
    of, skin, at, ways, size, spots = cut.flush
    ear, _, hollow = eared(cut, part, places, out)
    here = np.flatnonzero((part == cut.parts[of]) & (matter == cut.names.index(skin)))
    q, out = (places[here] - at) @ ways / size, colour.copy()
    for middle, wide, tone, much in spots:
        far = np.linalg.norm((np.abs(q) * (1, 0, 0) + q * (0, 1, 1) - middle) / wide, axis=1)
        k = much * np.clip((1 - far) / .55, 0, 1)[:, None]
        k = k * k * (3 - 2 * k) if much == 1 else k
        out[here] = out[here] * (1 - k) + np.array(tone) / 255 * k
    out[ear[hollow]] *= HOLLOW
    return out


def furrows(seen):
    """Furrows between locks, fingers and folds. A bare neck or shoulder has none that one would draw."""
    much, names = seen.creases(), list(seen.cut.parts)
    bare = np.isin(seen.part, [seen.cut.parts[n] for n in names if n in ('chest', 'head')]) & seen.there
    return np.where(bare, 0, much)


def clean(step, there, where, seen, wide=0.30):
    """Steps of light without frayed edges."""
    size = int(round(wide * seen.fine * seen.over)) | 1
    all_of_it = np.zeros(there.shape, np.uint8)
    all_of_it.reshape(-1)[where] = step
    all_of_it[~there] = 2
    return cv2.medianBlur(all_of_it, max(size, 3)).reshape(-1)[where]


def smaller(picture, over):
    high, wide = picture.shape[0] // over, picture.shape[1] // over
    return picture[:high * over, :wide * over].reshape(high, over, wide, over, -1).mean(axis=(1, 3))


def from_here(cut, turned, down):
    """The figure as the game shows it from this side: in a profile her eyes lie deeper, and nose, lips and chin come ahead (`bones.in_face`, `slid` in engine/view/hero_figure.cpp). The master
    alone is made for the view from above, and a picture of its profile shows a face that nobody will see."""
    from bones import aside, in_face, in_locks  # it needs a figure's movements, which need this one's sources
    turned = abs((turned + 180) % 360 - 180)
    much = float(smooth(28, 58, turned) * smooth(.5, .8, np.cos(np.radians(down)))) if getattr(cut, 'hero', None) and getattr(cut, 'face', None) else 0
    if not much:
        return cut
    hero, (at, ways, size) = importlib.import_module(cut.hero), cut.face
    corners, triangles, planes, matters, parts, normals = cut.arrays()
    corners, (back, ahead, _) = corners.copy(), aside(hero)
    of = lambda *names: np.unique(triangles[np.isin(parts, [cut.parts[n] for n in names if n in cut.parts])])
    for who, in_hair in ((of('head', 'marks'), False), (of('hair'), True)):
        q = (corners[who] - at) @ ways / size
        eyes, nose = (in_locks(q), 0) if in_hair else in_face(hero, q)
        corners[who] += (eyes * back - nose * ahead)[:, None] * ways[:, 1] * size * much
    other = copy.copy(cut)
    other.arrays = lambda: (corners, triangles, planes, matters, parts, normals)
    return other


def picture(cut, openness, view, how, fine, lines, over=2):
    turned, down = VIEWS[view]
    cut = from_here(cut, turned, down)
    seen = Seen(cut, turned, down, fine, over, 1.206 if down in (37, 56) else 1.0)
    if how == 'black':
        shape = smaller(seen.there[..., None].astype(float), over)
        return np.concatenate([shape * 0, shape], axis=2).repeat([3, 1], axis=2)
    return smaller(tones(seen, openness, how, lines), over)


def beside(pictures, back=(0.52, 0.50, 0.48), gap=8, wide=900):
    """All in rows, at most so wide."""
    rows, row, x = [], [], 0
    for p in pictures:
        if row and x + p.shape[1] + gap > wide:
            rows, row, x = rows + [row], [], 0
        row, x = row + [p], x + p.shape[1] + gap
    rows.append(row)
    out = []
    for row in rows:
        high = max(p.shape[0] for p in row)
        line = np.full((high + gap, wide, 3), back)
        x = gap // 2
        for p in row:
            cell = line[high - p.shape[0] + gap // 2:high + gap // 2, x:x + p.shape[1]]
            cell[:] = cell * (1 - p[:cell.shape[0], :cell.shape[1], 3:]) + p[:cell.shape[0], :cell.shape[1], :3]
            x += p.shape[1] + gap
        out.append(line)
    return np.vstack(out)


def save(path, rgb):
    cv2.imwrite(path, (np.clip(rgb[..., ::-1], 0, 1) * 255 + 0.5).astype(np.uint8))


if __name__ == '__main__':
    out, heroes, poses, views, *more = sys.argv[1:]
    how = next((m for m in more if m in ('clay', 'tones', 'colour', 'black')), 'colour')
    fine = next((float(m) for m in more if m.replace('.', '').isdigit()), 12)
    started, all_of_them = time.time(), []
    for hero in heroes.split(','):
        for pose in poses.split(','):
            cut = made(hero, pose)
            corners = cut.arrays()[0]
            print(f'{hero} {pose}: {len(cut.arrays()[1])} triangles, from {corners.min(axis=0).round(1)} to {corners.max(axis=0).round(1)}')
            openness = Openness(cut) if how != 'black' else None
            all_of_them += [picture(cut, openness, view, how, fine, 'nolines' not in more) for view in views.split(',')]
    if any(m.startswith('box=') for m in more):  # only this part of each: left, top, right, bottom, 0 to 1
        a, b, c, d = (float(v) for v in next(m[4:] for m in more if m.startswith('box=')).split(','))
        all_of_them = [p[int(p.shape[0] * b):int(p.shape[0] * d), int(p.shape[1] * a):int(p.shape[1] * c)] for p in all_of_them]
    upper = next((float(m[6:]) for m in more if m.startswith('upper=')), 1)  # only so much of each, from above
    save(out, beside([p[:int(p.shape[0] * upper)] for p in all_of_them], wide=2400 if 'wide' in more else 900))
    print(f'{time.time() - started:.0f} s')
