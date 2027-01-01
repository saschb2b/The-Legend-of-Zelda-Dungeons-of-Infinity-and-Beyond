#!/usr/bin/env python3
"""The Classic map follows a second controller while the first player's map stays open.

After tools/beyond.py build, run tools/beyond.py run python3 engine/tests/classic_map.py.
Use --keep DIR to keep the full pictures, stage and log in a new folder. Needs Pillow.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import ROOT, fill_memory, options  # noqa: E402

STAGE = """1 day 5 10
1 safe
2 play 0
60 floor 11
300 clear
360 as 1 room 4
361 as 1 clear
364 room 3
365 clear
460 seats
466 get oMap Alpha
499 as 1 room 3
500 as 1 place 196 148
526 get oMap Alpha
550 as 1 room 4
586 get oMap Alpha
610 rules challenge NoMap 1
646 get global MapHidden
"""


def check(args, folder):
    folder.mkdir(parents=True)
    (folder / 'options.ini').write_text(options(0, 5))
    (folder / 'nova-stage.txt').write_text(STAGE)
    call = [args.build / 'beyond', '--additions', args.build / 'stage/beyond.pack', '--saves', folder, '--hidden', '--fast', '--strict',
            '--seed', '2', '--screen', '1280x960', '--input', '240:12:244,430:3:434', '--second', '330:1:334',
            '--steps', '650', '--shots', '466,526,586,646', '--shots-to', folder, args.data]
    with (folder / 'log.txt').open('w') as log:
        subprocess.run(call, check=True, stdout=log, stderr=subprocess.STDOUT, timeout=180)
    text = (folder / 'log.txt').read_text(errors='replace')
    if '460 seats 0 1 ' not in text or text.count('oMap Alpha 1') != 3 or '646 global MapHidden 1' not in text:
        raise RuntimeError('The two players, open map or No Map challenge did not appear')

    # On this floor without a compass the rooms are blue on black. Look below the stones for the red hat.
    # Room 4 is below room 3 on the left map. One full blink separates each pair of pictures.
    for step, present in [(466, True), (526, False), (586, True)]:
        with Image.open(folder / f'shot_{step}.png') as picture:
            room = picture.crop((266, 565, 317, 589))
            if (sum(room.getchannel('R').histogram()[160:]) >= 10) != present:
                raise RuntimeError(f'Step {step}: expected room 4 to be {"occupied" if present else "empty"}')
    with Image.open(folder / 'shot_646.png') as picture:
        if picture.crop((110, 280, 530, 630)).convert('RGB').getbbox():
            raise RuntimeError('The hidden map is not empty')
    print('The guest leaves room 4 and returns. No Map hides both markers.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    parser.add_argument('--keep', type=Path)
    given = parser.parse_args()
    if not given.data:
        parser.error('Supply --data or BEYOND_ORIGINAL')
    fill_memory()
    with tempfile.TemporaryDirectory() as temp:
        check(given, given.keep or Path(temp) / 'map')
