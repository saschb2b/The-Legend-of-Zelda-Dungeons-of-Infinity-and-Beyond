#!/usr/bin/env python3
"""A few minutes now and a few more tomorrow. Run with the same three arguments as stairs.py."""
import argparse
import tempfile
from pathlib import Path

import stairs
from stairs import CONFIRM, DOWN, SELECT, UP, Player


ROOM = ['2 play 0', '16 floor 1', '205 room 3', '206 clear', '218 give Rupee 0 123', '229 call HealthAdd -1']
EXPLORE = [*ROOM, '17 set global NovaExplorer 1']
MENU = ['2 menu', '50 state', '130 state', '139 get global NovaExplorer']
CONTINUE = [(60, CONFIRM, 64)]


def press(at, *buttons):
    return [(at + 15 * i, button, at + 15 * i + 4) for i, button in enumerate(buttons)]


def check(lines, *wanted):
    seen = [line for line in lines if line.startswith(('[state]', '[stage]', 'Adventure:'))]
    for word in wanted:
        assert any(word in line for line in seen), (word, seen[-20:])


def pause(which):
    return press(245, SELECT) + press(275, *([DOWN] * which), CONFIRM) + press(410, DOWN, CONFIRM)


def returned(said, explorer):
    check(said, '50 menu home row 0 Continue', '130 playing; floor 1 room 3', 'hearts 3/4 rupees 123', f'139 global NovaExplorer {int(explorer)}')


