#!/usr/bin/env python3
"""Compares what the compiler reads out of the scripts with the bytecode that GameMaker has made of the same scripts.

  engine/tests/native_bytecode.py GAME_FILE SCRIPTS NAMES.json [--leave-out PATTERN …] [--show N]

Every function becomes a list of steps, once from the parts of compiler/parts.py and once from the instructions in the game file: the
constants, the variables that are read and set, the calls and the operators, in the order in which they come. So this finds names,
numbers and orders that the compiler gets wrong, also in code that no recording reaches. Jumps, conversions, copies on the stack and the
numbers that stand for `self`, `other` and the like (OWNERS) do not count.
"""
import argparse
import json
import re
import sys
from pathlib import Path

ENGINE = Path(__file__).absolute().parents[1]
sys.path += [str(ENGINE / 'tools'), str(ENGINE / 'compiler')]

import bytecode  # noqa: E402
import expressions
import library
import program as program_
import reader
import source
from gamefile import GameFile
from names import Names
from parts import UNDEFINED, Function, Part

OWNERS = {-1, -2, -5, -6, -7, -9, -15, -16}
OPERATORS = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/', 'rem': 'div', 'mod': '%', 'and': '&', 'or': '|', 'xor': '^', 'shl': '<<', 'shr': '>>', 'neg': 'neg'}
ASSETS = {0: 'kObject', 1: 'kSprite', 2: 'kSound', 3: 'kRoom', 4: 'kPath', 6: 'kFont', 8: 'kShader', 9: 'kSequence', 13: 'kTileset', 14: 'kInstance'}
UNSEEN = {'@@This@@', '@@Other@@', '@@try_unhook@@', '@@finish_catch@@'}
GETTERS = {'struct_get', 'struct_get_from_hash'}
ENDLESS = float('inf')


class Inner:
    """A function that is made inside of another one. All of them are equal, their own steps are compared later."""

    def __init__(self, what): self.what = what
    def __eq__(self, other): return isinstance(other, Inner)
    def __hash__(self): return 0
    def __repr__(self): return 'a function'


def number(value): return [] if value in OWNERS else [('number', float(value) if value == value else 'NaN')]
def plain(name): return name.removeprefix('gml_Script_').split('@')[0] if not name.startswith('@@') else name


class GameSteps:
    """The steps of a piece of code in the game file."""

    def __init__(self, path):
        self.code = bytecode.Bytecode(GameFile(path))
        self.numbers = {code['name']: n for n, code in enumerate(self.code.codes)}
        self.ends = {}  # of the functions inside of others: a jump around it stands before each

    def of(self, name):
        code = self.code.codes[self.numbers[name]]
        at, end = code['start'] + code['offset'], code['start'] + code['size']
        inside = {c['start'] + c['offset'] for c in self.code.codes if c['start'] == code['start'] and c['offset'] > code['offset']}
        steps, before, end = [], None, self.ends.get(at, end)
        while at < end:
            if at in inside and before and before.name == 'b':
                self.ends[at] = at = before.target
                before = None
                continue
            before = self.code.one(at)
            at += before.size
            if before.name == 'call' and before.value == '@@try_hook@@':
                steps[-2:] = [('try',)]  # where the `catch` block and what follows it begin
            elif before.name == 'neg' and steps[-1:] == [('number', ENDLESS)]:
                steps[-1:] = number(-ENDLESS)
            else:
                steps += self.step(before)
        return steps

    def step(self, i):
        name, value = i.name, i.value
        if name in OPERATORS: return [('operator', OPERATORS[name])]
        if name == 'not': return [('operator', '!' if i.a == 'b' else '~')]
        if name == 'cmp': return [('operator', bytecode.COMPARE[i.compare])]
        if name in ('push', 'pushloc', 'pushglb', 'pushbltn', 'pushi', 'pop'):
            if name == 'pop' and i.a == 'e': return []
            if name == 'pop' or i.a == 'v':
                scope, variable = value.split('.', 1)
                if variable[:4] == '$$$$': return []  # keeps the answer while `return` leaves a loop
                if variable.startswith('___struct___'): variable = '___struct___'
                if variable in ('infinity', 'NaN'): return number(float(variable))
                is_shared = scope in ('local', 'global', 'static') and i.reference == 'normal'
                return [('set' if name == 'pop' else 'get', value if is_shared else variable)]
            if i.a == 's': return [('text', value)]
            if i.a == 'l': return [('int64', value)]
            if isinstance(value, str): return self.function(value[1:]) if value[0] == '&' else [('text', value[1:])]
            return number(value)
        if name == 'call':
            called = plain(value)
            return [] if called in UNSEEN else [('call', 'variable_struct_get' if called in GETTERS else called, i.number & 0xffff)]
        if name == 'callv': return [('call a value', i.number & 0xffff)]
        if name == 'ret': return [('return',)]
        if name == 'pushenv': return [('with',)]
        if name == 'break' and value.startswith('pushref'):
            if '&' in value: return self.function(value.split('&')[1])
            kind, at = map(int, value.split()[1].split(':'))
            return [('asset', ASSETS[kind], at)]
        if name == 'break' and value not in ('savearef', 'restorearef'): return [(value,)]
        return []

    def function(self, name):
        return [('function', Inner(name) if '@' in name or '___struct___' in name else plain(name))]


