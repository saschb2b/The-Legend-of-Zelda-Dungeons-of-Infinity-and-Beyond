#!/usr/bin/env python3
"""No name in a script of the game may be in the way of another one, whichever scripts lie in the same C++ file.

  engine/tests/native_together.py [COMPILER]     COMPILER is one for C++ such as clang++, otherwise $CXX or c++

A build spreads the scripts over some files by their size and keeps each of them where it was. So an argument that is called like a constant of
GameMaker, `all`, can be right for weeks, until somebody builds in an empty folder, as every new clone and GitHub do. Here all scripts come
into one file, also those of the staging object (tools/stage.py). Needs a C++ compiler and nothing else."""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

from native_names import ENGINE, compiler, look, output

GAME = ENGINE.parent / 'game'


def place(lines, number):
    """The script that a line of the C++ code comes from. A comment before every function names it."""
    for line in reversed(lines[:number]):
        found = re.match(r'// (\S+\.gml:\d+)', line)
        if found:
            return f'game/{found[1]}, in the function that begins there'
    return 'the C++ file'


def main():
    cxx = next((word for word in sys.argv[1:] if word[0] != '-'), os.environ.get('CXX', 'c++'))
    if not shutil.which(cxx) or not GAME.is_dir():
        print(f'left out: there is no C++ compiler {cxx}' if GAME.is_dir() else 'left out: there is no folder game/ beside the engine')
        return 0
    with tempfile.TemporaryDirectory() as folder:
        staged, out = Path(folder, 'game'), Path(folder, 'out')
        subprocess.run([sys.executable, '-B', str(ENGINE / 'tools/stage.py'), str(GAME), folder], check=True)
        words = ['--scripts', staged, '--names', staged / 'names.json', '--additions', staged / 'additions.txt', '--out', out]
        with patch.object(output, 'FILES', 1), patch.object(sys, 'argv', ['compile.py', *map(str, words)]):
            if compiler.main():
                return 1
        code = out / 'scripts_00.cpp'
        lines, wrong = code.read_text(encoding='utf-8').splitlines(), look(cxx, code)
    for line in wrong:
        found = re.match(r'.*?:(\d+):\d+: error: (.*)', line)
        print(f'{place(lines, int(found[1]))}: {found[2]}' if found else line)
    print(f'{len(wrong)} names are in the way of others')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