def run(given):
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        # Come through the menus. Left from Hero's Path must keep the same challenges.
        said = one.play(['2 menu', '135 state', '510 state', '520 get global NovaExplorer'],
                        press(60, CONFIRM, UP, UP, 14) + press(155, DOWN, DOWN, CONFIRM), steps=530)
        check(said, 'menu setup row 2', '520 global NovaExplorer 1')
        print('Left from Hero’s Path begins Explorer’s Path.')

        assert (one.folder / 'room-0').is_file()

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        room, saved = one.folder / 'room-0', one.folder / 'pause-0'
        said = one.play([*EXPLORE, '380 state', '550 state'], pause(5), steps=570)
        check(said, '380 pause row 19 asks row 0', '550 Room_Title')
        entrance, moment = room.read_bytes(), saved.read_bytes()
        returned(one.play(MENU, CONTINUE, steps=150), True)
        assert room.read_bytes() == entrance and saved.read_bytes() == moment
        # A bad manual copy must leave the room entrance available.
        saved.write_bytes(moment[:-1])
        check(one.play(MENU, CONTINUE, steps=150), '130 playing; floor 1 room 3', 'hearts 4/4 rupees 0')
        saved.write_bytes(moment)
        # Both retries have to restore the same inventory. No second payment, no second copy of the loot.
        said = one.play([*MENU, '165 call HealthAdd -80', '580 state', '690 state', '700 call HealthAdd -80', '1110 state', '1220 state'],
                        CONTINUE + press(590, CONFIRM) + press(1120, CONFIRM), steps=1230)
        returned(said, True)
        for over, again in ((580, 690), (1110, 1220)):
            check(said, f'{over} over row 0', f'{again} playing; floor 1 room 3')
            assert any(line.startswith(f'[state] {again} ') and 'hearts 4/4 rupees 0' in line for line in said)
        assert not saved.exists() and room.read_bytes() == entrance
        print('Save and quit, resume twice, a damaged file and two falls in one room.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        said = one.play([*ROOM, '380 state', '550 state'], pause(5), steps=570)
        check(said, '380 pause row 20 asks row 0', '550 Room_Title')
        saved = one.folder / 'pause-0'
        assert saved.exists() and not (one.folder / 'room-0').exists()
        returned(one.play(MENU, CONTINUE, steps=150), False)
        assert not saved.exists()
        # The battery died. Only the stairs can return him, until he falls.
        said = one.play(['2 menu', '50 state', '320 state', '340 call HealthAdd -80', '780 state'], CONTINUE, steps=800)
        check(said, '320 playing; floor 1 room 0', 'hearts 4/4 rupees 0', '780 over row 0')
        check(one.play(['2 menu', '50 state'], steps=55), '50 menu home row 0 New adventure')
        print('One return on Hero’s Path. Losing the last heart still ends it.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        said = one.play([*ROOM, '380 state', '455 get global NovaExplorer', '562 state', '610 state'],
                        pause(4) + press(479, SELECT) + press(500, DOWN, DOWN, DOWN, DOWN, CONFIRM), steps=620)
        check(said, '380 pause row 17 asks row 0', '455 global NovaExplorer 1', '562 pause row 18', '610 playing;')
        returned(one.play(MENU, CONTINUE, steps=150), True)
        print('The switch is one way. Save also works without quitting.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        said = one.play([*EXPLORE, '400 as 1 give Rupee 0 46', '420 call NovaFloorTold_Friend', '520 state', '620 state'],
                        press(240, UP) + press(435, SELECT) + press(470, DOWN, DOWN, DOWN, CONFIRM), steps=635, second=press(300, CONFIRM))
        check(said, '520 pause row 18', '620 playing;')
        friend = next(line for line in said if line.startswith('[friend] hearts') and 'rupees 46' in line)
        said = one.play([*MENU, '145 call NovaFloorTold_Friend'], CONTINUE, steps=160)
        returned(said, True)
        assert friend in said
        print('The first player brings back both bags, also before the second controller returns.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        # Simulate a card that refuses the replacement. Do not send the player away.
        (one.folder / 'pause-0.new').mkdir()
        said = one.play([*EXPLORE, '530 state'], pause(5), steps=545)
        check(said, 'Adventure: save failed', '530 pause row 19')
        (one.folder / 'pause-0.new').rmdir()
        check(one.play(MENU, CONTINUE, steps=150), '130 playing; floor 1 room 3', 'hearts 4/4 rupees 0')
        print('A failed write leaves Pause open and the entrance intact.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        said = one.play([*EXPLORE, '240 save 6', '600 spawn oSave', '720 state'], press(730, DOWN, CONFIRM), steps=890)
        check(said, '720 saved row 0')
        assert not (one.folder / 'room-0').exists()
        said = one.play(['2 menu', '50 state', '350 state', '356 get global NovaExplorer'], CONTINUE, steps=400)
        check(said, '50 menu home row 0 Continue', '350 playing; floor 5 room 0', 'rupees 123', '356 global NovaExplorer 1')
        print('A tent keeps Explorer’s Path.')

    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        boss = ['2 play 0', '16 floor 13', '17 set global NovaExplorer 1', '262 room 1', '1030 state']
        talk = [(at, (at // 54) % 2, at + 3) for at in range(550, 1050, 54)]
        # Going down the menu must never move the hero into danger. Resume the fight, then retry it.
        said = one.play([*boss, '1040 call HealthAdd -1', '1220 state', '1360 state'],
                        talk + press(1060, SELECT) + press(1090, DOWN, DOWN, DOWN, DOWN, DOWN, CONFIRM) + press(1230, DOWN, CONFIRM), steps=1400)
        check(said, '1030 playing; floor 13 room 1', '1220 pause row 19 asks row 0', '1360 Room_Title')
        here = next(line for line in said if line.startswith('[state] 1030 ')).split('Link at ')[1].split(' level')[0]
        assert any(line.startswith('[state] 1220 ') and f'Link at {here} level' in line for line in said)
        said = one.play(['2 menu', '50 state', '76 state', '210 call HealthAdd -80', '650 state', '770 state'],
                        CONTINUE + press(675, CONFIRM), steps=800)
        check(said, '76 playing; floor 13 room 1', '650 over row 0', '770 dialogue; floor 13 room 1', 'hearts 4/4 rupees 0')
        assert any(line.startswith('[state] 76 ') and f'Link at {here} level' in line and 'hearts 3/4' in line for line in said)
        said = one.play([*boss, '1051 set oBoss_Aghanim Energy 0', '2700 get global GameBeaten'],
                        talk + press(1750, 0) + press(1858, CONFIRM), steps=2720)
        check(said, '2700 global GameBeaten 1')
        assert not (one.folder / 'room-0').exists()
        said = one.play(['2 menu', '50 state', '53 get global Users'], steps=60)
        check(said, '50 menu home row 0 New adventure', 'NovaExplored : 1', 'Stats : [ 0,0,0,1,0,0,0,0 ]')
        print('The last boss can be retried. Victory counts separately and closes the adventure.')

    assert not stairs.wrong


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--view', action='store_true')
    run(parser.parse_args())
