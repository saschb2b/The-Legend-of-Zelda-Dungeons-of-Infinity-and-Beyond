"""Pictures out of the film of a scene, cut around the hero, in rows: python film_strip.py OUT.png SCENE FIRST STEP,STEP,… HALF [COLUMNS]   (FIRST: the step with which the film begins)"""
import pathlib
import sys

import cv2
import numpy as np

ROOT = pathlib.Path(__file__).parents[4]


def frames(scene, first, steps):
    film = cv2.VideoCapture(str(ROOT / f'build/scenes/{scene}/film.mp4'))
    rate, out, at = film.get(cv2.CAP_PROP_FPS), {}, 0
    while True:
        good, picture = film.read()
        if not good:
            break
        step = first + round(at * 60 / rate)
        if step in steps:
            out[step] = picture
        at += 1
    return [out[s] for s in steps if s in out]


def cut(pictures, half):
    """The room must not scroll. He is where most has changed, and he does not jump."""
    still = np.median(np.array(pictures[::max(len(pictures) // 15, 1)]), axis=0)
    out, last = [], None
    for picture in pictures:
        moved = cv2.GaussianBlur(np.minimum(np.abs(picture - still).max(axis=2), 90).astype(np.float32), (0, 0), 12)
        if last is not None:
            y, x = np.mgrid[:moved.shape[0], :moved.shape[1]]
            moved = moved * np.exp(-((x - last[0]) ** 2 + (y - last[1]) ** 2) / (2 * 45 ** 2))
        y, x = np.unravel_index(moved.argmax(), moved.shape)
        last = x, y
        x, y = min(max(x, half), picture.shape[1] - half), min(max(y, half), picture.shape[0] - half)
        out.append(picture[y - half:y + half, x - half:x + half])
    return out


if __name__ == '__main__':
    out, scene, first, steps, half, *more = sys.argv[1:]
    steps = [int(s) for s in steps.split(',')]
    pieces, each = cut(frames(scene, int(first), steps), int(half)), int(more[0]) if more else 8
    for piece, step in zip(pieces, steps):
        cv2.putText(piece, str(step), (3, 12), cv2.FONT_HERSHEY_SIMPLEX, .38, (255, 255, 255), 1, cv2.LINE_AA)
    rows = [np.hstack(pieces[i:i + each]) for i in range(0, len(pieces), each)]
    wide = max(r.shape[1] for r in rows)
    cv2.imwrite(out, np.vstack([np.pad(r, ((0, 0), (0, wide - r.shape[1]), (0, 0))) for r in rows]))
    print(len(pieces), 'pictures', rows[0].shape)
