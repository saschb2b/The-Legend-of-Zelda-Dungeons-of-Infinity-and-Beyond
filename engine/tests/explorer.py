#!/usr/bin/env python3
"""A few minutes now and a few more tomorrow. Run with the same three arguments as stairs.py."""
import argparse
import tempfile
from pathlib import Path

from stairs import CONFIRM, DOWN, SELECT, UP, Player


def press(at, *buttons):
    return [(at + 15 * i, button, at + 15 * i + 4) for i, button in enumerate(buttons)]


def check(lines, *wanted):
    seen = [line for line in lines if line.startswith(('[state]', '[stage]', 'Adventure:'))]
    for word in wanted:
        assert any(word in line for line in seen), (word, seen[-20:])


def run(given):
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        # Come through the menus. Left from Hero's Path must keep the same challenges.
        said = one.play(['2 menu', '135 state', '510 state', '520 get global NovaExplorer'],
                        press(60, CONFIRM, UP, 14) + press(155, DOWN, CONFIRM), steps=530)
        check(said, 'menu setup row 2', '520 global NovaExplorer 1')
        print('Left from Hero’s Path begins Explorer’s Path.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--view', action='store_true')
    run(parser.parse_args())
