"""Writes the C++ files: the functions, with what each file has to declare before them, and the tables of everything there is."""
import json
import zlib

import functions
from cpp import MEMBERS, Code, free_name, maybe_macros, new_name, number, text, words_in, wrapped
from kinds import BOOL, INT64, REAL, UNDEFINED
from library import RUNS
from names import CONSTANTS
from source import EVENTS

FILES = 24
HEAD = '// Made by engine/compiler from the scripts of the game. Every function names its file and line there: change it there and not here.\n'


class Numbers:
    """The numbers that stand for names in the C++ code, and the file that each text goes to. They stay the same from one run to the next,
    so that only those files are compiled again that a change concerns."""
    KINDS = 'names', 'globals', 'own', 'library', 'functions'

    def __init__(self, path):
        known = json.loads(path.read_text(encoding='utf-8')) if path.exists() else {}
        self.path = path
        self.lists = {kind: known.get(kind, []) for kind in self.KINDS}
        self.places = {kind: {name: n for n, name in enumerate(self.lists[kind])} for kind in self.KINDS}
        self.files = known.get('files', {})

    def of(self, kind, name):
        places = self.places[kind]
        if name not in places:
            places[name] = len(places)
            self.lists[kind].append(name)
        return places[name]

    def share_out(self, texts):
        """Which texts go to which file: new ones to the smallest."""
        self.files = {t.shown: self.files[t.shown] for t in texts if t.shown in self.files}
        sizes = [0] * FILES
        for t in texts:
            if t.shown in self.files:
                sizes[self.files[t.shown]] += len(t.text)
        for t in sorted(texts, key=lambda t: -len(t.text)):
            if t.shown not in self.files:
                smallest = sizes.index(min(sizes))
                self.files[t.shown] = smallest
                sizes[smallest] += len(t.text)

    def save(self):
        write(self.path, json.dumps({**self.lists, 'files': self.files}, indent=0, ensure_ascii=False))


