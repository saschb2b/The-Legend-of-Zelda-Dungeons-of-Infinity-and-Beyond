#!/usr/bin/env python3
"""The rules of the game count only with functions that give the same number on every chip.

  engine/tests/native_numbers.py

Needs nothing. + - * / and the square root are right to the last digit everywhere. A tangent, a power, a logarithm and std::hypot are not:
each system's C library rounds them in a way of its own. One digit is enough, and the same seed with the same buttons becomes another game
on a phone than on a PC. So neither the scripts nor the engine's own rules may ask for one of them. What only draws or sounds may.
"""
import re
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
sys.path.append(str(ENGINE / 'tools'))

import gml  # noqa: E402

# In scripts sin, cos and point_direction are the engine's own and not among these. In C++ those of the C library are.
OF_SCRIPTS = set('tan dtan arcsin arccos arctan arctan2 darcsin darccos darctan darctan2 exp ln log2 log10 logn power'.split())
OF_CPP = re.compile(r'(?<![\w.>:])(?:std::)?((?:a?(?:sin|cos|tan)h?|atan2|exp2?|expm1|log(?:2|10|1p)?|pow|cbrt|hypot|erfc?|[lt]gamma|fma)[fl]?)\s*\(')
NO_CODE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', re.S)

# Functions of scripts that only draw, or only play a sound.
FOR_EYES_AND_EARS = set('''NovaArcade_DrawScreen NovaArcade_FeelPlates NovaArcade_Loudness NovaArcade_PlayTune NovaArcadeFront_Follow NovaDraught_Blow
NovaFair_StepTower NovaFlight_Row NovaFlight_View NovaHDRPage_SunPart NovaItems_DrawHand NovaItems_DrawHero NovaList_Move NovaLoading_Follow
NovaMessage_DrawBox NovaOptions_DrawBars
NovaOptions_DrawModel NovaOptions_DrawOnStage NovaOptions_DrawScene NovaPlayers_Scroll NovaPrices_Draw NovaRemap_Draw NovaReturn_View
NovaSetup_DrawHeroes NovaStatus_Magic NovaTitle_Closer NovaTitle_DrawSparks NovaTitle_Swing NovaTitle_View NovaTouchPage_Glide NovaUI_Cursor
NovaVista_Raised'''.split())
NEVER_CALLED = {'dec_to_hex'}

# The parts of the engine that the rules are made of, and what their last digit does not matter to.
FOLDERS = 'compiler core library script world'.split()
FINE = {'core/format.cpp': 'the first guess at a number in a text, which is then corrected', 'library/hash.cpp': 'the table of MD5, of which 32 bits count',
        'library/numbers.cpp': 'the functions of the scripts themselves', 'library/page_way.cpp': 'how far a thumb pushes a page'}


def is_exact(call):
    """Two to the power of a whole number, which is right everywhere. `call` is what follows the word `power`."""
    depth = 0
    for i, token in enumerate(call):
        depth += {'(': 1, ')': -1}.get(token.op, 0)
        if token.op == '/' or token.kind == 'number' and token.value != int(token.value):
            return False
        if depth == 0:
            return i > 2 and call[1].value == 2 and call[2].op == ','
    return False


def in_script(text, name):
    """The lines of a script that ask for such a number, with the function in which they stand."""
    tokens, inside = gml.words(text, None, name), 'an event'
    for i, (token, after) in enumerate(zip(tokens, tokens[1:])):
        if token.op == 'function' and after.kind == 'name':
            inside = after.value
        elif token.kind == 'name' and token.value in OF_SCRIPTS and after.op == '(' and inside not in FOR_EYES_AND_EARS | NEVER_CALLED:
            if token.value != 'power' or not is_exact(tokens[i + 1:]):
                yield text.count('\n', 0, token.at) + 1, f'{token.value} in {inside}'


def in_cpp(text):
    code = NO_CODE.sub(lambda found: '\n' * found[0].count('\n'), text)
    for found in OF_CPP.finditer(code):
        yield code.count('\n', 0, found.start(1)) + 1, found[1]


def check():
    for path in sorted((ENGINE.parent / 'game').rglob('*.gml')):
        text = path.read_text(encoding='utf-8-sig')
        if any(word in text for word in OF_SCRIPTS):
            yield path, in_script(text, path.name)
    for path in sorted(path for folder in FOLDERS for path in (ENGINE / folder).iterdir() if path.suffix in ('.h', '.cpp')):
        if path.relative_to(ENGINE).as_posix() not in FINE:
            yield path, in_cpp(path.read_text(encoding='utf-8'))


# The test tries itself first.
assert [what for _, what in in_script('function A() { x = power(2, n - 1) + power(2, n / 3) + power(n, 2) + sin(n); } function B() { y = tan(1); }', '')] == \
    ['power in A', 'power in A', 'tan in B']
assert [*in_cpp('// tan(1)\nx = std::hypot(a, b) + own.log("exp(2)") + single::fma(1);\ny = powf(a, 2) + std::sqrt(a);')] == [(2, 'hypot'), (3, 'powf')]

wrong = [f'{path.relative_to(ENGINE.parent).as_posix()}:{line}: {what}' for path, found in check() for line, what in found]
print(*wrong, f'{len(wrong)} rules count with a number whose last digit is another one on another chip', sep='\n')
if wrong:
    print('sqrt, sqr, sin, cos, point_direction and lengthdir_x are the same everywhere, and in C++ std::sqrt and core/single.h.\n'
          'If a function of a script only draws or only plays a sound, name it in FOR_EYES_AND_EARS of this test.')
sys.exit(bool(wrong))
