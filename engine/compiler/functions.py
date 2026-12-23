"""Writes a whole function in C++: its head, what it does first, and the function through which the rest of the program calls it."""

import kinds
from cpp import RESERVED, free_name, text, type_of, words_in
from effects import WRITES_ENGINE, WRITES_VARIABLES, may_fail
from parts import everything_in
from statements import Statements


def prepare(program, named):
    """Gives every function its name in C++ and the types of its arguments and its answer. `named` are the names of all other things."""
    taken, called = RESERVED | named, set().union(*(function.calls for function in program.every))
    for function in program.every:
        n, name = 1, f'{function.outer.title}_{function.name}' if function.what == 'inside' else function.name
        function.title, function.cname = name, free_name(name)
        while not taken.isdisjoint(names_with(function.cname)):
            n += 1
            function.title, function.cname = f'{name}_{n}', free_name(f'{name}_{n}')
        taken.update(names_with(function.cname))
        found = function.answer.kinds
        function.type = 'void' if found in (0, kinds.UNDEFINED) else type_of(found)
        for local in function.locals.values():
            local.type = 'Value' if local.is_unsure or function.uses_arguments and local.place >= 0 else type_of(local.kinds)
        # Whether it has to look for an error that came before it, in the arguments of the call.
        function.looks_first = function in called and bool(function.fails or function.touches & (WRITES_VARIABLES | WRITES_ENGINE) or any(
            part.kind in ('while', 'until', 'for') for part in everything_in(function)))


def names_with(name):
    """What stands in the C++ code for a function: itself, how others call it, and what makes a struct with it."""
    return name, f'run_{name}', f'new_{name}'


def needed(function):
    """`self` and `other`, if the function gets them, each with what is known about it."""
    both = (function.self_is, 'self', function.needs_self), (function.other_is, 'other', function.needs_other)
    return [(who, name) for who, name, is_needed in both if is_needed]


def parameters(function, used=None):
    """The parameters of a function. `used` are the names that its body has: the others stay without one."""
    found = [(type_of_who(who), name) for who, name in needed(function)]
    if function.uses_arguments:
        found.append(('const Given&', 'given'))
    else:
        found += [(f'const {a.type}&' if a.type == 'Value' and is_lent(a) else a.type, a.cname) for a in function.arguments]
    return ', '.join(type if used is not None and name not in used else f'{type} {name}' for type, name in found)


def head(function, used=None):
    is_static = 'static ' if function.what != 'script' else ''
    return f'{is_static}{function.type} {function.cname}({parameters(function, used)})'


def is_lent(argument):
    return not argument.writes and not needs_default(argument)


def needs_default(argument):
    return argument.default and argument.type == 'Value' and argument.kinds & kinds.UNDEFINED


def type_of_who(who):
    return 'Instance&' if who.what == 'instance' else 'Struct&'


def write(unit, function):
    """The lines of a function."""
    writer = Statements(unit, function)
    first(writer, function)
    writer.do_block(function.body)
    lines = writer.lines
    if function.reaches_end and function.type != 'void':
        writer.add('return undefined;')
    elif lines and lines[-1] == '    return;':
        lines.pop()
    used, top = words_in('\n'.join(lines), without_owners=True), []
    if used & {'here', 'CHECK', 'IF', 'SWITCH'}:
        top.append(f'    static constexpr Here<{function.type}> here{{{text(function.title)}, {text(function.text.shown)}}};')
    if writer.places or writer.literals:
        top += remembered(writer)
    return [f'// {function.place}', head(function, used) + ' {', *top, *lines, '}']


def remembered(writer):
    """What a function remembers from one call to the next."""
    unit = writer.unit
    places = [f'{name}{{{unit.name(member)}}}' for (_, member), name in writer.places.items()]
    literals = []
    for n, names in enumerate(writer.literals, 1):
        numbers = ', '.join(str(unit.name(name)) for name in names)
        literals.append(f'        Literal<{len(names)}> literal_{n}{{{{{numbers}}}}};')
    lines, line = ['    static struct {'], ''
    for place in places:
        if len(line) + len(place) > 130:
            lines.append(f'        Place {line};')
            line = ''
        line += (', ' if line else '') + place
    if line:
        lines.append(f'        Place {line};')
    return lines + literals + ['    } at;']


