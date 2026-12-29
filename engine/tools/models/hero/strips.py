"""Many movements on one sheet: python strips.py OUT.png HERO MOVE,MOVE… [VIEW] [FINE] [COUNT] [WIDTH] [KNIFE] [SHIELD] [bow,string,flame]
MOVE+guard: with the arm of her shield as that movement has it. MOVE@VIEW: seen from there."""
import sys

import cv2
import numpy as np

from bones import corners, weights
from light_show import Light, on
from moves import Moves

if __name__ == '__main__':
    out, hero, names, *more = sys.argv[1:]
    view, fine, count, wide = more[0] if more else 'above', float(more[1]) if len(more) > 1 else 5, int(more[2]) if len(more) > 2 else 6, int(more[3]) if len(more) > 3 else 1000
    light, moves = Light(hero), Moves(hero)
    much = weights(moves.skeleton, light)
    light.wear(*(int(v) for v in more[4:6]), **({'more': more[6].split(',')} if len(more) > 6 else {}))
    edges = np.vstack([light.triangles[:, [0, 1]], light.triangles[:, [1, 2]], light.triangles[:, [2, 0]]])
    long_before = np.linalg.norm(light.places[edges[:, 0]] - light.places[edges[:, 1]], axis=1)
    rows = []
    usual = view
    for asked in (moves.all if names == 'all' else names.split(',')):
        asked, *looked = asked.split('@')
        view = looked[0] if looked else usual
        name, *held = asked.split('+')
        turns, places, sizes, _ = moves.of(name)
        if held:
            turns, places = moves.held(turns, places, held[0])
        row, worst = [], 0
        for i in np.linspace(0, len(turns) - (1 if not moves.all[name].get('loop') else len(turns) / count), count).round().astype(int):
            moved, turned = corners(light, much, moves.skeleton, turns[i], places[i], sizes[i])
            stretched = np.linalg.norm(moved[edges[:, 0]] - moved[edges[:, 1]], axis=1) - long_before * max(sizes[i][0], 1)
            worst = max(worst, stretched.max())
            box = (-19, -31, 19, 17) if view.startswith('above') else (-17, -27, 17, 4)
            picture = np.clip(on(light.seen(view, fine, moved, turned, frame=box)) * 255, 0, 255).astype(np.uint8)[..., ::-1].copy()
            row.append(picture)
        cv2.putText(row[0], f'{asked}  +{worst:.1f}', (6, 14), cv2.FONT_HERSHEY_SIMPLEX, .42, (20, 20, 20), 1, cv2.LINE_AA)
        rows.append(np.hstack(row))
    sheet = np.vstack(rows)
    cv2.imwrite(out, cv2.resize(sheet, None, fx=wide / sheet.shape[1], fy=wide / sheet.shape[1], interpolation=cv2.INTER_AREA) if sheet.shape[1] > wide else sheet)
