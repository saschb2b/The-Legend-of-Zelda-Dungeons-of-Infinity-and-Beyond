#!/usr/bin/env python3
"""HDR that comes on by itself, as on Windows, and the net below it for graphics chips that nobody has tried (app/hdr_trial.h).

hdr_by_itself.py PROGRAM GAME PACK    `beyond`, zeldadoi.port and the pack with the stage that tools/scene.py --build makes. No window appears. About a minute.

A player who sees nothing closes the window, and the next start has to be without HDR. Whoever plays on keeps it, and so does who leaves by the menu. Where the
pictures get to the display one may look at the title and close the window twice before that. The third time in a row counts as seeing nothing.
"""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

BACK, CONFIRM, DEFAULTS, SHOULDER, START, UP, DOWN, LEFT, RIGHT = 0, 1, 2, 5, 9, 12, 13, 14, 15
MENU = 400  # The step at which somebody opens the menu of the title
OPTIONS = [START, DOWN, DOWN, DOWN, CONFIRM, SHOULDER]  # From the title to `Options > Display`. HDR is the third row from below there.
TRIAL, MOVED, GOOD, OFF = 'on trial, moved 0\n', 'on trial, moved %d\n', 'good on ', '[Display]\nHDR="0.000000"\nHDRLight="0.000000"\n'
KEPT = OFF.replace('HDR="0', 'HDR="1') + 'HDRWhite="0.000000"\n'
mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


class Player:
    """Somebody with a folder of their own, who starts the game again and again."""

    def __init__(self, place, name, options='', has_played=True):
        self.name, self.folder = name, Path(place) / name.replace(' ', '-')
        (self.folder / 'savedata').mkdir(parents=True)
        (self.folder / 'zeldadoi.port').symlink_to(GAME)
        if has_played:  # the very first start has no menu (NovaFirst.gml)
            (self.folder / 'savedata/nova-menu.ini').write_text('[Menu]\nPlayer="0.000000"\n')
        if options:
            (self.folder / 'savedata/options.ini').write_text(options)

    def play(self, *closed, presses=(), hdr=True, plan='', arrives=False):
        """A start until somebody closes the window, before these steps. `presses`: when, which button, and until when. `plan`: for the stage. `arrives`:
        whether anything of the pictures gets to the display"""
        (self.folder / 'savedata/nova-stage.txt').write_text(plan)
        # Not by the clock, so that a slow computer has pressed the same.
        settings = dict(os.environ, BEYOND_OPENGL='hdr', BEYOND_TEST_HDR_TRIAL='1', BEYOND_TEST_HDR_BLACK=str(int(not arrives)), DO_NOT_TRACK='1',
                        HOME=str(self.folder), XDG_CACHE_HOME=str(self.folder / 'cache'), XDG_DATA_HOME=str(self.folder / 'share'))
        call = [str(PROGRAM), '--data', str(self.folder), '--additions', str(PACK), '--hidden', '--fast', '--screen', '640x360']
        call += ['--close', ','.join(map(str, closed))] + (['--hdr', '260:410'] if hdr else [])
        call += ['--input', ','.join(f'{first}:{button}:{end}' for first, button, end in presses)] if presses else []
        try:
            subprocess.run(call, env=settings, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT, timeout=300, check=False)
        except subprocess.TimeoutExpired:
            check(False, f'{self.name}: the game has not ended by itself')
        self.said = self.read('log.txt')
        check('Error' not in self.said, f'{self.name}: a mistake in the scripts:\n{self.said}')

    def read(self, name):
        path = self.folder / name
        return path.read_text(errors='replace').replace('\r', '') if path.exists() else ''

    def check(self, shown, notes, options):
        """`shown`: whether that start had HDR from its beginning, `notes`: how those about HDR begin after it"""
        has = re.search(r'^Graphics: .*', self.said, re.M)
        is_shown = bool(has) and 'OpenGL ES' not in has[0]  # that only comes for HDR
        check(is_shown == shown, f'{self.name}: {"with" if is_shown else "without"} HDR. It said:\n{self.said}')
        has, kept = self.read('hdr.txt'), self.read('savedata/options.ini')
        check(has.startswith(notes) and bool(has) == bool(notes), f'{self.name}: the notes are {has!r} instead of {notes!r}')
        check(kept == options, f'{self.name}: options.ini has {kept!r} instead of {options!r}')


def taps(first, *buttons, between=16):
    return [(first + between * number, button, first + between * number + 4) for number, button in enumerate(buttons)]


def walk_about(player, arrives=False):
    """Half a minute in the forest"""
    walks = [press for step in range(200, 2600, 80) for press in ((step, LEFT, step + 40), (step + 40, RIGHT, step + 80))]
    player.play(3000, 3100, presses=walks, plan='2 play 0\n16 floor 0\n', arrives=arrives)
    player.check(True, GOOD, '')