class ScriptSteps:
    """The steps of a function as the compiler has read it. `leaves` are the parts that a struct in curly braces gets as arguments."""

    def __init__(self, function, left_out, leaves=()):
        self.function, self.left_out, self.steps = function, left_out, []
        self.leaves = {id(leaf): n for n, leaf in enumerate(leaves)}

    def add(self, *step): self.steps.append(step)
    def each(self, parts): [self.part(part) for part in parts]
    def number(self, value): self.steps += number(value)

    def whole(self):
        function = self.function
        for argument in function.arguments:
            if argument.default:
                self.add('get', f'argument{argument.place}'), self.add('get', 'undefined'), self.add('operator', '==')
                self.part(argument.default), self.add('set', f'argument{argument.place}')
        if function.parent:
            self.part(function.parent)
        if function.first:
            self.add('isstaticok')
            for static, value in function.first:
                if value:
                    self.part(value), self.add('set', f'static.{static.name}')
            self.add('setstatic')
        declared = [n for n in function.node.parts[0] if n.kind == 'function' and n.parts[0]] if function.what == 'start' else []
        for statement in [*function.body.parts[0], None]:
            while declared and (not statement or declared[0].at < statement.at):
                self.declare(declared.pop(0))
            if statement:
                self.part(statement)
        return self.steps

    def declare(self, node):
        name, is_constructor = node.parts[0], node.parts[3]
        self.add('function', name)
        if is_constructor: self.add('call', '@@NullObject@@', 0)
        self.add('call', 'method', 2), self.add('set', name)

    def part(self, part):
        if id(part) in self.leaves:
            self.number(self.leaves[id(part)])
            return self.add('get', 'argument')
        getattr(self, f'do_{part.kind}')(part, *part.parts)

    # --- Constants
    def do_number(self, part, value, name):
        if name and name.startswith('audiogroup_') and value: return self.add('asset', 'kSound', int(value))
        self.number(value)

    def do_int64(self, part, value, name): self.add('int64', value)
    def do_bool(self, part, value): self.number(value)
    def do_text(self, part, value): self.add('text', value)
    def do_undefined(self, part): self.add('get', 'undefined')
    def do_null(self, part): self.add('get', 'pointer_null')
    def do_asset(self, part, asset): self.add('asset', asset.thing, asset.number)
    def do_function(self, part, function): self.add('function', Inner(function) if function.what == 'inside' else function.name)
    def do_outside(self, part, name): self.add('function', name)
    def do_builtin(self, part, name): self.add('function', name)
    def do_self(self, part, who): pass
    do_other = do_self
    def do_globals(self, part, who): self.add('call', '@@Global@@', 0)

    # --- Variables
    def do_argument_count(self, part): self.add('get', 'argument_count')
    def do_local(self, part, *_): self.variable(part, 'get')
    do_global = do_static = do_own = do_member = do_element = do_local

    def do_argument(self, part, index):
        name = re.match(r'argument\d+', self.function.text.text[part.at:part.at + 12])
        self.add('get', name[0]) if name else self.variable(part, 'get')

    def do_lenient(self, part, whom, name):
        self.add('text', name), self.part(whom), self.add('call', 'variable_struct_get', 2)

    def name_of(self, part):
        kind, parts = part.kind, part.parts
        if kind == 'local' and parts[0].place >= 0: return f'argument{parts[0].place}'
        return f'{kind}.{parts[0].name}' if kind in ('local', 'global', 'static') else parts[1].name if kind == 'own' else parts[1]

    def variable(self, part, what):
        """Reads or sets a variable. `what` is 'get' or 'set'."""
        kind, parts = part.kind, part.parts
        if kind == 'argument': return self.part(parts[0]), self.add(what, 'argument')
        if kind == 'element': return self.element(part, what)
        if kind in ('own', 'member', 'lenient') and parts[0]: self.part(parts[0])
        if kind == 'own' and len(parts) == 3: self.part(parts[2])
        self.add(what, self.name_of(part))

    def element(self, part, what):
        """a[i][j]: only the last step sets something, the others get the arrays inside."""
        places = []
        while part.kind == 'element':
            places.insert(0, part.parts[1])
            part = part.parts[0]
        if part.kind in ('local', 'global', 'static', 'member', 'own'):
            if part.kind == 'global': self.add('call', '@@Global@@', 0)
            elif part.kind in ('member', 'own') and part.parts[0]: self.part(part.parts[0])
            self.part(places.pop(0))
            self.add('get' if places else what, self.name_of(part).split('.')[-1])
        else:
            self.part(part)
        for n, place in enumerate(places, 1):
            self.part(place)
            self.add('pushac' if n < len(places) else 'pushaf' if what == 'get' else 'popaf')

    # --- Calls
    def given(self, arguments):
        """The arguments of a call from the last to the first, without those that the compiler has added."""
        given = [a for a in arguments if a is not UNDEFINED and id(a) not in self.left_out]
        self.each(given[::-1])
        return len(given)

    def do_call(self, part, function, arguments):
        self.add('call', function.name, self.given(arguments))

    def do_foreign(self, part, name, arguments): self.add('call', name, self.given(arguments))
    def do_library(self, part, function, arguments): self.add('call', function.name, self.given(arguments))

    def do_new(self, part, what, arguments):
        count = self.given(arguments)
        self.add('function', what.name) if isinstance(what, Function) else self.part(what)
        self.add('call', '@@NewGMLObject@@', count + 1)

    def do_run(self, part, what, on, arguments):
        is_call = on and on.kind in expressions.CALLS
        if on and not is_call: self.part(on)
        count = self.given(arguments)
        if is_call: self.part(on)
        self.add('get', self.name_of(what).split('.')[-1]) if on else self.part(what)
        self.add('call a value', count)

    def do_struct(self, part, members):
        """What is not constant in it goes as an argument to a function of its own that fills the struct."""
        leaves = [leaf for _, value in members for leaf in leaves_of(value)]
        self.each(leaves[::-1])
        self.add('function', Inner((part, leaves, self.function))), self.add('call', '@@NullObject@@', 0), self.add('call', 'method', 2)
        self.add('set', '___struct___'), self.add('call', '@@NewGMLObject@@', len(leaves) + 1)

    def members(self, struct):
        for name, value in struct.parts[0]:
            self.part(value), self.add('set', name)
        return self.steps

    def do_list(self, part, values): self.each(values[::-1]), self.add('call', '@@NewGMLArray@@', len(values))
    def do_method(self, part, function, owner): self.add('function', Inner(function)), self.add('call', 'method', 2)

    # --- Calculating
    def do_two(self, part, op, a, b): self.part(a), self.part(b), self.add('operator', op)
    do_compare = do_two
    def do_negate(self, part, a): self.part(a), self.add('operator', 'neg')
    def do_invert(self, part, a): self.part(a), self.add('operator', '~')
    def do_not(self, part, a): self.part(a), self.add('operator', '!')
    def do_both(self, part, a, b): self.chain(part), self.number(0)
    def do_either(self, part, a, b): self.chain(part), self.number(1)

    def chain(self, part):
        """a && b && c has one answer for all that is skipped, (a && b) && c has two."""
        a, b = part.parts
        self.chain(a) if a.kind == part.kind and not self.is_in_brackets(a, b) else self.part(a)
        self.part(b)

    def is_in_brackets(self, a, b):
        text = self.function.text.text
        end = len(text[:b.at].rstrip(' \t\r\n(!-~')[:-2].rstrip())  # behind `a`, in front of the operator
        if text[end - 1] != ')': return False
        begin, depth = end, 0
        while begin == end or depth:
            begin -= 1
            depth += {')': 1, '(': -1}.get(text[begin], 0)
        return begin < a.at

    def do_differ(self, part, a, b): self.do_two(part, '^', a, b)
    def do_otherwise(self, part, a, b): self.part(a), self.add('isnullish'), self.part(b)
    def do_choice(self, part, test, a, b): self.each([test, a, b])
    def do_step(self, part, op, before, target): self.do_change(part, op[0], target, Part('number', 1, None))

    # --- Statements
    def do_block(self, part, statements): self.each(statements)
    def do_do(self, part, call): self.part(call)
    def do_break(self, part): pass
    do_continue = do_break
    def do_while(self, part, test, body): self.part(test), self.part(body)
    def do_until(self, part, body, test): self.part(body), self.part(test)
    def do_set(self, part, target, value): self.part(value), self.variable(target, 'set')

    def do_change(self, part, op, target, value):
        self.variable(target, 'get')
        if op == '??': return self.add('isnullish'), self.part(value), self.variable(target, 'set')
        self.part(value), self.add('operator', op)
        # The owner and the place are still on the stack.
        if target.kind != 'element': self.add('set', self.name_of(target))
        else: self.add('popaf') if target.parts[0].kind == 'element' else self.add('set', self.name_of(target.parts[0]).split('.')[-1])

    def do_if(self, part, test, yes, no): self.each([test, yes] + [no] * bool(no))
    def do_for(self, part, start, test, step, body): self.each([one for one in (start, test or Part('number', 1, None), body, step) if one])

    def do_repeat(self, part, count, body):
        self.part(count), self.number(0), self.add('operator', '<=')
        self.part(body), self.number(1), self.add('operator', '-')

    def do_with(self, part, whom, body): self.part(whom), self.add('with'), self.part(body)

    def do_switch(self, part, value, cases):
        self.part(value)
        for case, _ in cases:
            if case: self.part(case), self.add('operator', '==')
        self.each([body for _, body in cases])

    def do_return(self, part, value):
        if value: self.part(value), self.add('return')

    def do_throw(self, part, value): self.part(value), self.add('call', '@@throw@@', 1)

    def do_try(self, part, body, local, handler):
        self.add('try'), self.part(body)
        if local: self.add('set', f'local.{local.name}')
        if handler: self.part(handler)


