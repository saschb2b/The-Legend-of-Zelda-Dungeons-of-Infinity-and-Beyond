#!/usr/bin/env python3
"""Check both sides of the status display when two players use the same base character."""
import argparse
from base64 import b64encode
import os
from pathlib import Path
import shutil
import tempfile

from PIL import Image

from custom_files import PALETTE, ROOT, SHEET, fill_memory
import two_windows as windows

# Both use the monkey. Only one device has the game's winter sheet as an extra outfit.
STAGE = ['1 day 5 10', '1 safe', '220 clear', '450 place 106 120', '451 as 1 place 154 120',
         '452 face down', '453 as 1 face down', '1000 looks']
EVERY = 8
FRAME = 1680


def player(args, folder, offers, online):
    settings = f'[Custom]\nOnline="{int(online)}"\n'
    if offers:
        sheet = folder / 'Custom/Characters/Juniper.png'
        (sheet.parent / 'Pal').mkdir(parents=True)
        shutil.copyfile(SHEET, sheet)
        shutil.copyfile(PALETTE, sheet.parent / 'Pal' / sheet.name)
        name = b64encode(b'Characters/Juniper.png').decode()
        settings += f'Outfit="{name}"\n'
    shots = [*range(FRAME, FRAME + EVERY), FRAME + 40]
    return argparse.Namespace(at='1:0', hero=2, settings=settings, do=STAGE, bare=False, quality=1, sound=False,
                              limit=240, program=args.build / 'beyond', build=args.build, seed=2, size='1280x720',
                              more=['--every', str(EVERY)], input='240:12:244', friend='415:1:418', film='',
                              shots=','.join(map(str, shots)), data=args.game, lose=0, lines=1)


def winter(picture, x):
    # The white band on the winter cap is above the eyes, well clear of the hearts and equipment.
    top = picture.crop((x - 18, 155, x + 18, 180))
    return sum(top.getchannel('B').histogram()[175:]) > 20


def check(args, folder, sender, both):
    players = ('host', 'guest')
    pair = [player(args, folder / who, who == sender, both or who == sender) for who in players]
    if windows.play(pair[0], folder, pair[1]):
        raise RuntimeError('One of the games stopped')
    logs = [(folder / who / 'log.txt').read_text(errors='replace') for who in players]
    sums = [dict(windows.SUM.findall(log)) for log in logs]
    for step in range(60, 1321, 60):
        if str(step) not in sums[0] or sums[0][str(step)] != sums[1].get(str(step)):
            raise RuntimeError(f'Missing or different game at step {step}')
    for who, log in zip(players, logs):
        if '[stage] 1000 looks 2 -1' not in log:
            raise RuntimeError(f'{who} lost the shared character')
        first = FRAME - (windows.LATER if who == 'guest' else 0)
        paths = [folder / who / f'shot_{n}.png' for n in range(first, first + EVERY)]
        with Image.open(next(p for p in paths if p.exists())) as frame:
            picture = frame.convert('RGB')
        # This device is always on the left. The other player is on the right.
        seen = winter(picture, 80), winter(picture, 1200)
        expected = who == sender, who != sender and both
        if seen != expected:
            raise RuntimeError(f'{who} expected winter portraits {expected}, saw {seen}')
    print(f'{sender} offered the outfit, both opted in: {both}. Both windows passed.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    parser.add_argument('--keep', type=Path)
    args = parser.parse_args()
    if not args.game:
        parser.error('Supply --game or BEYOND_ORIGINAL')
    fill_memory()
    with tempfile.TemporaryDirectory() as work:
        folder = args.keep or Path(work)
        check(args, folder / 'guest', 'guest', True)
        check(args, folder / 'host', 'host', True)
        check(args, folder / 'off', 'host', False)


if __name__ == '__main__':
    main()
