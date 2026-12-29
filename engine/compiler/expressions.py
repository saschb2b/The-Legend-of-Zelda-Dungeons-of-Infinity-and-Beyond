"""Turns the expressions of a function into C++.

GameMaker works out arguments from the last to the first and the sides of an operator from left to right, while C++ promises no order.
Where that could be seen, a part goes into a variable of its own in front of the statement: see `in_order`."""
import kinds
from cpp import AND, BIT_AND, BIT_OR, BIT_XOR, CHOICE, EQUAL, KEPT, MEMBERS, NAME, OR, PRODUCT, SIGN, SUM, Code, as_double, free_name, new_name, number, text
from effects import WRITES_VARIABLES, conflict, may_fail
from library import RUNS
from names import OWN
from parts import Function

COMPARISONS = {'<': 'less', '<=': 'less_equal', '==': 'equal', '!=': 'not_equal', '>=': 'greater_equal', '>': 'greater'}
COMES_FROM_ELSEWHERE = {'local', 'global', 'static', 'member', 'lenient', 'own', 'call', 'library'}
CALLS = {'call', 'run', 'foreign'}  # as an owner, f(a).g(b), they come after the arguments: b, a, f, g
CALCULATIONS = {'+': 'add', '-': 'subtract', '*': 'multiply', '/': 'divide', 'div': 'quotient_of', '%': 'remainder_of'}
NUMBERS = kinds.NUMBERS | kinds.REFERENCE


def own_type(own):
    return {kinds.REAL: 'double', kinds.BOOL: 'bool'}.get(own.kinds, 'Value')


