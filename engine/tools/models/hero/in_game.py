"""Our hero in the running game, cut out of a scene and put in rows: python in_game.py OUT.png SCENE STEP,STEP… [HALF [LARGER]] …
SCENE is a folder of ../bin/look with pictures of these steps. The room must not scroll: what differs from picture to picture is him."""
import pathlib
import sys

import cv2
import numpy as np

SCENES = pathlib.Path(__file__).parents[4] / 'build/scenes'


def cut_out(scene, steps, half=95, larger=1.0):
    pictures = [cv2.imread(str(SCENES / scene / f'shot_{s}.png')) for s in steps]
    every = [cv2.imread(str(p)) for p in sorted((SCENES / scene).glob('shot_*.png'))]
    still = np.median(np.array(every[::max(len(every) // 15, 1)]), axis=0)
    out, last = [], None
    for picture in pictures:
        moved = cv2.GaussianBlur(np.abs(picture - still).max(axis=2).astype(np.float32), (0, 0), 14)
        if last is not None:  # he does not jump
            y, x = np.mgrid[:moved.shape[0], :moved.shape[1]]
            moved = moved * np.exp(-((x - last[0]) ** 2 + (y - last[1]) ** 2) / (2 * 160 ** 2))
        y, x = np.unravel_index(moved.argmax(), moved.shape)
        last = x, y
        x, y = min(max(x, half), picture.shape[1] - half), min(max(y, half), picture.shape[0] - half)
        piece = picture[y - half:y + half, x - half:x + half]
        out.append(cv2.resize(piece, None, fx=larger, fy=larger, interpolation=cv2.INTER_AREA if larger < 1 else cv2.INTER_CUBIC))
    return np.hstack(out)


if __name__ == '__main__':
    out, scene, steps, *more = sys.argv[1:]
    numbers = [int(s) for s in steps.split(',')]
    each = 6
    rows = [cut_out(scene, numbers[i:i + each], int(more[0]) if more else 95, float(more[1]) if len(more) > 1 else 1) for i in range(0, len(numbers), each)]
    wide = max(r.shape[1] for r in rows)
    cv2.imwrite(out, np.vstack([np.pad(r, ((0, 0), (0, wide - r.shape[1]), (0, 0))) for r in rows]))
