#!/usr/bin/env python3
"""The title, the way into the forest and the first second there show one place in one night: title.py PROGRAM PACK ORIGINAL [--quality 1,3] [--keep FOLDER]

Somebody waits until the title stands there and begins an adventure (docs/VIEW.md, "The place of the title"). Then four pictures are measured: the title, the last one of the
flight, the first one that is the game's alone, and that of a second later. The ground of the title may not be brighter than the game's, fire burns at the gate, his lamp lights the
grass beside him, the way lies wet and cold between the meadows, and the flight ends in the game's picture without a jump. The room that the title has built stays when the game
takes over: whoever builds it again makes a weak device do its longest work twice, and flowers come and go beside him, because the game throws them with dice.
On 28 December 2026 a merge dropped the two lines that light the title. It stood in broad daylight, in every quality, and no other test looked there. Another one of the same day
had Low build the room twice.
A friend joins during the flight or once the hero stands there. The first player must see the same forest either way, also on the very first start.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. This needs no graphics chip and no other package.
"""
import argparse
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

BUTTONS = '700:9:704,790:1:794,880:1:884'  # from the title into the menu, "New adventure", "Begin adventure"
TITLE, LAST, FIRST, SECOND = 640, 1096, 1111, 60  # the steps of the title, of the flight's last picture and of the first one that is the game's alone, and how long a second is
MOST = 240  # so many steps later the flight has to be over, also where something of the game's first picture was missing for a while
# Parts of a picture of 4:3, from left to right and from top to bottom
MEADOW = [(0.17, 0.86, 0.38, 0.97), (0.57, 0.89, 0.71, 0.97)]  # on both sides of the way in the title,
WAY = [(0.455, 0.86, 0.52, 0.985)]                             # the way between them,
BESIDE_HIM = [(0.40, 0.77, 0.455, 0.82), (0.51, 0.77, 0.56, 0.82)]
GATE = [(0.44, 0.30, 0.575, 0.41)]                             # the castle's wall with its two torches,
GAME_MEADOW = [(0.10, 0.55, 0.30, 0.72), (0.62, 0.62, 0.78, 0.95)]  # the meadow as the game shows it,
WHOLE = [(0, 0.40, 1, 0.90)]                                   # and all but the hearts, the hints and the words at the beginning


class Picture:
    """What the program has saved. It packs the rows of a picture without filters (core/png.cpp), so nothing has to be worked out."""

    def __init__(self, path):
        file, at, packed = path.read_bytes(), 8, b''
        while at < len(file):
            size, kind = struct.unpack('>I4s', file[at:at + 8])
            data, at = file[at + 8:at + 8 + size], at + 12 + size
            if kind == b'IHDR':
                self.width, self.height, depth, colours = struct.unpack('>IIBB', data[:10])
            elif kind == b'IDAT':
                packed += data
        self.each, rows = {2: 3, 6: 4}[colours], zlib.decompress(packed)
        row = self.width * self.each + 1
        self.rows = [rows[i * row + 1:(i + 1) * row] for i in range(self.height)]
        if depth != 8 or any(rows[::row]):
            sys.exit(f'{path} is packed in another way')

    def values(self, parts, colour):
        """All values of one colour in these parts"""
        return b''.join(row[round(left * self.width) * self.each + colour:round(right * self.width) * self.each:self.each]
                        for left, top, right, bottom in parts for row in self.rows[round(top * self.height):round(bottom * self.height)])

    def mean(self, parts):
        return [sum(values) / len(values) for values in (self.values(parts, colour) for colour in range(3))]

    def light(self, parts):
        red, green, blue = self.mean(parts)
        return 0.299 * red + 0.587 * green + 0.114 * blue

    def warmth(self, parts):
        """So much more red than blue. The night is below 0"""
        red, _, blue = self.mean(parts)
        return red - blue

    def apart(self, other, parts):
        return sum(sum(abs(a - b) for a, b in zip(self.values(parts, colour), other.values(parts, colour))) / len(self.values(parts, colour)) for colour in range(3)) / 3


def play(given, folder, quality, last, first):
    """The four pictures, the steps in which the flight's last one and the game's first one really are there, and how many rooms were built until the end"""
    folder.mkdir(parents=True)
    ends, steps = first + MOST, [TITLE, last, first, first + SECOND]
    (folder / 'nova-stage.txt').write_text('\n'.join(['1 day 5 10', *(f'{step} get global NovaFlight' for step in range(last - 20, ends))]) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--time', '--seed', '6', '--screen', '640x480', '--steps', str(ends),
            '--input', BUTTONS, '--shots', ','.join(map(str, steps)), '--shots-to', str(folder),
            *(['--every-picture'] if quality == 2 else []), given.original]  # Medium goes on from what it has drawn before
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=900)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    # The game's picture comes over the last steps of the flight, `fades` before its end
    alone = [int(step) for step, left, fades in re.findall(r'^\[stage\] (\d+) global NovaFlight \{.*? left : (\d+), fades : (\d+)', done.stdout, re.M) if int(left) >= int(fades)]
    over = [int(step) for step in re.findall(r'^\[stage\] (\d+) global NovaFlight undefined', done.stdout, re.M)]
    if not alone or not over or over[0] < alone[0]:
        sys.exit(f'Nobody flies into the forest at step {last}, or he is not there at step {ends}')
    return [Picture(folder / f'shot_{step}.png') for step in steps], alone[-1], over[0] + 1, int(re.search(r'(\d+) were built', done.stdout)[1])


