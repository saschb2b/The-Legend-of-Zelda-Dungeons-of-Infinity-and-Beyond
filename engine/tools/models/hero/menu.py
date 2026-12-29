"""Pictures of a hero of our own for the menus, where the others are small bodies out of their sheets: python menu.py HERO
game/models/heroes/HERO-menu.png: looking down, right, up, left, eight pictures of walking on the spot, and with something held up in both hands, side by side. NovaOwn.gml draws them."""
import pathlib
import sys

import cv2
import numpy as np

from bones import corners, weights
from light_show import Light
from moves import Moves

FINE, WIDE, HIGH = 7, 40, 38   # pixels for one of the game, and how large a picture is. The middle of the feet lies 6 above its lower edge.
DOWN = 24                      # from the camera of the menus, which looks at them from a little above
FRAME = (-WIDE / 2, -(HIGH - 6), WIDE / 2, 6)
TO = pathlib.Path(__file__).parents[4] / 'game/models/heroes'


def main(hero):
    moves = Moves(hero)
    much = weights(moves.skeleton, Light(hero))
    calm, glad = Light(hero).wear(more=('flame',)), Light(hero).wear(more=('flame',), eyes='glad', mouth='grin')
    moves.all['stand aside'] = dict(moves.all['stand'], pose=lambda t: dict(moves.all['stand']['pose'](t), aside=1))  # with the face that one sees from the side
    stand, aside, walk, wins = (moves.of(name) for name in ('stand', 'stand aside', 'walk', 'find_both'))
    seen = [(stand, 0, 0), (aside, 0, -90), (stand, 0, 180), (aside, 0, 90)] + [(walk, round(i * len(walk[0]) / 8), 0) for i in range(8)] + [(wins, 0, 0)]
    pictures = []
    for (turns, places, sizes, _), i, turned in seen:
        light = glad if turns is wins[0] else calm
        moved, bent = corners(light, much, moves.skeleton, turns[i], places[i], sizes[i])
        p = light.seen((turned, DOWN), FINE, moved, bent, frame=FRAME, over=3)
        p = np.concatenate([p[..., :3] / np.maximum(p[..., 3:], 1e-3), p[..., 3:]], axis=2)
        pictures.append(np.round(np.clip(p, 0, 1) * 255).astype(np.uint8))
    out = TO / f'{hero}-menu.png'
    cv2.imwrite(str(out), np.hstack(pictures)[..., [2, 1, 0, 3]], [cv2.IMWRITE_PNG_COMPRESSION, 9])
    print(out.name, pictures[0].shape, out.stat().st_size // 1024, 'KB')


if __name__ == '__main__':
    main(sys.argv[1])