def sees_nothing(place):
    player = Player(place, 'who sees nothing')
    player.play(300)
    player.check(True, TRIAL, '')
    check('HDR is on trial here' in player.said, 'the log says that it is on trial')
    player.play(300)
    player.check(False, '', OFF)
    check('nobody played on with it' in player.said, 'the log says why it is off')
    player.play(300)
    player.check(False, '', OFF)
    check('nobody played on with it' not in player.said, 'the log says so once')
    # They look for it in the options, switch it on, see the question and say that it can stay.
    player.play(1400, presses=taps(MENU, *OPTIONS, UP, UP, UP, CONFIRM, between=24) + taps(1200, DOWN, CONFIRM, between=40))
    player.check(False, GOOD, KEPT)
    player.play(300)
    player.check(True, GOOD, KEPT)
    check('HDR is on trial' not in player.said, 'what somebody has kept is not on trial')


def looks_shortly(place):
    """Somebody new sees the title for some seconds on a good display and closes the window, three times. The program knows only that the pictures get there."""
    player, calm = Player(place, 'who looks shortly', has_played=False), '[Accessibility]\nAtFirst="0.000000"\n'
    for number in range(1, 4):
        player.play(300, arrives=True)
        player.check(True, MOVED % number, calm)
        check(f'start {number} of 3' in player.said, f'the log counts the starts:\n{player.said}')
    player.play(300, arrives=True)
    player.check(False, '', calm + OFF)
    check('The last 3 starts had HDR, and nobody played on with it' in player.said, f'the log says why it is off after three:\n{player.said}')


def plays_later(place):
    player = Player(place, 'who plays later')
    for number in range(1, 3):
        player.play(300, arrives=True)
        player.check(True, MOVED % number, '')
    walk_about(player, arrives=True)
    player.play(300, arrives=True)
    player.check(True, GOOD, '')
    check('HDR is on trial' not in player.said, 'what somebody has played with is not on trial')


def comes_from_3_0_0(place):
    """They closed that on the title, and it did not look whether its pictures got to the display. So there is one more try, on a black display as well."""
    for name, arrives, first, then in (('who saw 3.0.0', True, MOVED % 1, (True, MOVED % 2, '')), ('who saw nothing of 3.0.0', False, TRIAL, (False, '', OFF))):
        player = Player(place, name)
        (player.folder / 'hdr.txt').write_text('on trial\n')
        player.play(300, arrives=arrives)
        player.check(True, first, '')
        player.play(300, arrives=arrives)
        player.check(*then)


def is_new(place):
    """The Off that the net writes is nobody's choice, so the next start is still the very first one: a button leads into the forest"""
    player, calm = Player(place, 'who is new', has_played=False), '[Accessibility]\nAtFirst="0.000000"\n'
    player.play(300)
    player.check(True, TRIAL, calm)
    player.play(900, 1000, presses=taps(MENU, START))
    player.check(False, '', calm + OFF)
    check('Now at The forest' in player.said, f'{player.name}: that is not the forest:\n{player.said}')


def finds_nothing(place):
    """The same in an adventure that began with any button. Whoever closes the window twice means it, and has not seen the question."""
    player = Player(place, 'who closes it twice')
    player.play(600, 700, plan='2 play 0\n16 floor 0\n')
    player.check(True, TRIAL, '')


def plays_on(place):
    player = Player(place, 'who plays on')
    walk_about(player)
    player.play(300)
    player.check(True, GOOD, '')


def leaves(place):
    player = Player(place, 'who leaves by the menu', OFF.replace('HDRLight', 'HDRWhite'))  # "Defaults" of beta.7 on Windows
    player.play(3000, presses=taps(MENU, START, UP, CONFIRM, between=24))
    player.check(True, '', '[Display]\nHDRWhite="0.000000"\n')
    # "Defaults" on a display without HDR: nothing comes, and nobody waits for it.
    player.play(3000, presses=taps(MENU, *OPTIONS, DEFAULTS, DOWN, CONFIRM, BACK, UP, UP, UP, UP, CONFIRM, between=24), hdr=False)
    check('HDR="1.000000"' in player.read('savedata/options.ini'), f'{player.name}: "Defaults" is Automatic: {player.read("savedata/options.ini")!r}')
    check(not player.read('hdr.txt'), f'{player.name}: the page of the options still hears what one presses')


def main():
    global PROGRAM, GAME, PACK
    fill_memory()
    if len(sys.argv) != 4:
        sys.exit(__doc__.strip())
    PROGRAM, GAME, PACK = (Path(word).resolve() for word in sys.argv[1:])
    with tempfile.TemporaryDirectory() as place, ThreadPoolExecutor(8) as at_once:
        for done in [at_once.submit(test, place) for test in (sees_nothing, plays_later, plays_on, looks_shortly, leaves, comes_from_3_0_0, is_new, finds_nothing)]:
            done.result()
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
