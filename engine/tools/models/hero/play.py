"""A movement as a row of pictures, or as a film, without the game: python play.py OUT.png|OUT.mp4 HERO MOVE[,MOVE…] [VIEW,VIEW…] [FINE] [COUNT]"""
import subprocess
import sys
import tempfile

import numpy as np

from bones import corners, weights
from light_show import Light, on, save
from moves import Moves


if __name__ == '__main__':
    out, hero, names, *more = sys.argv[1:]
    views = (more[0] if more else 'above').split(',')
    fine, count = float(more[1]) if len(more) > 1 else 10, int(more[2]) if len(more) > 2 else 8
    light, moves = Light(hero), Moves(hero)
    much = weights(moves.skeleton, light)
    light.wear()
    film = out.endswith('.mp4')
    frame = (-19, -31, 19, 15)
    rows, pictures = [], []
    for name in names.split(','):
        turns, places, large, _ = moves.of(name)
        steps = range(len(turns)) if film else np.linspace(0, len(turns) - (0 if not moves.all[name].get('loop') else len(turns) / count), count if not moves.all[name].get('loop') else count).astype(int).clip(0, len(turns) - 1)
        for view in views:
            row = []
            for i in steps:
                moved, turned = corners(light, much, moves.skeleton, turns[i], places[i], large[i])
                box = frame if view.startswith('above') else (-19, -27, 19, 4)
                row.append(on(light.seen(view, fine, moved, turned, frame=box)))
            rows.append(row)
    if film:
        folder = tempfile.mkdtemp()
        rounds = max(1, int(150 / max(len(rows[0]), 1))) if len(rows[0]) < 60 else 1
        k = 0
        for _ in range(rounds):
            for i in range(len(rows[0])):
                save(f'{folder}/{k:04d}.png', np.hstack([row[i % len(row)] for row in rows]))
                k += 1
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', '60', '-i', f'{folder}/%04d.png', '-vf', 'pad=ceil(iw/2)*2:ceil(ih/2)*2', '-pix_fmt', 'yuv420p', '-crf', '16', out], check=True)
    else:
        save(out, np.vstack([np.hstack(row) for row in rows]))
    print(len(rows), 'rows', rows[0][0].shape)