def first(writer, function):
    """What a function does before the first line of its body."""
    line = writer.line_of(function.node)
    if function.looks_first:
        writer.add(f'if (failed()) return{"" if function.type == "void" else " {}"};')
    if function.is_recursive:
        writer.add('const Recursion recursion;')
        writer.add(f'if (recursion.is_too_deep()) return here.left({line});')
    if function.uses_arguments:
        for argument in function.arguments:
            writer.add(f'{"const Value&" if is_lent(argument) else "Value"} {argument.cname} = given.at({argument.place});')
    for local, is_read in writer.placing.at_top:
        writer.declare(local, is_read)
    for argument in function.arguments:
        if needs_default(argument):
            code = writer.value(argument.default)
            writer.flush()
            writer.add(f'if (is_undefined({argument.cname})) {argument.cname} = {code.text};')
    if function.parent:
        callee, arguments = function.parent.parts
        given = writer.given(callee, arguments)
        who = [name for _, name in needed(callee)]
        writer.put(function.node, f'{writer.unit.call(callee)}({", ".join(who + given)});', callee.fails)
    if function.first:
        number = writer.unit.number(function)
        for static in function.statics.values():
            writer.add(f'[[maybe_unused]] Value& {static.cname} = static_variable({number}, {static.place});')
        writer.open(f'if (is_first_call({number})) {{')
        for static, value in function.first:
            if value is None:
                writer.add(f'{static.cname} = undefined;')
            else:
                code = writer.natural(value)
                writer.put(value, f'set({static.cname}, {code.text});', may_fail(value))
        writer.close()


def adapter(function, checks_kinds):
    """The function through which everybody calls it who does not know its arguments: the interpreter, the world, the library."""
    who = [f'{name}_of(call)' if one.what == 'instance' else f'*call.{name}' for one, name in needed(function)]
    given = ['Given(call)'] if function.uses_arguments else [outside_argument(a) for a in function.arguments]
    if checks_kinds and not function.uses_arguments:
        given = [one if a.kinds == kinds.ANY else f'(expect(call[{a.place}], {a.kinds}, {text(function.name)}), {one})'
                 for a, one in zip(function.arguments, given)]
    call = f'{function.cname}({", ".join(who + given)})'
    head = f'Value run_{function.cname}(Call&{" call" if "call" in call.partition("(")[2] else ""}) {{'
    if function.type == 'void':
        return [f'{head}', f'    {call};', '    return {};', '}']
    return [f'{head} return {"Value::int64(" + call + ")" if function.type == "int64_t" else call}; }}']


def outside_argument(argument):
    way = {'double': 'real', 'bool': 'yes', 'int64_t': 'int64'}.get(argument.type)
    if not way:
        return f'call[{argument.place}]'
    default = argument.default
    if default is None or default.kind not in ('number', 'bool', 'int64'):
        return f'call.{way}({argument.place})'
    value = default.parts[0]
    if way == 'int64':
        return f'call.is_given({argument.place}) ? call.int64({argument.place}) : {value}'
    return f'call.{way}({argument.place}, {str(value).lower() if way == "yes" else repr(value)})'


def constructor(function):
    """What `new` does."""
    given = parameters_of_new(function)
    names = [name.split()[-1].lstrip('&') for name in given]
    who = ['*made'] * function.needs_self + ['other'] * function.needs_other
    arguments = [name for name in names if name != 'other' or not function.needs_other]
    return [f'static Value new_{function.cname}({", ".join(given)}) {{', f'    const Ref<Struct> made = make_struct(code::{function.cname});',
            f'    {function.cname}({", ".join(who + arguments)});', '    return made;', '}']


def parameters_of_new(function):
    found = parameters(function).split(', ') if function.needs_self or function.needs_other or function.arguments or function.uses_arguments else []
    return [one for one in found if one.split()[-1] != 'self']
