"""One figure's head from all round, with its eyes and nose where the game has them for each angle: python around.py OUT.png HERO [EYES [MOUTH [DOWN [ANGLE…]]]]
A face is only right when each of these pictures is. The upper of two rows shows it as it was made, the lower one as the game draws it. DOWN: how far the eye looks down, 14 is the near camera at its lowest."""
import sys

import numpy as np

from bones import NAMES, Skeleton, weights
from light_show import Light, on, save
from ways import smooth

FROM, TO = 28, 58  # degrees, as in engine/view/hero_figure.cpp, `slid`
WIDE, TALL, FINE = 10.4, 10.4, 17


def main():
    out, hero, *more = sys.argv[1:]
    eyes, mouth, down, *angles = [*more, *('open', 'smile', '14')[len(more):]]
    angles = [float(a) for a in angles] or [*range(-90, 91, 15)]
    skeleton = Skeleton(hero)
    light = Light(hero)
    # What slides in a face that is seen from the side: so far to the back, for each corner
    carried, (back, ahead) = weights(skeleton, light), getattr(skeleton.hero, 'ASIDE', (0, 0))
    slides = (carried[:, NAMES.index('eyes')] * back - carried[:, NAMES.index('nose')] * ahead)[:, None] * skeleton.rest['head'][1][:, 1] * skeleton.hero.BUILD['head']
    light.wear(shield=0, eyes=eyes, mouth=mouth)
    middle = skeleton.rest['head'][0][2] + skeleton.hero.BUILD['head'] * .5
    made, rows = light.places, []
    for is_slid in (False, True):
        row = []
        for angle in angles:
            light.places = made + slides * float(smooth(FROM, TO, abs(angle))) * is_slid
            row.append(on(light.seen((angle, float(down)), FINE, hidden=('knife1',), frame=(-WIDE / 2, -middle - TALL / 2, WIDE / 2, -middle + TALL / 2))))
        rows.append(np.hstack(row))
    save(out, np.vstack(rows))


if __name__ == '__main__':
    main()