def friends(given, folder, quality, menu):
    """Press on the second controller during the flight or after it. Compare the same moment once both heroes are there."""
    early = 950 if menu else 90
    shot = early + 370
    pictures = []
    for press in (early, early + 260):
        home = folder / f'friend-{press}'
        home.mkdir()
        # Even one choice in options.ini takes a new player to the title. Choose the quality after NovaFirst_Load instead.
        if menu:
            (home / 'options.ini').write_text(f'[Display]\r\nHD2D="1"\r\nHD2DQuality="{quality}"\r\n')
        (home / 'nova-stage.txt').write_text(f'1 day 5 10\n2 set global NovaHDQuality {quality}\n')
        call = [given.program, '--additions', given.pack, '--saves', str(home), '--hidden', '--fast', '--strict', '--time', '--seed', '6', '--screen', '640x480',
                '--steps', str(shot + 5), '--input', BUTTONS if menu else '40:1:44', '--second', f'{press}:1:{press + 6}', '--shots', str(shot), '--shots-to', str(home), given.original]
        done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=900)
        (home / 'log.txt').write_text(done.stdout)
        if done.returncode or 'Hero 2, the HD-2D view:' not in done.stdout:
            sys.exit(f'No picture with a friend at {home}:\n' + '\n'.join(done.stdout.splitlines()[-12:]))
        pictures.append(Picture(home / f'shot_{shot}.png'))
    return pictures[0].apart(pictures[1], WHOLE)


def measure(quality, built, title, last, first, later):
    """What is measured, how much it is, and between what it has to be. Behind it: how much it was in Low and in High when this was written, and with the fault"""
    # A low eye sees the water on the way shine (Lighting::see_from). Without that it was 1.23 and 1.52
    shines = {1: 1.29, 2: 1.29}.get(quality, 1.75)
    lit = {2: 1.2}.get(quality, 1.35)  # The meadow of Medium lies lighter around him
    meadow, whole = title.light(MEADOW), last.light(WHOLE)
    return [
        ("light of the title's meadow, for 1 of the game's a second after the beginning", meadow / later.light(GAME_MEADOW), 0.4, 1.1),   # 0.78 0.63, 1.50 1.35
        ('light of the grass beside him, for 1 of that meadow', title.light(BESIDE_HIM) / meadow, lit, 4),                                 # 1.69 2.00, 1.11 1.18
        ('warmth of the grass beside him, more than that of the meadow', title.warmth(BESIDE_HIM) - title.warmth(MEADOW), 25, 120),        # 36 43, 13 18
        ('warmth of the wall between the torches', title.warmth(GATE), 8, 150),                                                            # 25 24, -30 -31
        ('light of the way, for 1 of the meadow', title.light(WAY) / meadow, shines, 4),                                                   # 1.35 1.99, 1.38 1.42
        ('warmth of the way, on which water stands', title.warmth(WAY), -80, 15),                                                          # -21 -21, 70 72
        ("light of the flight's last picture, for 1 of the game's first one", whole / first.light(WHOLE), 0.85, 1.15),
        ('difference of these two', last.apart(first, WHOLE), 0, 20),
        ("light of the flight's last picture, for 1 of the game's a second later", whole / later.light(WHOLE), 0.85, 1.15),
        ("rooms that were built, of which the title's own has to stay the only one", built, 1, 1),                                         # 1 1, and 2 in Low
    ]


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--keep', type=Path, help='a new folder for the pictures and the logs')
    given = words.parse_args()
    wrong = 0
    with tempfile.TemporaryDirectory() as passing:
        for quality in map(int, given.quality.split(',')):
            folder = (given.keep or Path(passing)) / str(quality)
            pictures, last, first, built = play(given, folder, quality, LAST, FIRST)
            if not (last - 3 <= LAST <= last and first <= FIRST <= first + 10):  # Something had to be made first, so the flight has waited
                pictures, last, first, built = play(given, folder.with_name(f'{quality}-again'), quality, last, first)
            print(f'quality {quality}: the flight ends at step {last}, and at step {first} the picture is the game\'s alone')
            checks = measure(quality, built, *pictures)
            if quality in (1, 3):
                for menu, start in ((False, 'first start'), (True, 'main menu')):
                    checks.append((f'{start}, difference when a friend joins during the flight or later', friends(given, folder, quality, menu), 0, 20))
            for name, much, least, most in checks:
                right = least <= much <= most
                wrong += not right
                print(f'  {"" if right else "WRONG "}{name}: {much:.2f}' + ('' if right else f', and not between {least} and {most}'))
    print(f'{wrong} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
