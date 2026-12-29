"""How far a hero's hand is from where the game draws what he holds: python grips.py HERO [MOVE…]

The places are read off the game's own picture with a ruler: so far to the right and up from where he stands, for each way that he faces and each picture of the movement.
A few pixels are nothing, the thing follows the hand then (HeroFigure::off). More than about four, and a rod shoots from elsewhere than it seems to: change the pose."""
import sys

import numpy as np

from moves import Moves, worn

# movement: (moments of the game's pictures), {way: a place for each}
GRIPS = {
    'rod': ((0, .34, .7), dict(down=((8, 10), (8, 6), (6.5, 1)), right=((3, 13), (9.5, 6), (7, 3.5)), left=((-3, 13), (-9.5, 6), (-7, 3.5)), up=((-7, 11), (-7, 15), (-7.5, 16)))),
    'hook': ((0,), dict(down=((5, 0),), right=((9.5, 5),), left=((-9.5, 5),), up=((-5, 19),))),
    'fling': ((0, .3), dict(down=((8, 9),) * 2, right=((-5, 10),) * 2, left=((5, 10),) * 2, up=((-7, 12),) * 2)),
    'find': ((0,), dict(down=((6, 12),))),
}


def seen(at, way):
    """So the game's eye sees a place of the figure: to the right and up. He carries things in his left, which is the far side when he looks to the right."""
    x, ahead, up = -at[0], -at[1], at[2] * .674
    return dict(down=(x, up - ahead), up=(-x, up + ahead), right=(ahead, up + x), left=(-ahead, up - x))[way]


if __name__ == '__main__':
    hero, *names = sys.argv[1:]
    moves = Moves(hero)
    for name in names or GRIPS:
        moments, ways = GRIPS[name]
        for way, places in ways.items():
            own = f'{name}_{way}' if f'{name}_{way}' in moves.all else name
            line = f'{own:12s} {way:6s}'
            for t, (x, up) in zip(moments, places):
                p = worn(moves.hero, moves.all[own]['pose'](t))
                a, b = seen(moves.skeleton.joints(dict(p, string='hand', plait=moves.hero.POSES['neutral']['plait']))['string'][0], way)
                line += f'  {t:.2f}: hand {a:5.1f} {b:5.1f}, game {x:5.1f} {up:5.1f}, off {a - x:5.1f} {b - up:5.1f}{" !" if np.hypot(a - x, b - up) > 4 else "  "}'
            print(line)
