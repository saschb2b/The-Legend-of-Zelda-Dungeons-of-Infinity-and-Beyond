#!/usr/bin/env python3
"""The main menu's first page in windows of every shape: main_menu.py PROGRAM PACK ORIGINAL [--size WxH[:TOUCH]] [--all]

Name, rows, card, hints and hero are measured in each of SHAPES (tools/stage/scripts/NovaHomeCheck.gml), with the usual card and with the higher one:
nothing lies on something else or on a button of the glass, all of it can be seen, and a finger meets each row. Somebody pulls the window from one shape
to the next, so there is one game for each kind of glass, and another one for a player who has the D-pad on the right. --all writes a line for every
shape, also where nothing is wrong.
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
    None: '640x480 1280x960 1280x1024 1200x1000 1080x1080 720x720 1280x1440 2560x2880 1080x1920 1080x2400 1440x960 2880x1920 1280x800 1920x1080 2560x1080 3840x1080 480x320 320x240 240x320',
    '3': '1080x1920 1080x2400 2400x1080 1920x1080',          # phones, upright and across,
    '3:0:141:0:102': '1170x2532', '3:141:0:141:63': '2532x1170',  # with a notch,
    '2': '1280x720 1334x750 1920x1200 2560x1600 2388x1668 1668x2388 2048x1536 1536x2048 2880x1920',  # small ones and tablets,
    '2.6': '2208x1840 1840x2208 2076x2152 1080x1080 1080x1200',  # some that unfold, and a half of a screen,
    '1.5': '1920x1200 1200x1920 1080x1080 1440x960 960x720', '1': '1280x800 1280x1440 1080x1080 1920x1080 1024x768 768x1024',  # and computers
}
FIRST, EACH = 150, 4  # the step of the first question, when the menu is there, and the steps for one


def play(given, folder, touch, sizes, swapped):
    """What the game says about each of them, and the mistakes before that."""
    folder.mkdir(parents=True)
    steps = [FIRST + EACH * i for i in range(len(sizes))]
    (folder / 'nova-stage.txt').write_text('\n'.join(['2 menu', *(f'{step + EACH - 1} call NovaHome_Check {higher}' for step in steps for higher in (0, 1))]) + '\n')
    (folder / 'options.ini').write_text('[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n' + ('[Controls]\r\nTouchLayout="swapped"\r\nTouchLayoutUpright="swapped"\r\n' if swapped else ''))
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '6', '--screen', sizes[0], '--steps', str(steps[-1] + EACH),
            '--pull', ','.join(f'{step}:{size}' for step, size in zip(steps, sizes)), *(['--touch', touch] if touch else []), given.original]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=900)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(done.stdout.splitlines()[-6:]))
    answers, wrong = [], []
    for line in done.stdout.splitlines():
        if line.startswith('[check]'):
            wrong.append(line[8:])
        elif line.startswith('[home]'):
            answers.append((line[7:], wrong))
            wrong = []
    if [answer.split(':')[0] for answer, _ in answers] != [size for size in sizes for _ in range(2)]:
        sys.exit(f'It has answered for {[answer.split(":")[0] for answer, _ in answers]} and not for {sizes}')
    return answers


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--size', help='only this one')
    words.add_argument('--all', action='store_true')
    given = words.parse_args()
    shapes, asked, mistakes = {touch: sizes.split() for touch, sizes in SHAPES.items()}, 0, 0
    if given.size:
        size, _, touch = given.size.partition(':')
        shapes = {touch or None: [size]}
    games = [(touch, sizes, swapped) for touch, sizes in shapes.items() for swapped in ([False, True] if touch else [False])]
    with tempfile.TemporaryDirectory() as passing:
        for touch, sizes, swapped in games:
            for answer, wrong in play(given, Path(passing) / f'{touch}-{swapped}'.replace(':', '-'), touch, sizes, swapped):
                asked, mistakes = asked + int(re.search(r': (\d+) rules', answer)[1]), mistakes + len(wrong)
                if given.all or wrong:
                    print(f'{"--touch " + touch if touch else "without buttons"}{", swapped" if swapped else ""}, {answer}')
                for text in wrong:
                    print('    ' + text)
    print(f'{sum(map(len, shapes.values()))} shapes, {asked} rules, {mistakes} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
