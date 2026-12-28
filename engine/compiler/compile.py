#!/usr/bin/env python3
"""Turns the scripts of the game into C++. docs/COMPILER.md describes how.

  compile.py --scripts FOLDER --names FILE --out FOLDER [--texts FILE] [--additions FILE] [--leave-out PATTERN …] [--lenient] [--check-kinds]
"""
import argparse
import gc
import json
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).absolute().parents[1] / 'tools'))  # for gml.py and additions.py

import effects  # noqa: E402
import inference
import library
import output
import program as program_
import source
import texts
from locals import find_unsure
from names import Names
from parts import UNDEFINED, depend
from words import Words


# Input and XZip by other authors. They are not in game/, apart from Input's settings, so the interpreter runs them out of the game file.
LIBRARIES = ['input_*', '__input_*', 'xzip_*', 'file_list', 'file_move', 'filename_is_dir']


def analyse(scripts, names, trouble, words=None):
    """Everything that the compiler finds out about the scripts of a folder."""
    program = program_.Program(source.read(scripts, names, trouble), names, library.read(), trouble, words)
    for function in program.every:
        find_unsure(function)
        if function.reaches_end:
            depend(function.answer, UNDEFINED)
    inference.Inference(program).run()
    program.report_missing()
    effects.look_at_functions(program)
    return program


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--scripts', type=Path, required=True, help='the folder with the texts, in one of the two layouts of source.py')
    parser.add_argument('--names', type=Path, required=True, help="the names of the original's assets, from tools/asset_names.py")
    parser.add_argument('--texts', type=Path, help='the numbers of the words of the game, from compiler/texts.py. Without it they come from the folder text/en of the scripts')
    parser.add_argument('--additions', type=Path, help='additions.txt, with the assets that come behind those of the original')
    parser.add_argument('--out', type=Path, required=True, help='the folder for the C++ files')
    parser.add_argument('--leave-out', nargs='+', default=[], metavar='PATTERN', help='more scripts that stay in the game file, beside the two libraries')
    parser.add_argument('--check-kinds', action='store_true', help='the code looks at every value whether it is of a kind that the compiler expects there')
    parser.add_argument('--lenient', action='store_true', help='mistakes in the scripts are only reported')
    given = parser.parse_args()

    gc.disable()
    sys.setrecursionlimit(20000)
    troubles = []
    report = lambda place, why: troubles.append(f'{place}: {"warning" if given.lenient else "error"}: {why}')
    names = Names(json.loads(given.names.read_text(encoding='utf-8')), given.additions, LIBRARIES, given.leave_out)
    try:
        known = json.loads(given.texts.read_text(encoding='utf-8')) if given.texts else texts.number(texts.read(given.scripts / 'text/en')) if (given.scripts / 'text/en').is_dir() else None
    except texts.po.Mistake as mistake:
        sys.exit(str(mistake).replace(': ', ': error: ', 1))
    program = analyse(given.scripts, names, report, Words(known))
    if not troubles or given.lenient:
        units, written, numbers = output.write_all(program, given.out, report, given.check_kinds)
    for line in troubles:
        print(line, file=sys.stderr)
    if troubles and not given.lenient:
        return 1
    content = output.tables(program, units, written, numbers)
    for n, unit in enumerate(units):
        output.write(given.out / f'scripts_{n:02}.cpp', unit.text())
    output.write(given.out / 'tables.cpp', content)
    numbers.save()
    return 0


if __name__ == '__main__':
    sys.exit(main())
