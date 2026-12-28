#!/usr/bin/env python3
"""What the thumbs of NovaPilot did in a scene, for the sticks and buttons of a controller.

thumbs.py LOG [LAST]      the options for the program that do the same again, up to that step

    ../bin/look a --at 1:0 --film 250:900 --do "200 set global NovaThird 1" --do "250 auto stick 128 80 168 44 168 -40"
    ../bin/look b --at 1:0 --film 250:900 --do "200 set global NovaThird 1" -- $(engine/tools/thumbs.py build/scenes/a/log.txt)"""
import re
import sys
from pathlib import Path

BUTTONS = {'B': 0, 'A': 1, 'X': 2, 'Y': 3, 'L': 4, 'R': 5, 'ZR': 7, 'SELECT': 8, 'START': 9, 'STICK': 11, 'up': 12, 'down': 13, 'left': 14, 'right': 15}
HOLDS = 6  # ZL


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    text = Path(sys.argv[1]).read_text(errors='replace')
    last = int(sys.argv[2]) if len(sys.argv) > 2 else max([int(step) for step in re.findall(r'^\[\w+\] (\d+) ', text, re.M)] + [0]) + 1
    changes, keys = {axis: [] for axis in range(3)}, []
    for step, axis, value in re.findall(r'^\[stick\] (\d+) (\d) (-?[\d.]+)', text, re.M):
        changes[int(axis)].append((int(step), float(value)))
    pushes = [f'{step}:{axis}:{value:g}:{until}' for axis, all_of in changes.items()
              for (step, value), (until, _) in zip(all_of, all_of[1:] + [(last, 0)]) if value and until > step]
    held = {}
    for kind, step, names in re.findall(r'^\[(press|lock)\] (\d+) ?(.*)$', text, re.M):
        now = {HOLDS} if kind == 'lock' and names.strip() == '1' else {BUTTONS[name] for name in names.split('&') if name in BUTTONS} if kind == 'press' else set()
        ours = {button for button in held if (button == HOLDS) == (kind == 'lock')}
        for button in ours - now:
            keys.append(f'{held.pop(button)}:{button}:{step}')
        for button in now - ours:
            held[button] = int(step)
    keys += [f'{since}:{button}:{last}' for button, since in held.items()]
    print(*(['--sticks', ','.join(pushes)] if pushes else []), *(['--input', ','.join(keys)] if keys else []))


main()
