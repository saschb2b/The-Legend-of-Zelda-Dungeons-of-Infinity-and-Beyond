"""Turns the statements of a function into C++. functions.py puts the function around them."""
import re

import kinds
from cpp import NAME, SIGN, Code, as_double, free_name, wrapped
from effects import WRITES_LOCALS, WRITES_VARIABLES, may_fail, touches
from expressions import NUMBERS, Expressions, is_place
from locals import Assignment, Placing
from names import OWN
from parts import Function, Part, everything_in, parts_of

CHANGES = {'+': 'add_to', '-': 'subtract_from', '*': 'multiply_by', '/': 'divide_by'}
UNREAD = '[[maybe_unused]] '
FIRST = {'double': ' = 0', 'bool': ' = false', 'int64_t': ' = 0'}


class Statements(Expressions):
    def __init__(self, unit, function):
        super().__init__(unit, function)
        self.lines, self.depth = [], 1
        self.declared_at = set()  # the depths at which something was declared
        self.label = None         # where an error leads inside of `try`
        self.placing = Placing(function)
        self.used = names_of_others(function)
        for variable in (*function.locals.values(), *function.statics.values()):
            variable.cname = free_name(variable.name, used=self.used)
            self.used.add(variable.cname)

    # --- Lines ----------------------------------------------------------------------------------------------------------------------
    def add(self, line, declares=False):
        self.lines += wrapped('    ' * self.depth + line)
        if declares:
            self.declared_at.add(self.depth)

    def line_of(self, part):
        return self.function.text.line(part.at)

    def check_at(self, part):
        return f'TRY_CHECK({self.line_of(part)}, {self.label});' if self.label else f'CHECK({self.line_of(part)});'

    def flush(self):
        """What has to run before the next line."""
        for line in self.before:
            self.add(line, True)
        self.before = []

    def put(self, part, line, fails, declares=False):
        """A finished statement, with its line in the script."""
        self.flush()
        self.add(f'{line}  {self.check_at(part) if fails else f"// {self.line_of(part)}"}', declares)

    def open(self, line):
        self.add(line)
        self.depth += 1

    def middle(self, line):
        self.depth -= 1
        self.open(line)

    def close(self, line='}'):
        self.depth -= 1
        self.add(line)

    def uses(self, name, first):
        """Whether one of the lines from `first` on has this name."""
        return any(re.search(rf'\b{name}\b', line) for line in self.lines[first:])

    # --- Blocks and branches --------------------------------------------------------------------------------------------------------
    def statement(self, s):
        for local, is_read in self.placing.before.get(s, ()):
            self.declare(local, is_read)
        getattr(self, 'do_' + s.kind)(s)

    def declare(self, local, is_read):
        first = ' = Value::unset()' if local.is_unsure else FIRST.get(local.type, '')
        self.add(f'{"" if is_read else UNREAD}{local.type} {local.cname}{first};', True)

    def do_block(self, block):
        for s in block.parts[0]:
            self.statement(s)

    def do_if(self, s, test=None):
        """`if` with everything that follows as `else if`."""
        test = test or self.truth(s.parts[0])
        self.flush()
        self.open(self.condition(s, test) + ' {')
        self.do_block(s.parts[1])
        while s.parts[2]:
            inner = s.parts[2].parts[0]
            if len(inner) != 1 or inner[0].kind != 'if' or inner[0] in self.placing.before:
                self.middle('} else {')
                self.do_block(s.parts[2])
                break
            s = inner[0]
            test = self.truth(s.parts[0])
            if self.before:  # these lines need a block of their own
                self.middle('} else {')
                self.do_if(s, test)
                break
            self.middle(f'}} else {self.condition(s, test)} {{')
            self.do_block(s.parts[1])
        self.close()

    def condition(self, s, test):
        if not may_fail(s.parts[0]):
            return f'if ({test.text})'
        return f'TRY_IF({self.line_of(s)}, {self.label}, {test.text})' if self.label else f'IF({self.line_of(s)}, {test.text})'

    def do_switch(self, s):
        value, cases = s.parts
        labels = [case for case, _ in cases if case]
        test, names = self.switch_over(value, labels)
        head = f'switch ({test})'
        if any(map(may_fail, (value, *labels))):
            head = f'TRY_SWITCH({self.line_of(s)}, {self.label}, {test})' if self.label else f'SWITCH({self.line_of(s)}, {test})'
        self.flush()
        self.open(head + ' {')
        seen = set()
        for n, (case, body) in enumerate(cases):
            name, comment = names.pop(0) if case else ('', '')
            start = len(self.lines)
            self.depth += 1
            self.declared_at.discard(self.depth)
            self.do_block(body)
            if n + 1 == len(cases) and not body.parts[0]:
                self.add('break;')
            elif n + 1 < len(cases) and body.parts[0] and goes_on(body):
                self.add('[[fallthrough]];')
            self.depth -= 1
            is_block = self.depth + 1 in self.declared_at  # C++ does not let a case jump over what another one declares
            if is_block:
                self.add('}')
            if name not in seen:
                self.lines.insert(start, '    ' * self.depth + (f'case {name}:' if case else 'default:') + (' {' if is_block else '') + comment)
            elif is_block:
                self.lines.insert(start, '    ' * self.depth + '{')
            seen.add(name)  # of two equal cases the first one counts
        self.close()

    def switch_over(self, value, labels):
        """The number that `switch` looks at, and for each case its number and a comment."""
        if all(label.kind in ('number', 'int64') and int(label.parts[0]) == label.parts[0] for label in labels):
            names = [self.code(label).text if label.parts[1] else str(int(label.parts[0])) for label in labels]
            return f'case_of({as_double(self.natural(value)).text})', [(name, '') for name in names]
        things = {label.parts[0].thing if label.kind == 'asset' else '' for label in labels}
        if len(things) == 1 and '' not in things:
            return f'case_of({self.value(value).text}, Thing::{things.pop()})', [(f'{self.code(label).text}.number', '') for label in labels]
        codes = self.in_order([value, *labels], [self.natural] * (len(labels) + 1))
        return f'find_case({", ".join(c.text for c in codes)})', [(str(n), f'  // {c.text}') for n, c in enumerate(codes[1:])]

    # --- Loops ----------------------------------------------------------------------------------------------------------------------
    def loop(self, s, head, body, fails, end='}'):
        self.flush()
        self.open(head)
        self.do_block(body)
        self.close(f'{end}  {self.check_at(s)}' if fails else end)

    def test_of_loop(self, test, fails, says_no=False):
        code = self.inside(lambda: self.truth(test)) if test else Code('true', 'bool')
        if says_no:
            code = Code('!' + code.within(NAME), 'bool', SIGN)
        return f'go({code.text})' if fails else code.text

    def do_while(self, s):
        fails = may_fail(s.parts[0])
        self.loop(s, f'while ({self.test_of_loop(s.parts[0], fails)}) {{', s.parts[1], fails)

    def do_until(self, s):
        fails = may_fail(s.parts[1])
        self.loop(s, 'do {', s.parts[0], fails, f'}} while ({self.test_of_loop(s.parts[1], fails, True)});')

    def do_repeat(self, s):
        count, name = self.real(s.parts[0]).text, self.new_name('left')
        self.loop(s, f'for (int64_t {name} = times({count}); {name} > 0; {name}--) {{', s.parts[1], may_fail(s.parts[0]))

    def do_for(self, s):
        start, test, step, body = s.parts
        first, fails = '', bool(test and may_fail(test))
        for n, one in enumerate(start.parts[0] if start else ()):
            if n + 1 == len(start.parts[0]) and one.kind == 'set' and one.parts[0].kind == 'local' and one not in self.placing.before:
                first, start_fails = self.set_local(one)
                fails |= start_fails
            else:
                self.statement(one)
        steps, steps_fail = self.steps(step) if step else ('', False)
        fails |= steps_fail
        self.loop(s, f'for ({first}; {self.test_of_loop(test, fails) if test or fails else ""}; {steps}) {{', body, fails)

    def steps(self, block):
        """The step of a `for` as an expression, and whether it can fail."""
        before, self.before, self.is_inside = self.before, [], True
        texts, fails = [], False
        for s in block.parts[0]:
            one, one_fails = self.short(s)
            texts += [line.rstrip(';') for line in self.before] + [one]
            is_plain, self.before = not self.before, []
            fails |= one_fails
            if not is_plain:
                texts = ['[&] { ' + ' '.join(t + ';' for t in texts) + ' }()']
        self.before, self.is_inside = before, False
        return ', '.join(texts), fails

    def do_with(self, s):
        whom, body = s.parts
        is_instance = whom.kind == 'asset' or whom.kind == 'number' or whom.kind in ('self', 'other') and whom.parts[0].what == 'instance'
        code = self.owner(whom) if whom.kind in ('self', 'other') else self.value(whom)
        fails = may_fail(whom) or bool(whom.kinds & (kinds.TEXT | kinds.ARRAY | kinds.METHOD))
        type, name = 'Instance' if is_instance else 'Struct', self.name_for(whom)
        self.flush()
        start = len(self.lines)
        self.who.append((name, self.who[-1][0]))
        self.depth += 1
        self.do_block(body)
        self.depth -= 1
        self.who.pop()
        head = f'{"" if self.uses(name, start) else UNREAD}{type}& {name}'
        self.lines[start:start] = wrapped(f'{"    " * self.depth}for ({head} : Each<{type}>({code.text})) {{')
        self.add(f'}}  {self.check_at(s)}' if fails else '}')

    def name_for(self, whom):
        """What an instance in a `with` block is called: `link` for an oLink."""
        name = 'one'
        if whom.kind == 'asset':
            name = whom.parts[0].name
            name = name[1:] if name[0] == 'o' and name[1:2].isupper() else name
            name = name[0].lower() + name[1:]
        elif whom.kind in ('local', 'global', 'member'):
            name = (whom.parts[0].name if whom.kind != 'member' else whom.parts[1]) + '_'
        name = free_name(name, used=self.used)
        while name in self.unit.named or name in self.used:  # nothing that the script has given a name to
            name += '_'
        self.used.add(name)
        return name

    def do_break(self, s): self.add('break;')
    def do_continue(self, s): self.add('continue;')

    # --- Leaving --------------------------------------------------------------------------------------------------------------------
    def do_return(self, s):
        value, type = s.parts[0], self.function.type
        if type == 'void':
            if value and (calls_something(value) or may_fail(value)):
                self.do_do(s)
            return self.add('return;')
        if value is None:
            return self.add('return undefined;')
        code = self.typed(value, type)
        if not may_fail(value):
            return self.put(s, f'return {code.text};', False)
        self.flush()
        if not self.label:
            return self.add(f'return here.answer({self.line_of(s)}, {code.text});')
        name = self.new_name('answer')
        self.put(s, f'const {type} {name} = {code.text};', True, True)
        self.add(f'return {name};')

    def do_throw(self, s):
        code = self.value(s.parts[0])
        self.flush()
        self.add(f'throw_value({code.text});')
        self.add(f'goto {self.label};' if self.label else f'return here.left({self.line_of(s)});')

    def do_try(self, s):
        body, local, handler = s.parts
        outside, caught, after = self.label, self.new_name('caught'), self.new_name('after')
        start, self.label = len(self.lines), caught
        self.open('{')
        self.do_block(body)
        self.close()
        self.label = outside
        if not self.uses(caught, start):
            return  # nothing in it can fail
        self.add(f'goto {after};')
        self.open(f'{caught}: {{')
        self.add(f'{local.cname} = take_error();' if local else 'take_error();')
        if handler:
            self.do_block(handler)
        self.close()
        self.add(f'{after}:;')

    # --- Assignments and calls ------------------------------------------------------------------------------------------------------
    def do_do(self, s):
        self.put(s, self.code(s.parts[0]).text + ';', may_fail(s.parts[0]))

    def do_set(self, s):
        text, fails = self.set(s)
        self.put(s, text + ';', fails, s in self.placing.at_set)

    def do_change(self, s):
        text, fails = self.change(s)
        self.put(s, text + ';', fails)

    def short(self, s):
        """A statement as an expression, and whether it can fail."""
        if s.kind == 'do':
            return self.code(s.parts[0]).text, may_fail(s.parts[0])
        return self.set(s) if s.kind == 'set' else self.change(s)

    def set(self, s):
        """GameMaker works out the value, then the owner, then the index."""
        target, value = s.parts
        kind, parts = target.kind, target.parts
        if kind == 'local':
            return self.set_local(s)
        if kind == 'own':
            return self.set_own(target, value)
        if kind == 'member':
            return self.set_member(target, value)
        if kind == 'element':
            code = self.natural(value)
            if touches(value) & WRITES_VARIABLES or parts[0].kind in ('element', 'library') and calls_something(value):
                code = self.keep(value, code)  # before the array gets longer
            return f'set_element({self.variable(parts[0], True)}, {self.index(parts[1]).text}, {code.text})', True
        variable = self.unit.global_(parts[0].name) if kind == 'global' else parts[0].cname
        return f'set({variable}, {self.natural(value).text})', may_fail(value)

    def set_local(self, s):
        target, value = s.parts
        local = target.parts[0]
        is_read = self.placing.at_set.get(s)  # None if it is declared elsewhere
        head = '' if is_read is None else f'{"" if is_read else UNREAD}{"const " if local.writes == 1 else ""}{local.type} '
        return f'{head}{local.cname} = {self.typed(value, local.type).text}', may_fail(value)

    def set_member(self, target, value):
        whom, name = target.parts
        # Through an object the variables of all of its instances change.
        code, owner = self.in_order([value, whom], [self.natural, self.to_whom])
        place, own = self.place(whom, name), OWN.get(name)
        if own and own.of_instance and whom.kinds != kinds.STRUCT:
            if own.write in ('', 'call'):
                return f'write_own({self.unit.own(name)}, {owner.text}, {place}, {self.plain(code)})', True
            return f'set_{name}({owner.text}, {place}, {code.text})', True
        return f'set({owner.text}, {place}, {code.text})', may_fail(value) or whom.kind not in ('self', 'other', 'globals')

    def set_own(self, target, value):
        whom, own, *index = target.parts
        if index:
            if whom is None:
                code, place = self.in_order([value, index[0]], [self.natural, self.natural])
                return f'set_engine_value({self.unit.own(own.name)}, {self.plain(place)}, {self.plain(code)})', True
            code, owner, place = self.in_order([value, whom, index[0]], [self.natural, self.to_whom, self.natural])
            if owner.type == 'Struct' and target.kinds == kinds.REAL and is_place(index[0], own):  # an alarm of an instance
                return f'set_{own.name}({owner.text}, {place.text}, {self.to_real(code)})', may_fail(value) or bool(value.kinds & ~NUMBERS)
            return f'set_own_element({self.unit.own(own.name)}, {owner.text}, {self.plain(place)}, {self.plain(code)})', True
        if whom is None:
            return f'set_engine_value({self.unit.own(own.name)}, {self.value(value).text})', True
        if whom.kind == 'asset' or own.write == 'call':
            owner = self.unit.asset(whom.parts[0]) if whom.kind == 'asset' else self.owner(whom).text
            return f'write_own({self.unit.own(own.name)}, {owner}, {self.value(value).text})', True
        return f'set_{own.name}({self.owner(whom).text}, {self.real(value).text})', may_fail(value) or bool(value.kinds & ~NUMBERS)

    def to_whom(self, whom):
        """The owner of a variable that is written: through an object it is changed in all of its instances."""
        return self.value(whom) if whom.kind == 'asset' else self.owner(whom)

    def plain(self, code): return f'Value::int64({code.text})' if code.type in ('int64_t', 'whole') else code.text
    def to_real(self, code): return code.text if code.type in ('double', 'int') else f'real({code.text})'

    def change(self, s):
        """a += b"""
        op, target, value = s.parts
        kind, parts = target.kind, target.parts
        result = calculation(op, target, value)
        fails = may_fail(result)
        if kind == 'local' and parts[0].type != 'Value' and not touches(value) & WRITES_LOCALS:
            name, type = parts[0].cname, parts[0].type
            if op in CHANGES and type == 'double' or op in '+-*' and type == 'int64_t':
                amount = self.typed(value, type).text
                return f'{name}{op}{op}' if amount == '1' and op in '+-' else f'{name} {op}= {amount}', fails
            return f'{name} = {self.typed(result, type).text}', fails
        is_own = kind == 'own' or kind == 'member' and parts[1] in OWN and OWN[parts[1]].of_instance
        if op in CHANGES and not is_own and not touches(value) & (WRITES_VARIABLES | WRITES_LOCALS) and not (kind == 'member' and parts[0].kind == 'asset'):
            amount = self.real(value) if value.kinds == kinds.REAL else self.kept(value)
            return f'{CHANGES[op]}({self.variable(target)}, {amount.text})', True
        if touches(target) & (WRITES_LOCALS | WRITES_VARIABLES):
            self.unit.trouble(self.function.text.place(s), 'the variable is worked out twice here, which changes something: use a local variable')
        text, set_fails = self.set(Part('set', target, result, at=s.at))
        return text, fails or set_fails


