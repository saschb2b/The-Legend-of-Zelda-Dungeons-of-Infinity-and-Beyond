#!/usr/bin/env python3
"""A variable of a shader outside of its functions has a value where it is declared.

Otherwise it is whatever lay in the register where no branch sets it, and times 0 that is not always 0: black specks, other ones in every
run and only on some graphics chips. No compiler says so when a function further up sets it. GLSL ES 1.00 wants a constant there: some
chips refuse a shader where the value is another variable."""
import re
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
TYPE = r'(?:(?:low|medium|high)p )?(?:float|int|bool|[ib]?vec[234]|mat[234])\b'
DECLARED = re.compile(rf'\s*{TYPE}\s+([^{{]*);')
CONSTANT = re.compile(rf'\bconst {TYPE}\s+(\w+)')
KNOWN = {'float', 'int', 'bool', 'true', 'false', *(f'{kind}{size}' for kind in ('vec', 'ivec', 'bvec', 'mat') for size in (2, 3, 4))}


def parts(declared):
    """What stands between the commas, but not between those in brackets, as in vec3(0.0, 0.0, 1.0)."""
    return re.split(r',(?![^()]*\))', declared)


def check(text):
    """What is wrong in the shaders of a file, with their lines."""
    constants = KNOWN | set(CONSTANT.findall(text))
    for shader in re.finditer(r'R"\w*\((.*?)\)\w*"', text, re.S):
        depth = 0
        for number, line in enumerate(shader[1].splitlines(), text.count('\n', 0, shader.start(1)) + 1):
            code = line.split('//')[0]
            found = DECLARED.match(code) if depth == 0 else None
            for part in parts(found[1]) if found else []:
                name, _, value = (piece.strip() for piece in part.partition('='))
                if '(' in name:
                    continue  # a function that comes later
                if not value:
                    yield number, f'{name} has no value'
                elif set(re.findall(r'[A-Za-z_]\w*', value)) - constants:
                    yield number, f'{name} has a value that is no constant'
            depth += code.count('{') - code.count('}')


files = sorted(path for folder in ('app', 'draw', 'view') for path in (ENGINE / folder).glob('*') if path.suffix in ('.h', '.cpp'))
wrong = [f'{path.relative_to(ENGINE)}:{number}: {what}' for path in files for number, what in check(path.read_text(encoding='utf-8'))]
print(*wrong, f'{len(wrong)} variables of shaders do not have a constant value where they are declared', sep='\n')
sys.exit(bool(wrong))
