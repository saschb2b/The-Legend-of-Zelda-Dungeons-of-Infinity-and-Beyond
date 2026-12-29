#!/usr/bin/env python3
"""Two play over the net, and their windows are not alike: other_window.py PROGRAM PACK ORIGINAL [--only panels|away|views] [--seeds 2,3] [--port N] [--keep FOLDER]

Which wall is hit first hangs on who has asked about whom, and when (WORLD.md). So both programs have to ask the same in every step, whatever each of them shows
(PARTY.md), and everything has to have the same body there. Both logs have to tell the same order and the same sums. In a room of floor 3 with many enemies both heroes
walk and strike, and
  panels   the host has the status panels open over his picture, and beside that of his friend there is room for them
  away     the friend goes to another window for a while, to a chat for example, and the game goes on
In the village
  views    the host goes into the arcade and out again in the HD-2D view, and his friend sees the flat one
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Half a minute.
"""
import argparse
import os
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import friends  # noqa: E402
from scene import fill_memory  # noqa: E402

STATUS = 11  # the right stick, pressed
STEPS = 3000
BEGIN = ['1 day 5 10', '2 play 0', '120 safe', '200 net invite']
SOLDIERS, ARCADE = ['60 floor 3', '180 room 8'], ['60 floor 6', '170 room 1', '180 place 400 168']
SMALL, WIDE = '320x240', '1280x720'
DOOR = ','.join(f'{step}:{friends.UP}:{step + 40},{step + 100}:{friends.DOWN}:{step + 140}' for step in range(460, 1660, 200))
PLAYS = {  # where, the two windows, what the host presses beside or instead of anything, when the friend goes to another window and for how many seconds, and the quality of the host's view
    'panels': (SOLDIERS, (SMALL, WIDE), f'130:{STATUS}:134,', '', 0),
    'away': (SOLDIERS, (SMALL, SMALL), '', '900:8', 0),
    'views': (ARCADE, (SMALL, SMALL), DOOR, '', 1),
}
friends.OWN += ('Window:', 'The app is ')  # that he has gone is only in his own log


class Windows(friends.Pair):
    def __init__(self, *arguments, screens, **more):
        self.screens = list(screens)
        super().__init__(*arguments, **more)

    def drawn(self, quality):
        return [*super().drawn(quality), '--screen', self.screens.pop(0)]


def play(given, port, name, seed):
    place, screens, press, away, view = PLAYS[name]
    host = press if place is ARCADE else press + friends.presses(seed, 420, STEPS)

    def both(pair):
        if away:
            os.environ['BEYOND_TEST_MINIMIZE'] = away
        try:
            guest = pair.guest(friends.presses(seed + 7, 420, STEPS), steps=STEPS + 2000)
        finally:
            os.environ.pop('BEYOND_TEST_MINIMIZE', None)
        pair.end(100)
        if away:
            pair.needs(guest, 'Window: restored', 'he has been away')
        pair.needs(pair.host, f'[order] {STEPS - 600}', 'both have played for a while')
    pair = Windows(given, f'{name} seed {seed}', port, [*BEGIN, *place, f'121 dice {seed}'], host=host, steps=STEPS, seed=seed, view=view, guest_view=0, screens=screens)
    return friends.played(pair, both)


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--only', choices=PLAYS)
    parser.add_argument('--seeds', default='2')
    parser.add_argument('--port', type=int, default=21960, help='the first of those that are used')
    parser.add_argument('--keep', type=Path, help='a folder for the logs')
    friends.guest_options(parser)
    given = parser.parse_args()
    # What friends.py wants to know beside that
    vars(given).update(trace=False, do=[], view=0, guest_view=-1, online=None, old=False, apart='', pictures=30)
    works = [(name, int(seed)) for name in ([given.only] if given.only else PLAYS) for seed in given.seeds.split(',')]
    with tempfile.TemporaryDirectory() as folder:
        given.keep = given.keep or Path(folder)
        wrong = [play(given, given.port + 2 * i, *work) for i, work in enumerate(works)].count(False)
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