class Unit:
    """One C++ file: its functions, and the names from elsewhere that they use."""

    def __init__(self, numbers, named, trouble, checks_kinds):
        self.numbers, self.named, self.trouble, self.checks_kinds = numbers, named, trouble, checks_kinds
        self.assets, self.constants, self.enums, self.globals = {}, {}, {}, {}
        self.used = {'own': {}, 'code': {}, 'library': {}}
        self.wrappers, self.called, self.constructed = {}, {}, {}
        self.lines = []

    # --- What the functions ask for ---------------------------------------------------------------------------------------------------
    def asset(self, asset):
        self.assets[asset.name] = asset
        return free_name(asset.name)

    def constant(self, name, value):
        code = number(value)
        if code.text[-3:] in ('NaN', 'ity'):
            return code
        self.constants[free_name(name)] = code
        return Code(free_name(name), code.type)

    def enum(self, enum, member, value):
        self.enums.setdefault(free_name(enum), {})[free_name(member, MEMBERS)] = value
        return f'{free_name(enum)}::{free_name(member, MEMBERS)}'

    def global_(self, name):
        number, shown = self.numbers.of('globals', name), free_name(name, MEMBERS)
        while self.globals.setdefault(shown, number) != number:
            shown += '_'
        return f'global.{shown}'

    def numbered(self, space, kind, name, shown):
        self.used[space][shown] = self.numbers.of(kind, name)
        return f'{space}::{shown}'

    def own(self, name): return self.numbered('own', 'own', name, free_name(name, MEMBERS))
    def library(self, name): return self.numbered('library', 'library', name, free_name(name, MEMBERS))
    def number(self, function): return self.numbered('code', 'functions', function.cname, function.cname)
    def foreign(self, name): return self.numbered('code', 'functions', name, free_name(name, MEMBERS))
    def name(self, member): return self.numbers.of('names', member)

    def call(self, function):
        self.called[function.cname] = function
        return function.cname

    def construct(self, function):
        self.constructed[function.cname] = function
        self.number(function)
        self.call(function)
        return f'new_{function.cname}'

    def library_call(self, function, count):
        """The name of the function through which the library's is called, and the type of its answer."""
        name = free_name(function.name)
        type = {REAL: 'double', BOOL: 'bool', INT64: 'int64_t', UNDEFINED: 'void'}.get(function.kinds, 'Value')
        self.library(function.name)
        self.wrappers[name, count] = function, type
        return name, type

    # --- The file -------------------------------------------------------------------------------------------------------------------
    def add(self, function):
        self.lines += functions.write(self, function) + functions.adapter(function, self.checks_kinds) + ['']

    def text(self):
        lines = ['namespace beyond::game {', 'using namespace native;', '']
        lines += [f'constexpr Asset {free_name(name)}{{Thing::{asset.thing}, {asset.number}}};' for name, asset in sorted(self.assets.items())]
        lines += [f'constexpr {code.type} {name} = {code.text};' for name, code in sorted(self.constants.items())]
        for enum, members in sorted(self.enums.items()):
            lines += wrapped(f'namespace {enum} {{ constexpr int64_t {", ".join(f"{m} = {v}" for m, v in members.items())}; }}')
        for space, used in self.used.items():
            if used:
                lines += wrapped(f'namespace {space} {{ constexpr int {", ".join(f"{name} = {n}" for name, n in sorted(used.items()))}; }}')
        if self.globals:
            lines += wrapped(f'static constexpr struct {{ Global {", ".join(f"{name}{{{n}}}" for name, n in sorted(self.globals.items()))}; }} global{{}};')
        lines.append('')
        for (name, count), (function, type) in sorted(self.wrappers.items()):
            lines.append(wrapper(name, count, function, type, self.named, self.checks_kinds))
        lines.append('')
        lines += [f'{functions.head(f)};' for _, f in sorted(self.called.items())]
        for function in self.constructed.values():
            lines += functions.constructor(function)
        lines += ['', *self.lines, '}  // namespace beyond::game', '']
        code = '\n'.join(lines)
        head = [HEAD + '#include "compiler/direct.h"', '', *(f'#undef {word}' for word in sorted(maybe_macros(words_in(code)))), '']
        return '\n'.join(head) + '\n' + code


def wrapper(name, count, function, type, named, checks_kinds):
    """The function through which the C++ code calls one of the library."""
    letters = [new_name(chr(ord('a') + i) if i < 26 else f'a{i}', named) for i in range(count)]
    who = ['self', 'other'][:2 if function.effect == RUNS else 1] if function.looks_at_self else []
    both = [who[0], who[-1]] if who else []  # without scripts that could run nobody asks for `other`
    call = f'call_library({", ".join([f"library::{free_name(function.name, MEMBERS)}", *both, *letters])})'
    if checks_kinds and type != 'Value':
        call = f'expect({call}, {function.kinds}, {text(function.name)})'
    take = {'double': 'number_in', 'bool': 'truth_in', 'int64_t': 'whole_in'}.get(type)
    answer = call if type == 'void' else f'return {take}({call})' if take else f'return {call}'
    return f'static {type} {name}({", ".join([f"Struct& {one}" for one in who] + [f"Lent {letter}" for letter in letters])}) {{ {answer}; }}'


# --- Everything together ---------------------------------------------------------------------------------------------------------------


def write_all(program, folder, trouble, checks_kinds=False):
    folder.mkdir(parents=True, exist_ok=True)
    named = {free_name(name) for name in (*program.names.assets, *program.enums, *CONSTANTS)}
    functions.prepare(program, named)
    numbers = Numbers(folder / 'numbers.json')
    numbers.share_out(program.texts)
    units = [Unit(numbers, named, trouble, checks_kinds) for _ in range(FILES)]
    written = [function for function in program.every if is_there(function)]
    for function in written:
        numbers.of('functions', function.cname)
        units[numbers.files[function.text.shown]].add(function)
    return units, written, numbers


def is_there(function):
    """Most files of scripts hold nothing but functions: then there is no start code."""
    return function.what != 'start' or bool(function.body.parts[0])