class Expressions:
    """`unit` is the C++ file that the function goes to. It hears about everything that has to be declared there."""

    def __init__(self, unit, function):
        self.unit, self.function = unit, function
        self.before = []                # lines that have to run before the statement that is being written
        self.is_inside = False          # writing a part of an expression that only runs sometimes
        self.who = [('self', 'other')]  # what `self` and `other` are called in C++, the innermost `with` last
        self.places = {}                # {(owner, member): its name in `at`}
        self.literals = []              # the names of the members of each struct in curly braces
        self.used = set()               # names that are taken in this function

    def new_name(self, name):
        n = 1
        while f'{name}_{n}' in self.used:
            n += 1
        self.used.add(f'{name}_{n}')
        return f'{name}_{n}'

    # --- What a place wants ---------------------------------------------------------------------------------------------------------
    def natural(self, part):
        """As it comes."""
        code = self.code(part)
        return Code(f'({code.text}, undefined)', 'fixed') if code.type == 'void' else code

    def value(self, part):
        """Something that turns into a Value of the right kind by itself."""
        code = self.natural(part)
        return Code(f'Value::int64({code.text})', 'Value') if code.type in ('int64_t', 'whole') else code

    def kept(self, part):
        """The same, but nobody can change it while a script runs."""
        code = self.value(part)
        return Code(f'Value({code.text})', 'Value') if code.type == 'lent' else code

    def real(self, part):
        code = self.code(part, 'real')
        return code if code.type in ('double', 'int') else Code(f'real({code.text})', 'double')

    def whole(self, part):
        code = self.code(part)
        return code if code.type in ('int64_t', 'whole', 'int') else Code(f'int64({code.text})', 'int64_t')

    def bits(self, part):
        code = self.code(part)
        return code if code.type in ('int64_t', 'whole', 'int') else Code(f'bits({code.text})', 'int64_t')

    def truth(self, part):
        if part.kind == 'number':
            return Code('true' if part.parts[0] > 0.5 else 'false', 'bool')
        code = self.code(part, 'truth')
        return code if code.type == 'bool' else Code(f'yes({code.text})', 'bool')

    def typed(self, part, type):
        return {'double': self.real, 'bool': self.truth, 'int64_t': self.whole}.get(type, self.value)(part)

    # --- Order ----------------------------------------------------------------------------------------------------------------------
    def in_order(self, parts, makes):
        """The code of several parts of one expression, which are given in the order that GameMaker has. `makes` are the functions that
        write them. A part that a later one could change, or that changes something for a later one, is worked out before."""
        codes = []
        for i, (part, make) in enumerate(zip(parts, makes)):
            code = make(part)
            if any(conflict(part, later) for later in parts[i + 1:]):
                code = self.keep(part, code)
            codes.append(code)
        return codes

    def backwards(self, parts, makes):
        """The same for arguments."""
        return self.in_order(parts[::-1], makes[::-1])[::-1]

    def keep(self, part, code):
        if code.type == 'void':
            self.before.append(f'{code.text};' + self.check(part))
            return Code('undefined', 'fixed')
        if code.type == 'Struct':
            name = self.new_name('owner')
            self.before.append(f'auto& {name} = {code.text};' + self.check(part))
            return Code(name, 'Struct')
        type, name = KEPT.get(code.type, 'Value'), self.new_name('value')
        self.before.append(f'const {type} {name} = {code.text};' + self.check(part))
        return Code(name, 'local' if type == 'Value' else type)

    def check(self, part):
        """What stands behind a line that can end in an error. In the middle of an expression nothing can leave the function, but nothing
        has an effect after an error either."""
        return f'  {self.check_at(part)}' if may_fail(part) and not self.is_inside else ''

    def inside(self, make):
        """Writes a part that only runs sometimes. If something has to stand before it, it becomes a function of its own."""
        before, was_inside = self.before, self.is_inside
        self.before, self.is_inside = [], True
        code = make()
        lines, self.before, self.is_inside = self.before, before, was_inside
        if not lines:
            return code
        type = KEPT.get(code.type, 'Value')
        return Code(f'[&]() -> {type} {{ {" ".join(lines)} return {code.text}; }}()', type)

    # --- Owners ---------------------------------------------------------------------------------------------------------------------
    def owner(self, part):
        """The struct or instance that a variable belongs to, or a value that stands for one."""
        if part.kind in ('self', 'other'):
            return Code(self.who[-1][part.kind == 'other'], 'Struct')
        if part.kind == 'globals':
            return Code('global_struct()', 'Struct')
        if part.kind == 'asset' and part.parts[0].thing == 'kObject':
            return Code(f'first({self.unit.asset(part.parts[0])})', 'Struct')
        if part.kind == 'asset' and part.parts[0].thing == 'kInstance':
            return Code(f'instance({self.unit.asset(part.parts[0])})', 'Struct')
        return self.value(part)

    def place(self, whom, name):
        """Where the function remembers the place of a member: at.hp, at.oLink_hp."""
        key = owner_name(whom), name
        if key not in self.places:
            wanted = free_name(f'{key[0]}_{name}' if key[0] else name, MEMBERS)
            self.places[key] = new_name(wanted, self.places.values())
        return f'at.{self.places[key]}'

    # --- Constants ------------------------------------------------------------------------------------------------------------------
    def code(self, part, want=''):
        """`want` says what the place would like best: 'real' or 'truth'."""
        made = getattr(self, 'code_' + part.kind)(part, want)
        if self.unit.checks_kinds and part.kind in COMES_FROM_ELSEWHERE and part.kinds != kinds.ANY and made.type in ('Value', 'lent', 'local'):
            return Code(f'expect({made.text}, {part.kinds}, {text(self.function.text.place(part))})', made.type)
        return made

    def code_number(self, part, want):
        value, name = part.parts
        return self.unit.constant(name, value) if name else number(value)

    def code_int64(self, part, want):
        value, name = part.parts
        if name:
            return Code(self.unit.enum(*name, value), 'whole')
        return number(float(value)) if want == 'real' else Code(f'int64_t{{{value}}}', 'whole')

    def code_bool(self, part, want): return Code('true' if part.parts[0] else 'false', 'bool')
    def code_text(self, part, want): return Code(f'TEXT({text(part.parts[0])})', 'fixed')
    def code_undefined(self, part, want): return Code('undefined', 'fixed')
    def code_null(self, part, want): return Code('null_pointer', 'fixed')
    def code_asset(self, part, want): return Code(self.unit.asset(part.parts[0]), 'Asset')
    def code_function(self, part, want): return Code(f'function({self.unit.number(part.parts[0])})', 'Value')
    def code_outside(self, part, want): return Code(f'function({self.unit.foreign(part.parts[0])})', 'Value')
    def code_builtin(self, part, want): return Code(f'library_function({self.unit.library(part.parts[0])})', 'Value')
    def code_self(self, part, want): return Code(f'Value(&{self.owner(part).text})', 'Value')
    code_other = code_globals = code_self

    # --- Variables ------------------------------------------------------------------------------------------------------------------
    def code_local(self, part, want):
        local = part.parts[0]
        if local.is_unsure:
            return Code(f'check({local.cname}, {text(local.name)})', 'local')
        return Code(local.cname, 'local' if local.type == 'Value' else local.type)

    def code_global(self, part, want): return Code(f'get({self.unit.global_(part.parts[0].name)})', 'lent')
    def code_static(self, part, want): return Code(part.parts[0].cname, 'lent')

    def code_own(self, part, want):
        whom, own, *index = part.parts
        type = own_type(own) if part.kinds == own.kinds else 'Value'
        if whom is None:
            call = f'engine_value({", ".join([self.unit.own(own.name), *(self.natural(i).text for i in index)])})'
        elif index and type == 'double' and is_place(index[0], own):  # an alarm of an instance
            return Code(f'get_{own.name}({self.owner(whom).text}, {int(index[0].parts[0])})', type)
        elif index:
            call = f'own_element({self.unit.own(own.name)}, {self.owner(whom).text}, {self.natural(index[0]).text})'
        elif own.type:
            return Code(f'get_{own.name}({self.owner(whom).text})', type)
        else:
            call = f'read_own({self.unit.own(own.name)}, {self.owner(whom).text})'
        return Code(call if type == 'Value' else f'number_in({call})' if type == 'double' else f'truth_in({call})', type)

    def code_member(self, part, want):
        whom, name = part.parts
        owner, own = self.owner(whom), OWN.get(name)
        if not own or not own.of_instance or whom.kinds == kinds.STRUCT:
            return Code(f'get({owner.text}, {self.place(whom, name)})', 'lent')
        if not whom.kinds & kinds.STRUCT and own.type:  # there is always an instance, as get_x(instance(owner))
            return Code(f'get_{name}(instance({owner.text}))', own_type(own))
        place = self.place(whom, name)
        return Code(f'get_{name}({owner.text}, {place})' if own.type else f'read_own({self.unit.own(name)}, {owner.text}, {place})', 'Value')

    def code_lenient(self, part, want):
        whom, name = part.parts
        return Code(f'get_or_undefined({self.owner(whom).text}, {self.place(whom, name)})', 'lent')

    def code_element(self, part, want):
        array, index = self.in_order(part.parts, [self.value, self.index])
        return Code(f'element({array.text}, {index.text})', 'lent')

    def index(self, part): return self.real(part) if part.kinds == kinds.REAL else self.natural(part)
    def code_argument(self, part, want): return Code(f'given[{self.real(part.parts[0]).text}]', 'lent')
    def code_argument_count(self, part, want): return Code('given.count()', 'double')

    def variable(self, part, may_be_new=False):
        """The variable itself, to change what it holds. With `may_be_new` an array comes into being when something is written into it."""
        kind, parts = part.kind, part.parts
        way = 'make' if may_be_new else 'change'
        if kind == 'local':
            return parts[0].cname if may_be_new else self.code_local(part, '').text
        if kind == 'static':
            return parts[0].cname
        if kind == 'global':
            return f'{way}({self.unit.global_(parts[0].name)})'
        if kind in ('member', 'lenient'):
            return f'{way}({self.owner(parts[0]).text}, {self.place(*parts)})'
        if kind == 'element' and may_be_new:
            return f'inner({self.variable(parts[0], True)}, {self.index(parts[1]).text})'
        if kind == 'element':
            array, index = self.in_order(parts, [self.value, self.index])
            return f'element_to_change({array.text}, {index.text})'
        if kind == 'library' and may_be_new and parts[0].name == 'variable_struct_get':
            # bindings[$ verb][@ index] changes the shared array. Hold it while the index is worked out.
            value = self.value(part)
            array = self.new_name('array')
            self.before.append(f'Value {array} = {value.text};' + self.check(part))
            return array
        raise ValueError(f'{kind} is no variable')

    # --- Calculating ----------------------------------------------------------------------------------------------------------------
    def code_two(self, part, want):
        op, a, b = part.parts
        if op in ('&', '|', '^'):
            x, y = self.in_order([a, b], [self.bits, self.bits])
            level = {'&': BIT_AND, '^': BIT_XOR, '|': BIT_OR}[op]
            x = Code(f'int64_t{{{x.text}}}', 'int64_t') if x.type == y.type == 'int' else x
            return Code(f'{x.within(SIGN)} {op} {y.within(SIGN)}', 'int64_t', level)
        if op in ('<<', '>>'):
            x, y = self.in_order([a, b], [self.bits, self.bits])
            return Code(f'shift_{"left" if op == "<<" else "right"}({x.text}, {y.text})', 'int64_t')
        level = PRODUCT if op in ('*', '/') else SUM
        if part.kinds == kinds.REAL or want == 'real' and not part.kinds & kinds.TEXT:
            x, y = self.in_order([a, b], [self.real, self.real])
            if op in ('%', 'div'):
                return Code(f'{"remainder" if op == "%" else "quotient"}({x.text}, {y.text})', 'double')
            if x.type == y.type == 'int':
                x = as_double(x)
            return Code(f'{x.within(level)} {op} {y.within(level - 1)}', 'double', level)
        if part.kinds == kinds.INT64 and op in ('+', '-', '*'):
            x, y = self.in_order([a, b], [self.whole, self.whole])
            return Code(f'{x.within(level)} {op} {y.within(level - 1)}', 'int64_t', level)
        x, y = self.in_order([a, b], [self.natural, self.natural])
        return Code(f'{CALCULATIONS[op]}({x.text}, {y.text})', 'Value')

    def code_negate(self, part, want):
        if part.kinds == kinds.REAL or want == 'real':
            return Code('-' + self.real(part.parts[0]).within(NAME), 'double', SIGN)
        return Code(f'negate({self.value(part.parts[0]).text})', 'Value')

    def code_invert(self, part, want): return Code('~' + self.bits(part.parts[0]).within(NAME), 'int64_t', SIGN)

    def code_step(self, part, want):
        op, gives_new, target = part.parts
        if target.kind == 'local' and target.parts[0].type != 'Value':
            name = target.parts[0].cname
            return Code(f'{op}{op}{name}' if gives_new else f'{name}{op}{op}', target.parts[0].type, SIGN)
        return Code(f'step({self.variable(target)}, {op.strip("+")}1, {"true" if gives_new else "false"})', 'Value')

    # --- Yes or no ------------------------------------------------------------------------------------------------------------------
    def code_compare(self, part, want):
        op, a, b = part.parts
        for x, y in ((a, b), (b, a)):
            if y.kind == 'undefined' and op in ('==', '!='):
                test = f'is_undefined({self.value(x).text})'
                return Code(test, 'bool') if op == '==' else Code('!' + test, 'bool', SIGN)
        x, y = self.in_order([a, b], [self.natural, self.natural])
        if x.type == y.type == 'bool' and op in ('==', '!='):
            return Code(f'{x.within(NAME)} {op} {y.within(NAME)}', 'bool', EQUAL)
        x, y = ({'true': Code('1', 'int'), 'false': Code('0', 'int')}.get(code.text, code) for code in (x, y))
        return Code(f'{COMPARISONS[op]}({x.text}, {y.text})', 'bool')

    def code_both(self, part, want):
        x = self.truth(part.parts[0])
        return Code(f'{x.within(AND)} && {self.inside(lambda: self.truth(part.parts[1])).within(AND)}', 'bool', AND)

    def code_either(self, part, want):
        codes = [self.truth(part.parts[0]), self.inside(lambda: self.truth(part.parts[1]))]
        return Code(' || '.join(f'({c.text})' if c.level == AND else c.within(OR) for c in codes), 'bool', OR)

    def code_differ(self, part, want):
        x, y = self.in_order(part.parts, [self.truth, self.truth])
        return Code(f'{x.within(NAME)} != {y.within(NAME)}', 'bool', EQUAL)

    def code_not(self, part, want): return Code('!' + self.truth(part.parts[0]).within(NAME), 'bool', SIGN)

    def code_choice(self, part, want):
        test, a, b = part.parts
        make = {'truth': self.truth, 'real': self.real}.get(want) or {kinds.REAL: self.real, kinds.BOOL: self.truth, kinds.INT64: self.whole}.get(part.kinds)
        head = self.truth(test).within(OR)
        x, y = (self.inside(lambda one=one: (make or self.value)(one)) for one in (a, b))
        if make:
            x = as_double(x) if y.type == 'int' else x
            type = KEPT[x.type]
        elif x.type in ('lent', 'local') and y.type in ('lent', 'local'):
            type = 'lent'
        else:
            x, y, type = Code(f'Value({x.text})', 'Value'), Code(f'Value({y.text})', 'Value'), 'Value'
        return Code(f'{head} ? {x.within(OR)} : {y.within(CHOICE)}', type, CHOICE)

    def code_otherwise(self, part, want):
        a, b = part.parts
        if b.kind in ('number', 'int64', 'bool', 'text', 'undefined', 'asset', 'local'):
            return Code(f'or_else({self.value(a).text}, {self.value(b).text})', 'lent')
        first = self.keep(a, self.kept(a))
        return Code(f'is_nullish({first.text}) ? Value({self.inside(lambda: self.value(b)).text}) : {self.as_value(first)}', 'Value', CHOICE)

    def as_value(self, code):
        return f'Value({code.text})' if code.type != 'int64_t' else f'Value::int64({code.text})'

    # --- Calls ----------------------------------------------------------------------------------------------------------------------
    def given(self, callee, arguments):
        """The arguments for a function of ours, as they stand in the call."""
        if callee.uses_arguments:
            return [f'{{{", ".join(c.text for c in self.backwards(arguments, [self.value] * len(arguments)))}}}']
        makes = []
        for local in callee.arguments:
            is_copied = local.type == 'Value' and not local.writes and callee.touches & WRITES_VARIABLES
            makes.append(self.kept if is_copied else lambda part, type=local.type: self.typed(part, type))
        return [code.text for code in self.backwards(arguments, makes)]

    def code_call(self, part, want):
        callee, arguments = part.parts
        given = self.given(callee, arguments)
        who = [name for name, is_needed in zip(self.who[-1], (callee.needs_self, callee.needs_other)) if is_needed]
        return Code(f'{self.unit.call(callee)}({", ".join(who + given)})', callee.type)

    def code_new(self, part, want):
        what, arguments = part.parts
        if isinstance(what, Function):
            given = self.given(what, arguments)
            return Code(f'{self.unit.construct(what)}({", ".join([self.who[-1][0]] * what.needs_other + given)})', 'Value')
        codes = self.in_order([*arguments[::-1], what], [self.kept] * len(arguments) + [self.kept])
        return Code(f'construct({", ".join([self.who[-1][0], codes[-1].text, *(c.text for c in codes[-2::-1])])})', 'Value')

    def code_foreign(self, part, want):
        name, arguments = part.parts
        codes = self.backwards(arguments, [self.natural] * len(arguments))
        return Code(f'call_foreign({", ".join([self.unit.foreign(name), *self.who[-1], *(c.text for c in codes)])})', 'Value')

    def code_run(self, part, want):
        what, on, arguments = part.parts
        makes = [self.natural] * len(arguments)
        here = self.who[-1][0]
        if what.kind == 'member':  # the function in the owner is looked up at the end
            if on.kind in CALLS:
                *codes, owner = self.in_order([*arguments[::-1], on], [*makes, self.owner])
            else:
                owner, *codes = self.in_order([on, *arguments[::-1]], [self.owner, *makes])
            head = f'call_member({here}, {owner.text}, {self.place(on, what.parts[1])}'
        elif what.kind == 'global':
            codes = self.in_order(arguments[::-1], makes)
            head = f'call_global({here}, {self.unit.global_(what.parts[0].name)}'
        else:
            *codes, function = self.in_order([*arguments[::-1], what], [*makes, self.kept])
            head = f'call({here}, {function.text}'
        return Code(', '.join([head, *(c.text for c in codes[::-1])]) + ')', 'Value')

    def code_library(self, part, want):
        function, arguments = part.parts
        way = function.way(arguments)
        if way:
            codes = self.backwards(arguments, [lambda part, type=type: self.typed(part, type) for type in way.types])
            call = f'{function.name}({", ".join([self.who[-1][0]] * way.takes_self + [c.text for c in codes])})'
            if way.answer == 'bool' and function.kinds == kinds.REAL and want != 'truth':
                return Code(f'real({call})', 'double')
            return Code(call, way.answer)
        codes = self.backwards(arguments, [self.kept if function.effect == RUNS else self.natural] * len(arguments))
        who = self.who[-1][:2 if function.effect == RUNS else 1] if function.looks_at_self else ()
        name, type = self.unit.library_call(function, len(arguments))
        return Code(f'{name}({", ".join([*who, *(c.text for c in codes)])})', type)

    # --- Things that are made -------------------------------------------------------------------------------------------------------
    def code_struct(self, part, want):
        members = part.parts[0]
        if not members:
            return Code('empty_struct()', 'Value')
        codes = self.backwards([value for _, value in members], [self.member_value] * len(members))
        self.literals.append([name for name, _ in members])
        values = (f'/*{free_name(name, ())}*/ {code.text}' for (name, _), code in zip(members, codes))
        return Code(f'literal(at.literal_{len(self.literals)}, {", ".join(values)})', 'Value')

    def member_value(self, part):
        if part.kind == 'method' and part.parts[1] == 'struct':
            return Code(f'Inner{{{self.unit.number(part.parts[0])}}}', 'Value')
        return self.natural(part)

    def code_list(self, part, want):
        values = part.parts[0]
        if all(v.kind == 'number' for v in values):
            return Code(f'list_of_numbers({{{", ".join(self.code(v).text for v in values)}}})' if values else 'make_list()', 'Value')
        codes = self.backwards(values, [self.value] * len(values))
        return Code(f'make_list({{{", ".join(c.text for c in codes)}}})', 'Value')

    def code_method(self, part, want):
        function, owner = part.parts
        number = self.unit.number(function)
        return Code(f'method({number})' if owner == 'nobody' else f'method({number}, {self.who[-1][0]})', 'Value')


def is_place(index, own):
    """Whether an index is a constant that lies within one of GameMaker's arrays."""
    return index.kind == 'number' and 0 <= index.parts[0] < own.length


def owner_name(part):
    """A name for the owner of a member, empty for `self`."""
    kind, parts = part.kind, part.parts
    if kind == 'self':
        return ''
    if kind in ('other', 'globals'):
        return kind
    if kind in ('local', 'global', 'static', 'asset'):
        return parts[0].name
    if kind in ('member', 'lenient'):
        return parts[1]
    if kind == 'own':
        return parts[1].name
    if kind == 'element':
        return owner_name(parts[0]) or 'element'
    if kind in ('call', 'library'):
        return parts[0].name
    return 'it'
