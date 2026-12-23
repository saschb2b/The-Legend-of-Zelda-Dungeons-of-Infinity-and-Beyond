#!/usr/bin/env python3
"""Checks that a script may use every name, also one that means something else in C++ or in the headers that its C++ code includes.

  engine/tests/native_names.py [COMPILER] [--every-way]     COMPILER is one for C++ such as clang++, otherwise $CXX or c++

Needs a C++ compiler and nothing else. It calls everything in scripts like the words of the headers, those of C++ and the macros of the
compiler: arguments, local and static variables, those of instances, structs and the game, functions inside of others, and in turn
functions, constructors, enums and objects (with --every-way each name is each of them). C++ has to take all that without a warning.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ENGINE = Path(__file__).absolute().parents[1]
sys.path += [str(ENGINE / 'compiler'), str(ENGINE / 'tools')]

import compile as compiler  # noqa: E402
import cpp
import gml
import library
import output
from names import CONSTANTS, NOT_THERE, OWN, THINGS, Names

FLAGS = '-std=gnu++17 -fsyntax-only -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror'.split()
# Names that a script cannot give to anything.
OF_GAMEMAKER = {*library.read(), *CONSTANTS, *OWN, *NOT_THERE, *gml.KEYWORDS, *gml.WORDS,
                *'self other global true false undefined pointer_null argument argument_count'.split()}
# Some that the compiler itself makes, or that get the same name as another one if it does not take care.
MORE = '''a b one one_ owner_1 value_1 after_1 literal_1 literal_1_ test_12 case_12 run_Thing_1 new_Thing_1 made call recursion given Place_ Place__ value_
here_ int_ u__LINE__ timezone environ linux _P _B _Complex _stdcall isascii OVERFLOW DOMAIN'''.split()

# Every way to write something. NAME is the name, OTHER one that nobody else has.
BODY = '''
    var OTHER = abs(NAME) + floor(2.5) + random(3) + max(1, NAME, 3), text_1 = "a" + string(NAME), list_1 = [1, NAME, "b"], nothing_1;
    if (NAME > 2 && !is_string(NAME) || NAME == undefined) OTHER -= NAME; else OTHER *= 2;
    for (var i_1 = 0; i_1 < array_length(list_1); i_1++) { list_1[i_1] = NAME; list_1[i_1] += 1; }
    repeat (2) { OTHER++; if (OTHER > 7) break; }
    while (OTHER < 5) OTHER += 1;
    switch (NAME) { case 1: OTHER = 2; break; case "x": OTHER = 3; break; default: OTHER = NaN; }
    var made_1 = {first_1: 1, second_1: NAME}, one_1 = new Thing_1(NAME), way_1 = method(self, function(a_1) { return a_1 + hp; });
    with (oLamp) { hp -= OTHER; x += 1; image_index = other.x; if (hp > infinity) instance_destroy(); }
    with (made_1) first_1 += second_1;
    try { if (made_1.first_1 > 5) throw "too much"; } catch (error_1) { OTHER = error_1; }
    global.count_1 = one_1.size_1 + way_1(2) + Colour_1.Red + oLamp.hp + oLamp.x + alarm[1];
    global.list_1[2] = NAME; global.list_1[OTHER div 2] -= 1; made_1.first_1 ??= 4;
    if (instance_exists(oLamp) && place_meeting(x, y, oLamp)) y = instance_nearest(x, y, oLamp).y;
    if (OTHER > 1) nothing_1 = point_distance(x, y, 1, 2);
    draw_sprite(sprite_index, 0, x, y); show_debug_message(text_1 + string(nothing_1 ?? "none") + string(-NAME) + string(~7) + string(int64(4)));
'''
ALWAYS = {'scripts/Things_1.gml': '''enum Colour_1 { Red, Green }
    function Thing_1(a_1) constructor { size_1 = a_1; first_1 = 0; second_1 = 0; }
    function Endless_1(a_1) { return a_1 > 5 ? Endless_1(a_1 - 1) : a_1; }''',
          'objects/oLamp/Create_0.gml': 'hp = 5; global.list_1 = []; global.count_1 = 0;'}


def variables(names):
    """Scripts in which variables of every sort have the names. Every fifth one also stands beside everything else."""
    for n, name in enumerate(names):
        yield f'''function Argument_{n}(NAME, last_1 = NAME) {{ {BODY if n % 5 == 0 else ''} NAME += last_1; return NAME; }}
            function Lent_{n}(NAME) {{ return NAME; }}
            function Local_{n}() {{ var NAME = hp; NAME = [NAME]; with (oLamp) hp += NAME[0]; return NAME; }}
            function Static_{n}() {{ static NAME = 5; NAME += 1; return NAME; }}
            function Member_{n}(who_1) {{
                NAME = 1; who_1.NAME = NAME + 1; who_1.NAME += 2; oLamp.NAME = 3; global.NAME = who_1.NAME; global.NAME++;
                var made_1 = {{NAME: 2, a_1: global.NAME}}; made_1.NAME[1] = 4; with (who_1) NAME = other.NAME; return made_1.NAME; }}
            function Holder_{n}() constructor {{ hp = 1; static NAME = function() {{ return 2; }}; who_1 = function(NAME) {{ return NAME + hp; }}; }}
            function Asks_{n}() {{ var made_1 = new Holder_{n}(); return made_1.NAME(1) + made_1.who_1(2); }}
            '''.replace('NAME', name)


def things(names, turn):
    """Scripts in which the names belong to a function, a constructor, an enum or an object of the game, and the names of the objects."""
    scripts, objects = [], []
    for n, name in enumerate(names):
        sort, next_name = (n + turn) % 4, names[n - 1]
        if sort == 0:
            scripts.append(f'''function {name}(a_1, b_1 = 1) {{ return a_1 > b_1 ? {name}(b_1, 2) : a_1; }}
                function Calls_{n}() {{ var way_2 = {name}; return way_2(1) + {name}(hp) + {name}(1, 2); }}''')
        elif sort == 1:
            scripts.append(f'''function {name}(a_1) constructor {{ size_1 = a_1; static Way_1 = function() {{ return size_1; }}; }}
                function Makes_{n}() {{ var last_1 = new {name}(1); return last_1.Way_1(); }}''')
        elif sort == 2:
            scripts.append(f'''enum {name} {{ {name} = 3, {next_name} }}
                function Enum_{n}(a_1) {{ hp = {name}.{name}; return a_1 == {name}.{next_name}; }}''')
        else:
            objects.append(name)
            scripts.append(f'''function Object_{n}() {{ with ({name}) hp -= 1; if (instance_exists({name})) {name}.hp = instance_nearest(x, y, {name});
                instance_create_layer(x, y, "Things", {name}, {{hp: 2}}); return {name}.x + {name}.hp + point_distance(x, y, {name}.hp, {name}.y); }}''')
    return scripts, objects


def write(scripts, objects, folder):
    """The C++ files for these scripts, and what the compiler complains about."""
    known = {kind: [] for kind in [*THINGS, 'audio_groups', 'scripts', 'start_codes']}
    known['objects'] = ['oLamp', *objects]
    texts = {f'scripts/Part_{n}.gml': '\n'.join(scripts[n::output.FILES]) for n in range(output.FILES)}
    for path, content in {**texts, **ALWAYS}.items():
        (folder / path).parent.mkdir(parents=True, exist_ok=True)
        (folder / path).write_text(content, encoding='utf-8')
    found = []
    report = lambda place, why: found.append(f'{place}: {why}')
    program = compiler.analyse(folder, Names(known, None, []), report)
    units, written, numbers = output.write_all(program, folder / 'out', report)
    contents = [unit.text() for unit in units] + [output.tables(program, units, written, numbers)]
    paths = [folder / f'out/part_{n:02}.cpp' for n in range(len(contents))]
    for path, content in zip(paths, contents):
        path.write_text(content, encoding='utf-8')
    return paths, found


def look(cxx, path):
    """What C++ says to a file."""
    run = subprocess.run([cxx, *FLAGS, f'-I{ENGINE}', str(path)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    return [line for line in run.stdout.splitlines() if ' error: ' in line] or ([run.stdout] if run.returncode else [])


def macros(cxx):
    run = subprocess.run([cxx, '-std=gnu++17', '-E', '-dM', f'-I{ENGINE}', '-x', 'c++', '-'], input='#include "compiler/direct.h"', stdout=subprocess.PIPE, text=True, check=True)
    return cpp.macros_in(run.stdout)


def main():
    cxx = next((word for word in sys.argv[1:] if word[0] != '-'), os.environ.get('CXX', 'c++'))
    if not shutil.which(cxx):
        print(f'left out: there is no C++ compiler {cxx}')
        return 0
    of_headers = set().union(*(re.findall(r'\b[A-Za-z_]\w*', text) for text in cpp.headers().values()))
    of_compiler = sorted(macros(cxx) - of_headers)
    of_compiler = [name for name in of_compiler if name[:2] != '__'] + [name for name in of_compiler if name[:2] == '__'][::20]  # those are all alike
    names = sorted({*of_headers, *of_compiler, *cpp.KEYWORDS, *MORE} - OF_GAMEMAKER - {'hp', 'oLamp'})
    turns = range(4 if '--every-way' in sys.argv else 1)
    programs = {'variables': (list(variables(names)), []), **{f'things {turn + 1}': things(names, turn) for turn in turns}}
    bad = 0
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(min(3, os.cpu_count() or 1)) as pool:
        # A word that the compiler writes on its own must not be free: C++ would take a function that a script calls like that.
        paths, found = write([f'function Every_1(hp_1) {{ {BODY} }}'.replace('NAME', 'hp_1')], [], Path(folder) / 'usual')
        words = set().union(*(cpp.words_in(re.sub(r'^#.*', '', path.read_text(encoding='utf-8'), flags=re.M), True) for path in paths[:-1]))
        words -= {*re.findall(r'\w+', BODY + ''.join(ALWAYS.values())), *'lamp oLamp_hp other_x c d'.split()}
        found += [f'the compiler writes a word that a script can have for something else: {word}' for word in sorted(words)
                  if cpp.free_name(word) == word and not re.search(r'_\d(_\w*)?$', word)]
        for what, (scripts, objects) in programs.items():
            paths, complaints = write(scripts, objects, Path(folder) / what)
            found += complaints + [line for lines in pool.map(look, [cxx] * len(paths), paths) for line in lines]
    for line in found[:40]:
        print(line[:400])
    print(f'{len(names)} names, {len(found)} complaints')
    return bool(found)


if __name__ == '__main__':
    sys.exit(main())
