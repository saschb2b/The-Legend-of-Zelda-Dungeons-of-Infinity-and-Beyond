"""A figure from all sides on one sheet, before anybody else sees it (.claude/skills/characters): python views.py OUT.png HERO POSE [WIDE]
Above: the game's camera at the true size of a 1280x960 picture, towards us, to its left, away, to its right: in colour, then in black, grey at the end of both rows. Middle: the same camera three times as large.
Below: level, front, three quarters, side and back. Printed: what can be measured."""
import multiprocessing
import sys
import time

import cv2
import numpy as np

from cut import Openness
from made import made
from show import picture

BACK = np.array((0.52, 0.50, 0.48))
ROUND = ('above', 'aboveE', 'aboveN', 'aboveW')


def on(p, back=BACK):
    return p[..., :3] + back * (1 - p[..., 3:])


def grey(p):
    value = (p[..., :3] @ (0.299, 0.587, 0.114))[..., None]
    return np.concatenate([value.repeat(3, axis=2), p[..., 3:]], axis=2)


def black(p):
    return np.concatenate([p[..., :3] * 0, p[..., 3:]], axis=2)


def row(cells, wide, gap=8):
    """Side by side, standing on one line."""
    high = max(c.shape[0] for c in cells)
    line = np.tile(BACK, (high + gap, wide, 1))
    free = (wide - sum(c.shape[1] for c in cells)) / (len(cells) + 1)
    x = free
    for c in cells:
        a = max(int(x), 0)
        part = c[:, :wide - a]
        line[high - c.shape[0]:high, a:a + part.shape[1]] = part
        x += c.shape[1] + free
    return line


def measured(cut):
    corners, triangles, _, _, parts, _ = cut.arrays()
    low, high = corners.min(axis=0), corners.max(axis=0)
    of = {name: corners[triangles[parts == i]].reshape(-1, 3) for name, i in cut.parts.items() if (parts == i).any()}
    print(f'{len(triangles)} triangles; {high[2] - low[2]:.1f} high, {high[0] - low[0]:.1f} wide, {high[1] - low[1]:.1f} deep; lowest point {low[2]:.2f} (0 is the floor)')
    feet = {n: q[:, 2].min() for n, q in of.items() if n.startswith(('sole', 'boot', 'foot'))}
    print('feet over the floor: ' + ', '.join(f'{n} {z:.2f}' for n, z in sorted(feet.items())))
    if 'head' in of and getattr(cut, 'face', None):
        at, ways, size = cut.face
        crown = (at + ways @ (0, 0, 1) * size)[2]
        print(f'heads high (without a hat): {(crown - low[2]) / size:.2f}; the face looks up {np.degrees(np.arcsin((ways @ (0, -1, 0))[2])):.0f} degrees')


def seen(job):
    view, fine = job
    return picture(FIGURE, OPENNESS, view, 'colour', fine, True)


if __name__ == '__main__':
    out, hero, pose, *more = sys.argv[1:]
    wide, started = int(more[0]) if more else 900, time.time()
    FIGURE = made(hero, pose)
    measured(FIGURE)
    OPENNESS = Openness(FIGURE)
    OPENNESS.light()
    small, large, level = [(view, 5) for view in ROUND], [(view, 15) for view in ('above', 'aboveN')], [(view, 8.5) for view in ('front', 'fore', 'side', 'behind')]
    with multiprocessing.get_context('fork').Pool(5) as pool:  # the large ones first
        found = dict(zip(large + level + small, pool.map(seen, large + level + small, chunksize=1)))
    small, large, level = ([found[job] for job in jobs] for jobs in (small, large, level))
    rows = [row([on(p) for p in small] + [on(grey(p)) for p in small[:2]], wide), row([on(black(p)) for p in small] + [on(grey(p)) for p in small[2:]], wide),
            row([on(p) for p in large], wide), row([on(p) for p in level], wide)]
    sheet = np.vstack(rows)
    cv2.imwrite(out, np.round(np.clip(sheet, 0, 1)[..., ::-1] * 255).astype(np.uint8))
    print(f'{sheet.shape[1]}x{sheet.shape[0]}, {time.time() - started:.0f} s')
