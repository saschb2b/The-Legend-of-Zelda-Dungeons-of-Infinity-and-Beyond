"""The head of a hero of our own in the game's large pixels, for its map and its list of floors: python icon.py HERO [SHOWN.png]
game/models/heroes/HERO-head.png, 16 x 16. NovaOwn.gml puts it where the game takes Link's head out of his sheet. So small a head no model can draw: two eyes are eight pixels.
Each is set by hand."""
import pathlib
import sys

import cv2
import numpy as np

TO = pathlib.Path(__file__).parents[4] / 'game/models/heroes'
COLOURS = {'.': (0, 0, 0, 0), 'k': (23, 18, 26), 'c': (236, 224, 192), 'C': (196, 172, 130), 'o': (230, 104, 36), 'O': (168, 68, 30), 'h': (46, 38, 56), 'H': (78, 66, 98), 'W': (236, 230, 222), 's': (184, 122, 82),
           'S': (134, 84, 60), 'e': (32, 22, 28), 'w': (244, 236, 224), 'a': (236, 160, 40), 'm': (146, 58, 52), 'y': (252, 196, 84), 'b': (44, 66, 132), 'g': (40, 132, 104)}
HEADS = {'taper': '''
................
.....kkkkkk.....
....kccccCCk....
....kccccCCk.k..
....kooooOOkkyk.
.kkkkoobyOOkkOk.
kcccccccccCCCCCk
kCCkkkkkkkkkkCCk
.kkWhhhhhhhhhkk.
..kWhssssssHhk..
..kWseesseesHk..
..khswassawshk..
..khsssssssShk..
..khSssmmsSShk..
...kkgSSSSgkk...
.....kkkkkk.....'''}

if __name__ == '__main__':
    rows = HEADS[sys.argv[1]].split()
    assert len(rows) == 16 and all(len(r) == 16 for r in rows), [len(r) for r in rows]
    picture = np.array([[(*COLOURS[c][:3], 255) if c != '.' else (0, 0, 0, 0) for c in r] for r in rows], np.uint8)
    cv2.imwrite(str(TO / f'{sys.argv[1]}-head.png'), picture[..., [2, 1, 0, 3]])
    if len(sys.argv) > 2:
        shown = picture[..., :3] * (picture[..., 3:] > 0) + np.array((107, 112, 102)) * (picture[..., 3:] == 0)
        cv2.imwrite(sys.argv[2], cv2.resize(shown.astype(np.uint8)[..., ::-1], None, fx=16, fy=16, interpolation=cv2.INTER_NEAREST))
