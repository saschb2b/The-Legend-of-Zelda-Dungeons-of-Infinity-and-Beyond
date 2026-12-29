"""Every drawing that the game has of its hero, beside what ours does in it, in the real game.

python acts.py play SCENE CHARACTER WAY [behind] [QUALITY]   plays them one after the other: 0 is the game's first hero, WAY is Down, Up, Left or Right
python acts.py sheet OUT.png HALF SCENE[=HALF],SCENE[,…] [FROM:TO] [SIDE]  one row for each drawing, three pictures of each scene side by side; from behind he is
larger, so such a scene has a HALF of its own, and all are drawn with this SIDE"""
import os
import pathlib
import subprocess
import sys

import cv2
import numpy as np

ROOT = pathlib.Path(__file__).parents[4]
# The game's name of it, and which of its pictures are shown
ACTS = [('Stand', 0, 0, 0), ('Walk', 0, 2, 5), ('Sword', 1, 6, 11), ('SwordPoke', 0, 1, 2), ('Stand_SwordCharge', 0, 0, 0), ('Walk_SwordCharge', 0, 1, 2), ('SwordSpin', 2, 6, 10), ('Star', 0, 3, 6),
        ('Push', 0, 1, 2), ('PickUp', 0, 1, 2), ('Stand', 1, 1, 1), ('Carrying', 0, 1, 2), ('Throwing', 0, 1, 2), ('Boomerang', 0, 1, 2), ('Bow', 0, 1, 3), ('Hookshot', 0, 0, 0), ('Rod', 0, 2, 3),
        ('Powder', 0, 2, 4), ('HoldingItem', 0, 0, 0), ('HoldingItem2', 0, 0, 0), ('Hurt', 0, 0, 0), ('Shock', 0, 1, 2), ('Dead', 0, 1, 2), ('Falling', 0, 2, 4),
        ('Descending_Top1', 0, 8, 16), ('Descending_Top2', 0, 4, 8), ('Descending_Bottom1', 0, 8, 16), ('Descending_Bottom2', 0, 4, 8)]
FIRST, EACH = 300, 10


def moments():
    for i, (name, *pictures) in enumerate(ACTS):
        for k, picture in enumerate(pictures):
            yield i, k, name, picture, FIRST + EACH * (3 * i + k)


def play(scene, character, way, *more):
    do, shots = [f'240 clear'], []
    if 'behind' in more:
        do += ['150 set global NovaCamera 1']
    quality = [m for m in more if m.isdigit()]
    for _, _, name, picture, at in moments():
        do.append(f'{at} act {name} {way} {picture}')
        shots.append(at + EACH - 1)
    words = [str(ROOT / '../bin/look'), scene, '--at', '1:4', '--size', '960x720', '--quality', quality[0] if quality else '3', '--bare', '--character', character, '--shots', ','.join(map(str, shots))]
    for command in do:
        words += ['--do', command]
    return subprocess.run(words, cwd=ROOT, env={k: v for k, v in os.environ.items() if k != 'BEYOND_HERO'}).returncode


def sheet(out, half, scenes, part=None, wide=None):
    half = int(half)
    own = [(name, int(more[0]) if more else half) for name, *more in (scene.split('=') for scene in scenes.split(','))]
    a, b = (int(v) for v in part.split(':')) if part else (0, len(ACTS))
    side = int(wide) if wide else 2 * half
    middles = {}
    for scene, around in own:  # he stands at the same place in all of them: where most changes from picture to picture
        every = np.array([cv2.imread(str(ROOT / f'build/scenes/{scene}/shot_{at + EACH - 1}.png')).astype(np.float32) for _, k, _, _, at in moments() if k == 1])
        moved = cv2.GaussianBlur(np.median(np.abs(every - np.median(every, axis=0)).max(axis=3), axis=0) + np.abs(every - np.median(every, axis=0)).max(axis=3).mean(axis=0), (0, 0), 16)
        y, x = np.unravel_index(moved.argmax(), moved.shape)
        middles[scene] = min(max(x, around), every.shape[2] - around), min(max(y, around), every.shape[1] - around)
        print(scene, middles[scene])
    rows = []
    for i, (name, *pictures) in enumerate(ACTS[a:b], a):
        row = []
        for scene, around in own:
            x, y = middles[scene]
            for k in range(3):
                picture = cv2.imread(str(ROOT / f'build/scenes/{scene}/shot_{FIRST + EACH * (3 * i + k) + EACH - 1}.png'))[y - around:y + around, x - around:x + around]
                row.append(cv2.resize(picture, (side, side), interpolation=cv2.INTER_AREA) if side != 2 * around else picture.copy())
            row.append(np.full((side, 6, 3), 30, np.uint8))
        for ink, thick in ((0, 3), (255, 1)):
            cv2.putText(row[0], name, (4, 14), cv2.FONT_HERSHEY_SIMPLEX, .42, (ink,) * 3, thick, cv2.LINE_AA)
        rows.append(np.hstack(row))
    cv2.imwrite(out, np.vstack(rows))


if __name__ == '__main__':
    sys.exit({'play': play, 'sheet': sheet}[sys.argv[1]](*sys.argv[2:]))
