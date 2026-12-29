"""One face with several feelings, near, one row for each view: python face_show.py OUT.png HERO FEELINGS VIEWS FINE [bare: without hair and hat] [light: the model that the game draws]
FEELINGS: names from `faces.FEELINGS`, separated by commas; `was` is the face as it was committed last (`git show HEAD:faces.py`). In the light model also RIGHT+LEFT+MOUTH, as the game puts
them together: shut+firm+tongue."""
import importlib
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

import cv2
import numpy as np

import body
import faces
from cut import Cut, Openness, Seen
from light_show import Light
from show import VIEWS, save, smaller, tones


def one(job):
    """The pictures of one feeling, cut to the face."""
    name, feeling, views, fine, bare = job
    hero = importlib.import_module(name)
    if feeling == 'was':
        old = {}
        exec(subprocess.run(['git', 'show', 'HEAD:./faces.py'], capture_output=True, text=True, check=True).stdout, old)
        faces.FACES[name], faces.FEELINGS['was'] = old['FACES'][name], {}
    p, cut = dict(hero.POSES['neutral'], feel=feeling), Cut(hero.MATTERS)
    w = body.Person(p, hero.BUILD)
    body.ONLY = ('head', 'marks') if bare else ()
    hero.head_and_hat(cut, w, p, 'neutral')
    body.settle(cut)
    if bare:
        names = {i: n for n, i in cut.parts.items()}
        keep = [i for i, of in enumerate(cut.of) if names[of[2]].startswith(body.ONLY)]
        cut.triangles, cut.of, cut.bends = [cut.triangles[i] for i in keep], [cut.of[i] for i in keep], {k: cut.bends[i] for k, i in enumerate(keep) if i in cut.bends}
        cut.sculpted = [part for part in cut.sculpted if names[part[3]].startswith(body.ONLY)]
    openness, out = Openness(cut), []
    at, ways, size = cut.face
    for view in views:
        turned, down = VIEWS[view]
        seen = Seen(cut, turned, down, fine, 2, 1.206 if down in (37, 56) else 1.0)
        near = ((seen.place - at) @ ways / size)
        face = seen.there & (np.abs(near[..., 0]) < .43) & (near[..., 1] < .1) & (near[..., 2] > -.03) & (near[..., 2] < .80)
        rows, columns = np.flatnonzero(face.any(axis=1)) // 2, np.flatnonzero(face.any(axis=0)) // 2
        out.append(smaller(tones(seen, openness), 2)[rows[0]:rows[-1] + 1, columns[0]:columns[-1] + 1])
    return out


def light_one(job):
    """The same of the light model: which of its eyes and which of its mouths belong to that feeling."""
    name, feeling, views, fine, _ = job
    kind = lambda kinds, otherwise: next((k for k, of in kinds.items() if of == feeling), otherwise)
    right, left, mouth = feeling.split('+') if '+' in feeling else (kind(faces.EYES, 'open'), kind(faces.EYES, 'open'), kind(faces.MOUTHS, 'smile'))
    light, out = Light(name).wear(eyes=f'{right}+{left}', mouth=mouth), []
    head = light.places[np.unique(light.triangles[light.group == light.names.index('face')])]
    low, high = head.min(axis=0), head.max(axis=0)
    at = np.array([[x, y, z] for x in (low[0], high[0]) for y in (low[1], high[1]) for z in (low[2], high[2])])
    for view in views:
        turned, down = np.radians(VIEWS[view])
        right, eye = np.array((np.cos(turned), np.sin(turned), 0)), np.array((np.sin(turned) * np.cos(down), -np.cos(turned) * np.cos(down), np.sin(down)))
        u, v = at @ right, -(at @ np.cross(eye, right)) * (1.206 if VIEWS[view][1] in (37, 56) else 1)
        out.append(light.seen(view, fine, frame=(u.min(), v.min(), u.max(), v.max())))
    return out


def sheet(name, feelings, views, fine, more, back=(.52, .50, .48), gap=10):
    with ProcessPoolExecutor(min(6, len(feelings))) as pool:
        made = list(pool.map(light_one if 'light' in more else one, [(name, feeling, views, fine, 'bare' in more) for feeling in feelings]))
    rows = []
    for k in range(len(views)):
        high, cells = max(m[k].shape[0] for m in made), []
        for column, m in enumerate(made):
            p, wide = m[k], max(one_.shape[1] for one_ in made[column]) + gap
            cell = np.full((high + gap, wide, 3), back)
            y, x = (high - p.shape[0]) // 2 + gap // 2, (wide - p.shape[1]) // 2
            part = cell[y:y + p.shape[0], x:x + p.shape[1]]
            part[:] = part * (1 - p[..., 3:]) + p[..., :3]
            cells.append(cell)
        rows.append(np.hstack(cells))
    out = np.vstack(rows)
    words, x = np.full((22, out.shape[1], 3), 40, np.uint8), 0
    for column, m in enumerate(made):
        cv2.putText(words, feelings[column], (x + 6, 16), cv2.FONT_HERSHEY_SIMPLEX, .48, (235, 235, 235), 1, cv2.LINE_AA)
        x += max(one_.shape[1] for one_ in m) + gap
    return np.vstack([words / 255, out])


if __name__ == '__main__':
    out, name, feelings, views, fine, *more = sys.argv[1:]
    save(out, sheet(name, feelings.split(','), views.split(','), float(fine), more))
