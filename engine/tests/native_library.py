#!/usr/bin/env python3
"""Compares what the compiler knows about the library with the library itself: its functions and how many arguments they take, GameMaker's
own variables and which of them can be changed, and whether tests/native_direct.cpp tries every way of compiler/direct.h.

  engine/tests/native_library.py
"""
import re
import sys
from pathlib import Path

ENGINE = Path(__file__).absolute().parents[1]
sys.path[:0] = [str(ENGINE / 'compiler'), str(ENGINE / 'tools')]

import library  # noqa: E402
from names import NOT_THERE, OWN

TABLE = re.compile(r'const (Function|Variable|PlainField) \w+\[\] = \{(.*?)\};\n', re.DOTALL)
FUNCTION = re.compile(r'\{"(\w+)", (\w+), (\w+), ')
VARIABLE = re.compile(r'\{"(\w+)", ([\w<>:&]+|nullptr), ([^{}]+)\}')


def tables():
    """The functions as {name: (least, most)} and the variables as {name: whether scripts can change it}."""
    functions, variables = {}, {}
    for path in [ENGINE / 'script/variables.cpp', *sorted((ENGINE / 'library').glob('*.cpp'))]:
        for kind, content in TABLE.findall(path.read_text(encoding='utf-8')):
            if kind == 'Function':
                functions.update((name, (int(least), 0x7FFF if most == 'kAnyNumber' else int(most))) for name, least, most in FUNCTION.findall(content))
                continue
            for name, first, rest in VARIABLE.findall(content):
                can_write = ', false' not in rest if kind == 'PlainField' else rest != 'nullptr'
                variables[name] = variables.get(name, False) or can_write
    return functions, variables


def main():
    wrong = []
    functions, variables = tables()
    known = {name: (f.least, f.most) for name, f in library.read().items() if name == f.name}
    for name in sorted({*functions, *known}):
        if functions.get(name) != known.get(name):
            wrong.append(f'{name} takes {functions.get(name, "nothing, it is not there")}, in library.txt {known.get(name, "it is missing")}')
    for name in sorted({*variables, *OWN}):
        if name not in OWN or variables.get(name) != bool(OWN[name].write):
            wrong.append(f'variable {name}: in the library {variables.get(name, "missing")}, in names.py {bool(OWN[name].write) if name in OWN else "missing"} (whether it can be changed)')
    wrong += [f'names.py says that there is no variable {name}' for name in sorted(NOT_THERE & {*variables})]
    test = (ENGINE / 'tests/native_direct.cpp').read_text(encoding='utf-8')
    tried = {(name, given.count(', ')) for name, given in re.findall(r'both\.run\("(\w+)", (.*)\);', test)}
    ways = [(name, len(way.types)) for name, function in library.read().items() for way in function.ways]
    wrong += [f'tests/native_direct.cpp does not try {name} with {count} arguments' for name, count in ways if (name, count) not in tried]
    print('\n'.join([*wrong, f'{len(functions)} functions, {len(variables)} variables, {len(ways)} short ways, {len(wrong)} mistakes']))
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