def leaves_of(value):
    """What is not constant in the value of a member. In arrays and structs GameMaker looks at each element."""
    if value.kind == 'list': return [leaf for v in value.parts[0] for leaf in leaves_of(v)]
    if value.kind == 'struct': return [leaf for _, v in value.parts[0] for leaf in leaves_of(v)]
    if value.kind == 'number': return [value] if value.parts[1] is None and str(value.parts[0])[0] == '-' else []
    return [] if value.kind in ('bool', 'text', 'asset', 'method') else [value]


def difference(ours, theirs):
    """The place of the first step that differs, None if there is none. GameMaker works out some constants like 1 / 3 itself."""
    ours = list(ours)
    for n, step in enumerate(theirs):
        if ours[n:n + 1] == [step]: continue
        a, b, op = (ours[n:n + 3] + [('',)] * 3)[:3]
        if a[0] == b[0] == step[0] == 'number' and op[0] == 'operator' and step[1] in (a[1] + b[1], a[1] - b[1], a[1] * b[1], a[1] / (b[1] or 1)):
            ours[n:n + 3] = [step]
            continue
        return n, ours
    return None if len(ours) == len(theirs) else (len(theirs), ours)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game', type=Path)
    parser.add_argument('scripts', type=Path)
    parser.add_argument('names', type=Path)
    parser.add_argument('--leave-out', nargs='+', default=[], metavar='PATTERN')
    parser.add_argument('--show', type=int, default=10)
    given = parser.parse_args()
    sys.setrecursionlimit(20000)

    left_out = {}  # the arguments that the compiler adds to calls
    add = reader.Reader.left_out
    def note(self, callee, place):
        part = add(self, callee, place)
        return left_out.setdefault(id(part), part)
    reader.Reader.left_out = note

    names = Names(json.loads(given.names.read_text(encoding='utf-8')), None, (), given.leave_out)
    report = lambda place, why: None
    program = program_.Program(source.read(given.scripts, names, report), names, library.read(), report)
    game = GameSteps(given.game)
    work = [(function, function.text.code if function.what != 'script' else f'gml_Script_{function.name}') for function in program.every if function.what != 'inside']
    equal = wrong = 0
    for what, name in work:  # it grows
        if name not in game.numbers:
            print(f'{name} is not in the game file')
            wrong += 1
            continue
        if isinstance(what, Function):
            place, ours = what.place, ScriptSteps(what, left_out).whole()
        else:
            struct, leaves, function = what
            place, ours = function.text.place(struct), ScriptSteps(function, left_out, leaves).members(struct)
        theirs = game.of(name)
        for a, b in zip(ours, theirs):
            if a[0] == b[0] == 'function' and a == b and isinstance(a[1], Inner):
                work.append((a[1].what, b[1].what))
        found = difference(ours, theirs)
        equal, wrong = equal + (not found), wrong + bool(found)
        if found and wrong <= given.show:
            at, ours = found
            show = lambda steps: ' '.join('(' + ' '.join(map(str, step)) + ')' for step in steps[max(0, at - 4):at + 4])
            print(f'{place} {name}\n  the compiler:  {show(ours)}\n  the game file: {show(theirs)}')
    print(f'{equal} pieces of code are equal, {wrong} are not')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