def tables(program, units, written, numbers, words=None):
    """The tables of script/native_code.h."""
    names = program.names
    lines = [HEAD + '#include "compiler/direct.h"', '#include "script/native_code.h"', '', 'namespace beyond {', '', 'namespace game {']
    lines += [f'Value run_{f.cname}(Call&);' for f in written]
    lines += ['}  // namespace game', '', 'namespace {', '']
    by_name, statics, rows = {f.cname: f for f in written}, [], []
    for name in numbers.lists['functions']:
        function = by_name.get(name)
        if not function:
            rows.append(f'{{NativeFunction::{"kForeign" if name in names.left_out else "kGone"}, {text(name)}, nullptr}}')
            continue
        kind = {'script': 'kScript', 'inside': 'kInside'}.get(function.what, 'kCode')
        shown = function.name if kind == 'kScript' else function.text.code if kind == 'kCode' else function.title
        parent = numbers.of('functions', function.parent.parts[0].cname) if function.parent else -1
        more = f', {len(statics)}, {len(function.statics)}, {parent}' if function.statics or parent >= 0 else ''
        rows.append(f'{{NativeFunction::{kind}, {text(shown)}, game::run_{name}{more}}}')
        statics += function.statics
    lines += table('NativeFunction', 'functions', rows)
    lines += table('char* const', 'statics', map(text, statics))
    for kind in ('library', 'names', 'globals', 'own'):
        lines += table('char* const', kind, map(text, numbers.lists[kind]))
    lines += table('NativeEvent', 'events', [event_row(f, numbers) for f in written if f.what == 'event'])
    lines += table('char* const', 'start_codes', map(text, start_codes(program, written)))
    assets = {asset.name: asset for unit in units for asset in unit.assets.values() if asset.thing != 'kInstance'}
    in_order = sorted(assets.values(), key=lambda asset: (asset.thing, asset.number))
    lines += table('NativeAsset', 'assets', [f'{{Thing::{asset.thing}, {asset.number}, {text(asset.name)}}}' for asset in in_order])
    lines += ['}  // namespace', '']
    # A packed game uses the numbers of this build. Even the same scripts can have other numbers after an edit.
    rules = zlib.crc32('\n'.join(lines).encode())
    # Text keys are numbered in the order they appear.
    rules = zlib.crc32(json.dumps(words).encode(), rules)
    for script in program.texts:
        rules = zlib.crc32(script.text.encode() + b'\0', rules)
    lines += [f'const NativeCode game_scripts = {{functions, statics, library, names, globals, own, events, start_codes, assets, start_direct, 0x{rules:08x}u}};', '']
    lines += ['}  // namespace beyond', '']
    return '\n'.join(lines), f'{rules:08x}'


def table(type, name, rows):
    rows = list(rows)
    if not rows:
        return [f'const Table<{type.replace(" const", "") if "*" not in type else "const char*"}> {name};', '']
    lines, line = [f'const {type} {name}[] = {{'], '   '
    for row in rows:
        if len(line) + len(row) > 146:
            lines.append(line)
            line = '   '
        line += f' {row},'
    return lines + [line, '};', '']


def event_row(function, numbers):
    event, _, number = function.text.event.partition('_')
    other = text(number) if not number.isdigit() else 'nullptr'
    return f'{{{text(function.text.owner)}, {EVENTS[event]}, {number if number.isdigit() else 0}, {other}, {numbers.of("functions", function.cname)}}}'


def start_codes(program, written):
    """Those of the original stay where they are, new ones come behind them."""
    ours = {f.text.code: f for f in written if f.what == 'start' and f.text.what == 'script'}
    known, compiled = program.names.start_codes, {text.owner for text in program.texts if text.what == 'script'}
    stay = [code for name, code in known.items() if code in ours or name not in compiled and program.names.is_left_out(name)]
    return stay + [code for code in ours if code not in stay]


def write(path, content):
    """Leaves a file alone that has this content already, so that nothing is compiled again."""
    if not path.exists() or path.read_text(encoding='utf-8') != content:
        path.write_text(content, encoding='utf-8')