def calculation(op, a, b):
    if op == '??':
        return Part('otherwise', a, b, at=b.at, is_=(a.kinds & ~kinds.UNDEFINED) | b.kinds)
    made = Part('two', op, a, b, at=b.at)
    made.kinds = kinds.INT64 if op in ('&', '|', '^', '<<', '>>') else kinds.calculated(op, a.kinds, kinds.is_small(a), b.kinds, kinds.is_small(b))
    return made


def goes_on(block):
    """Whether what follows a block is reached."""
    return Assignment().block(block, set()) is not None


def calls_something(part):
    return part.kind in ('call', 'library', 'run', 'foreign', 'new') or any(calls_something(inner) for inner in parts_of(part))


def names_of_others(function):
    """The names of functions, assets and constants that a function uses. Its own variables have to be called something else."""
    names = set()
    for part in everything_in(function):
        kind, parts = part.kind, part.parts
        if kind in ('call', 'new') and isinstance(parts[0], Function):
            names |= {parts[0].cname, f'new_{parts[0].cname}'}
        elif kind == 'library':
            names.add(free_name(parts[0].name))
        elif kind == 'asset':
            names.add(free_name(parts[0].name))
        elif kind == 'number' and parts[1]:
            names.add(free_name(parts[1]))
        elif kind == 'int64' and parts[1]:
            names.add(free_name(parts[1][0]))
    return names
