#!/usr/bin/env python3
"""What stands at the HD-2D picture, in windows of every shape: every_window.py PROGRAM PACK ORIGINAL [--size WxH[:TOUCH]]

Hearts, counters, panels, hints and every kind of message are measured in each of SHAPES (tools/stage/scripts/NovaShapeCheck.gml): nothing lies on
something else or on a button of the glass, all of it can be seen, and nothing covers more of the picture than on 4:3. That is asked for the picture
as it usually is, with square pixels and with whole steps, and for the smallest and the largest buttons and those of an upright phone. Somebody
pulls the window from one shape to the next while the game runs, so there is one game for all of them, and one more for every other glass.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

# As --touch has it: pixels for each unit of a web page, then what a notch covers. None is a window without buttons on it.
SHAPES = {
    None: '640x480 1280x960 1440x960 1280x800 1280x720 1680x720 2560x720 1280x480 720x720 1280x1024 1200x1000 1280x1440 2560x2880 720x1280 480x480 480x320 320x240 240x320 1240x1080',
    '2.625': '1080x1920 1080x2400 2400x1080',                # phones, upright and across,
    '2:0:60:0:30': '720x1600', '3:0:141:0:102': '1170x2532', '3:141:0:141:63': '2532x1170',  # with a notch,
    '2.6': '2176x1812 1812x2176 1080x1080',                  # one that unfolds,
    '2': '1280x720 2048x1536 1536x2048',                     # a small one and a tablet
}
# Where hearts and counters stand right above the picture. Everywhere else they stand in its corners.
ABOVE = '720x720 480x480 1280x1440 2560x2880 720x1280 240x320 1080x1920 1080x2400 720x1600 1170x2532 2176x1812 2048x1536'.split()
# Keep 4:3 and 16:9 as they were. In Full the corners stay the same distance from either edge on 21:9 and 32:9. On 8:9 the cards sit at the bottom.
PLACES = {
    '640x480': 'item 28,24,80,92; counters 126,20,264,32; hearts 416,24,196,39; left 10,116,110,356; right 520,116,110,356; hint 504,435,96,23; lower 126,233,388,190; strip 380,428,220,36; upper 126,10,388,190;',
    '1280x960': 'item 45,39,129,148; counters 202,32,424,51; hearts 920,39,315,63; left 16,186,186,601; right 1078,186,186,601; hint 1040,875,160,36; lower 252,475,776,380; strip 890,865,310,54; upper 252,20,776,380;',
    '1280x720': 'item 194,29,96,111; counters 312,24,318,39; hearts 850,29,236,47; left 10,135,140,451; right 1130,135,140,451; hint 954,657,106,26; lower 349,359,582,285; strip 840,651,220,36; upper 349,15,582,285;',
    '1680x720': 'item 34,29,96,111; counters 152,24,318,39; hearts 1410,29,236,47; left 29,168,140,451; right 1511,168,140,451; hint 1540,657,106,26; lower 549,359,582,285; strip 1040,651,220,36; upper 549,15,582,285;',
    '2560x720': 'item 34,29,96,111; counters 152,24,318,39; hearts 2290,29,236,47; left 29,168,140,451; right 2391,168,140,451; hint 2420,657,106,26; lower 989,359,582,285; strip 1480,651,220,36; upper 989,15,582,285;',
    '1280x1440': 'item 50,40,189,87; counters 268,58,424,51; hearts 920,52,315,63; left 45,1238,492,186; right 563,1238,672,186; hint 1040,1388,160,36; lower 252,976,776,380; strip 890,1366,310,54; upper 252,20,776,380;',
}
PICTURES = {'': (0, 0), ' with square pixels': (1, 0), ' with whole steps': (0, 1)}
FIRST, EACH = 215, 4  # the step of the first question, when the room is there, and the steps for one


def play(given, folder, touch, sizes):
    """What the game says to each question, in their order: how many rules, how many wrong, these, whether the hearts stand above the picture (with usual
    buttons), and the places of everything."""
    folder.mkdir(parents=True)
    lines, pulls, step = ['2 play 0', '16 floor 1'], [], FIRST
    for size in sizes:
        pulls.append(f'{step}:{size}')
        for square, whole in PICTURES.values():
            lines += [f'{step} set global NovaSquarePixels {square}', f'{step} set global NovaIntegerScale {whole}', f'{step + EACH - 2} call NovaShape_Check']
            step += EACH
    (folder / 'nova-stage.txt').write_text('\n'.join(lines) + '\n')
    (folder / 'options.ini').write_text('[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', sizes[0], '--steps', str(step),
            '--pull', ','.join(pulls), *(['--touch', touch] if touch else []), given.original]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=1800)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    answers, wrong, above, places = [], [], [], ''
    for line in done.stdout.splitlines():
        counted = re.match(r'\[shape\] (\d+) rules, (\d+) wrong', line)
        if counted:
            answers.append((*map(int, counted.groups()), wrong, above[0], places))
            wrong, above = [], []
        elif line.startswith('[check]'):
            wrong.append(line[8:])
        elif line.startswith('[shape]'):
            above.append(': raised 1,' in line)
        elif line.startswith('[places]'):
            places = line[9:]
    if len(answers) != len(sizes) * len(PICTURES):
        sys.exit(f'{len(answers)} answers to {len(sizes) * len(PICTURES)} questions, see the log')
    return answers


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--size', help='only this one')
    words.add_argument('--keep', help='a new folder for the logs')
    given = words.parse_args()
    shapes, asked, mistakes = {touch: sizes.split() for touch, sizes in SHAPES.items()}, 0, 0
    if given.size:
        size, _, touch = given.size.partition(':')
        shapes = {touch or None: [size]}
    with tempfile.TemporaryDirectory() as passing:
        for touch, sizes in shapes.items():
            answers = iter(play(given, Path(given.keep or passing) / (touch or 'none').replace(':', '-'), touch, sizes))
            for size in sizes:
                for picture in PICTURES:
                    rules, wrong, told, above, places = next(answers)
                    if not picture and above != (size in ABOVE) and size in ' '.join(SHAPES.values()).split():
                        told.append(f'hearts and counters {"stand" if above else "do not stand"} above the picture')
                    if not picture and not touch and places != PLACES.get(size, places):
                        told.append(f'things have moved: {places}')
                    wrong = max(wrong, len(told))
                    asked, mistakes = asked + rules, mistakes + wrong
                    for text in told:
                        print(f'{size}{" --touch " + touch if touch else ""}{picture}: {text}')
    print(f'{sum(map(len, shapes.values()))} shapes, {asked} rules, {mistakes} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
