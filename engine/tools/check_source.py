#!/usr/bin/env python3
"""Looks for mistakes in the game's scripts that GameMaker only notices when the line runs, or never. The compiler stops at the same ones.

  check_source.py GAME_FOLDER [--original GAME_FILE] [--unused]

Reports names that nobody defines, variables that nobody sets, members that an enum lacks, functions that are there twice and calls with
too many arguments, each with its file and line. `--unused` adds the functions that nobody calls. The names of the original's pictures,
sounds, objects … are in GAME_FOLDER/names.json, or come from the original game file.
"""
import argparse
import json
import sys
from pathlib import Path

# First, because a tool beside this one is called kinds.py, too
sys.path.insert(0, str(Path(__file__).absolute().parents[1] / 'compiler'))

import asset_names  # noqa: E402
import compile as compiler
from gamefile import GameFile
from names import Names


def unused(program):
    """The functions that are neither called, nor used as a value, nor named by a text that asset_get_index may get to see."""
    called = set().union(*(function.calls for function in program.every))
    for function in program.every:
        if function.what == 'script' and function not in called and not function.is_value:
            if not any(f'"{function.name}"' in text.text for text in program.texts):
                yield function


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--original', type=Path)
    parser.add_argument('--unused', action='store_true')
    parser.add_argument('--functions', help=argparse.SUPPRESS)  # compiler/library.txt has taken its place
    given = parser.parse_args()

    known = asset_names.names_of(GameFile(given.original)) if given.original else json.loads((given.folder / 'names.json').read_text(encoding='utf-8'))
    additions = given.folder / 'additions.txt'
    troubles = []
    sys.setrecursionlimit(20000)
    program = compiler.analyse(given.folder, Names(known, additions if additions.exists() else None, compiler.LIBRARIES), lambda place, why: troubles.append(f'{place}: {why}'))
    for trouble in troubles:
        print(trouble)
    if given.unused:
        for function in unused(program):
            print(f'{function.place}: nobody calls {function.name}')
    print(f'{len(program.texts)} texts, {len(program.functions)} functions, {len(program.enums)} enums, {len(troubles)} mistakes')
    return bool(troubles)


if __name__ == '__main__':
    sys.exit(main())
