"""Reads one function: finds out what every name in it stands for and turns the tree of gml.py into parts."""
import gml
import kinds
import words
from names import CONSTANTS, OWN
from parts import A_STRUCT, AN_ARRAY, ANYBODY, GLOBALS, INSTANCE, STRUCT, UNDEFINED, Function, Local, Part, Static, Who, depend, number

# a[| i], a[? key], a[# x, y] and a[$ name] stand for functions that read and write.
READS = {'|': 'ds_list_find_value', '?': 'ds_map_find_value', '#': 'ds_grid_get', '$': 'struct_get'}
WRITES = {'|': 'ds_list_set', '?': 'ds_map_set', '#': 'ds_grid_set', '$': 'variable_struct_set'}
BITS = {'&', '|', '^', '<<', '>>'}
UNKNOWN_ENUM = 'UnknownEnum'  # in texts that were made from a game file, where numbers have lost their names: UnknownEnum.Value_7, Value_m1


def constant(value, at=0):
    """A number that stands in the text or that GameMaker's compiler works out. Whole ones that need more than 32 bits are an int64."""
    if isinstance(value, int) and abs(value) >= 2 ** 31:
        return Part('int64', value, None, at=at, is_=kinds.INT64)
    return number(float(value), at)


def worked_out(op, a, b):
    """GameMaker calculates with constants before the game runs, and enums are constants, too. That makes them plain numbers: `Enum.Two + 1`
    is no int64. None if it is left to the running game."""
    if op in BITS:
        a, b = int(a), int(b)
        return {'&': a & b, '|': a | b, '^': a ^ b, '<<': a << (b & 63), '>>': a >> (b & 63)}[op]
    if op in ('+', '-', '*'):
        return {'+': a + b, '-': a - b, '*': a * b}[op]
    return a / b if op == '/' and b else None


class Reader:
    def __init__(self, program, function):
        self.program, self.function = program, function
        self.who, self.other = function.self_is, function.other_is
        self.hint = 'inner'  # what a function without a name is for, to give it one in C++

    def place(self, node):
        return self.function.text.place(node)

    def trouble(self, node, why):
        self.program.report(self.place(node), why)

    def read(self):
        function, node = self.function, self.function.node
        if node.kind != 'function':
            self.find_locals(node)
            function.body = self.block(node)
            return
        _, given, parent, function.is_constructor, body = node.parts
        if function.is_constructor:
            function.self_is = self.who = Who('struct')
        self.find_locals(body)
        for local, (_, default) in zip(function.arguments, given):
            if default:
                local.default = self.expression(default)
                depend(local, local.default)
        if parent:
            callee = self.program.functions.get(parent[0].parts[0]) if parent[0].kind == 'name' else None
            if callee:
                function.parent = self.script(callee, [self.expression(a) for a in parent[1]], node, False)
            else:
                self.trouble(node, 'the constructor that it inherits from is not there')
        function.body = self.block(body)

    def is_script(self, node, block):
        """Whether a function with a name stands at the top of a file of scripts. Then it is there from the start."""
        return node.kind == 'function' and node.parts[0] and self.function.what == 'start' and block is self.function.node

    def find_locals(self, body):
        """`var` counts for the whole function, and so does the name of a function inside of it."""
        function, open_ = self.function, [n for n in body.parts[0] if not self.is_script(n, body)]
        while open_:
            node = open_.pop()
            if isinstance(node, (list, tuple)):
                open_.extend(node)
            elif isinstance(node, gml.Node) and node.kind == 'function':
                if node.parts[0]:
                    function.declared[node.parts[0]] = Function('inside', node.parts[0], function.text, node, function)
            elif isinstance(node, gml.Node):
                if node.kind == 'var':
                    for name, _ in node.parts[0]:
                        function.locals.setdefault(name, Local(name))
                elif node.kind == 'static':
                    for name, _ in node.parts[0]:
                        if name not in function.statics:
                            function.statics[name] = Static(name, function, len(function.statics))
                elif node.kind == 'try' and node.parts[1] and node.parts[1][0]:
                    function.locals.setdefault(node.parts[1][0], Local(node.parts[1][0]))
                open_.extend(node.parts)

    # --- Statements
    def block(self, node):
        statements = []
        for n in node.parts[0]:
            if self.is_script(n, node):
                continue
            made = getattr(self, 'do_' + n.kind)(n)
            if made is not None:
                statements.extend(made) if isinstance(made, list) else statements.append(made)
        return Part('block', statements, at=node.at, end=node.end)

    def do_block(self, n): return self.block(n)
    def do_enum(self, n): return None
    def do_globalvar(self, n): return None
    def do_break(self, n): return Part('break', at=n.at)
    def do_continue(self, n): return Part('continue', at=n.at)
    def do_exit(self, n): return self.leave(n, None)
    def do_return(self, n): return self.leave(n, n.parts[0])
    def do_throw(self, n): return Part('throw', self.expression(n.parts[0]), at=n.at)
    def do_while(self, n): return Part('while', self.expression(n.parts[0]), self.block(n.parts[1]), at=n.at)
    def do_until(self, n): return Part('until', self.block(n.parts[0]), self.expression(n.parts[1]), at=n.at, end=n.end)
    def do_repeat(self, n): return Part('repeat', self.expression(n.parts[0]), self.block(n.parts[1]), at=n.at)

    def do_do(self, n):
        call = n.parts[0]
        if call.kind == 'call' and call.parts[0].kind == 'name' and call.parts[0].parts[0] == 'gml_pragma':
            return None  # a hint for GameMaker's own compiler
        return Part('do', self.expression(call), at=n.at)

    def leave(self, n, value):
        value = self.expression(value) if value else None
        depend(self.function.answer, value or UNDEFINED)
        return Part('return', value, at=n.at)

    def do_function(self, n):
        """A function with a name inside of another one becomes a variable of `self`. In the piece of code around it the name means the
        function itself."""
        return self.assign(self.member(self.self_part(n), n.parts[0], n), self.method(n), n)

    def do_var(self, n):
        made = []
        for name, value in n.parts[0]:
            if value is not None:
                self.hint = name
                made.append(self.assign(self.local(self.function.locals[name], n), self.expression(value), n))
        return made

    def do_static(self, n):
        for name, value in n.parts[0]:
            static = self.function.statics[name]
            static.writes += 1
            self.hint = name
            if value is not None:
                value = self.method(value, 'nobody') if value.kind == 'function' else self.expression(value)
                depend(static, value)
                self.program.member_writes.append((A_STRUCT, name, value))
            self.function.first.append((static, value))

    def do_if(self, n):
        test, yes, no = n.parts
        return Part('if', self.expression(test), self.block(yes), self.block(no) if no else None, at=n.at)

    def do_for(self, n):
        start, test, step, body = n.parts
        one = lambda part: self.block(part if part.kind == 'block' else gml.Node('block', [part], at=part.at, end=part.end)) if part else None
        return Part('for', one(start), self.expression(test) if test else None, one(step), self.block(body), at=n.at)

    def do_with(self, n):
        whom = self.expression(n.parts[0])
        outside = self.who, self.other
        self.who, self.other = self.who_is(whom), self.who
        body = self.block(n.parts[1])
        self.who, self.other = outside
        return Part('with', whom, body, at=n.at)

    def do_switch(self, n):
        value, cases = n.parts
        value = self.expression(value)
        made = []
        for case, body in cases:
            made.append((self.expression(case) if case else None, self.block(gml.Node('block', body, at=n.at))))
        return Part('switch', value, made, at=n.at)

    def do_try(self, n):
        body, handler, last = n.parts
        if last:
            self.trouble(last, '`finally` cannot be compiled')
        local = self.function.locals[handler[0]] if handler and handler[0] else None
        if local:
            local.writes += 1
            local.kinds = kinds.ANY
        return Part('try', self.block(body), local, self.block(handler[1]) if handler else None, at=n.at)

    def do_delete(self, n):
        return self.assign(self.expression(n.parts[0]), Part('undefined', at=n.at, is_=kinds.UNDEFINED), n)

    def do_set(self, n):
        op, target, value = n.parts
        self.hint = target.parts[-1] if target.kind in ('name', 'dot') else 'inner'
        inside = target.kind == 'at' and target.parts[0] in READS
        if op == '=':
            value = self.expression(value)
            return self.set_inside(n, target, value) if inside else self.assign(self.expression(target), value, n)
        before = self.expression(target)
        value = self.expression(value)
        result = self.two(op, before, value, n)
        if inside:
            return self.set_inside(n, target, result)
        return Part('change', op, before, value, at=n.at) if self.is_written(before, result, n) else Part('block', [], at=n.at)

    def set_inside(self, n, target, value):
        accessor, whom, places = target.parts
        whom = self.expression(whom)
        places = [self.expression(place) for place in places]
        if accessor == '$' and places[0].kind == 'text':
            return self.assign(self.member(whom, places[0].parts[0], n), value, n)
        return Part('do', self.library(WRITES[accessor], [whom, *places, value], n), at=n.at)

    def assign(self, target, value, n):
        return Part('set', target, value, at=n.at) if self.is_written(target, value, n) else Part('block', [], at=n.at)

    def is_written(self, target, value, n):
        """False if that is not possible."""
        kind, parts = target.kind, target.parts
        if kind not in ('local', 'global', 'static', 'member', 'lenient', 'own', 'element', 'argument') or kind == 'own' and not parts[1].write:
            self.trouble(n, f'{parts[1].name} cannot be changed' if kind == 'own' else 'only a variable can be changed')
            return False
        if kind in ('local', 'global', 'static'):
            parts[0].writes += 1
            depend(parts[0], value)
        elif kind in ('member', 'lenient'):
            self.program.member_writes.append((parts[0], parts[1], value))
        elif kind == 'element' and parts[0].kind in ('local', 'global', 'static', 'member', 'lenient', 'element'):
            self.is_written(parts[0], AN_ARRAY, n)  # writing into a variable without an array makes one
        return True

    # --- Expressions
    def expression(self, n):
        kind = n.kind
        if kind == 'number':
            return constant(n.parts[0], n.at)
        if kind == 'text':
            return Part('text', n.parts[0], at=n.at, is_=kinds.TEXT)
        if kind == 'name':
            return self.name(n.parts[0], n)
        made = getattr(self, 'read_' + kind)(n)
        made.at, made.end = n.at, n.end
        return made

    def name(self, name, n):
        function, program = self.function, self.program
        if name in function.locals:
            return self.local(function.locals[name], n)
        if name == 'self':
            return self.self_part(n)
        if name == 'other':
            return Part('other', self.other, at=n.at)
        if name == 'global':
            return Part('globals', GLOBALS, at=n.at, is_=kinds.STRUCT)
        if name in ('true', 'false'):
            return Part('bool', name == 'true', at=n.at, is_=kinds.BOOL)
        if name == 'undefined':
            return Part('undefined', at=n.at, is_=kinds.UNDEFINED)
        if name == 'pointer_null':
            return Part('null', at=n.at, is_=kinds.POINTER)
        if name in CONSTANTS:
            return number(CONSTANTS[name], n.at, name)
        if name[:8] == 'argument' and (name[8:].isdigit() or name == 'argument_count'):
            function.uses_arguments = True
            if name == 'argument_count':
                return Part('argument_count', at=n.at, is_=kinds.REAL)
            return Part('argument', number(float(name[8:]), n.at), at=n.at, is_=kinds.ANY)
        if name in function.statics:
            return self.variable('static', function.statics[name], n)
        if name in function.declared:
            program.direct.append((ANYBODY, ANYBODY, function.declared[name]))  # it is not bound to anybody then
            return Part('function', function.declared[name], at=n.at, is_=kinds.REFERENCE)
        if name in program.names.assets:
            return Part('asset', program.names.assets[name], at=n.at, is_=kinds.REFERENCE)
        if name[:5] == 'inst_' and name[5:].isdigit():
            return Part('asset', program.names.instance(int(name[5:])), at=n.at, is_=kinds.REFERENCE)
        if name in program.library:
            return Part('builtin', name, at=n.at, is_=kinds.REFERENCE)
        if name in program.functions:
            program.functions[name].is_value = True
            return Part('function', program.functions[name], at=n.at, is_=kinds.REFERENCE)
        if name in program.names.left_out:
            return Part('outside', name, at=n.at, is_=kinds.REFERENCE)
        if name in program.names.audio_groups:
            return number(float(program.names.audio_groups[name]), n.at, name)
        if name in program.globalvars:
            return self.variable('global', program.global_variable(name), n)
        own = OWN.get(name)
        if own and not own.of_instance:
            return Part('own', None, own, at=n.at, is_=own.kinds)
        return self.member(self.self_part(n), name, n)

    def self_part(self, n):
        return Part('self', self.who, at=n.at)

    def local(self, local, n):
        return self.variable('local', local, n)

    def variable(self, kind, variable, n):
        made = Part(kind, variable, at=n.at)
        variable.read_at = variable.read_at or (self.function.text, n)
        depend(made, variable)
        return made

    def member(self, whom, name, n):
        if whom.kind == 'globals' or whom.kind == 'self' and whom.parts[0] is GLOBALS:
            return self.variable('global', self.program.global_variable(name), n)
        own = OWN.get(name)
        if own and own.of_instance and whom.kind == 'asset':
            return Part('own', whom, own, at=n.at, is_=own.kinds)
        made = Part('member', whom, name, at=n.at)
        self.program.member_reads.append((made, self.function.text))
        return made

    def who_is(self, whom):
        """What is known about the owner of a member."""
        if whom.kind in ('self', 'other', 'globals'):
            return whom.parts[0]
        if whom.kind == 'asset' and whom.parts[0].thing in ('kObject', 'kInstance') or whom.kind == 'number' and whom.parts[0] == -3:
            return INSTANCE
        return ANYBODY

    def read_dot(self, n):
        whom, name = n.parts
        if whom.kind == 'name' and whom.parts[0] not in self.function.locals:
            enum = whom.parts[0]
            if enum == UNKNOWN_ENUM:
                return Part('int64', int(name[6:].replace('m', '-')), None, is_=kinds.INT64)
            if enum in self.program.enums:
                if name not in self.program.enums[enum]:
                    self.trouble(n, f'the enum {enum} has no {name}')
                return Part('int64', self.program.enums[enum].get(name, 0), (enum, name), is_=kinds.INT64)
        return self.member(self.expression(whom), name, n)

    def read_at(self, n):
        accessor, whom, places = n.parts
        if whom.kind == 'name' and whom.parts[0] == 'argument' and 'argument' not in self.function.locals:
            self.function.uses_arguments = True
            return Part('argument', self.expression(places[0]), is_=kinds.ANY)
        whom = self.expression(whom)
        places = [self.expression(place) for place in places]
        if accessor in READS:
            return self.library(READS[accessor], [whom, *places], n)
        for place in places:
            own = self.own_array(whom)
            if own:
                whom = Part('own', whom.parts[0], own, place, at=n.at, is_=own.kinds)
                self.program.own_elements.append(whom)
            else:
                whom = Part('element', whom, place, at=n.at, is_=kinds.ANY)
        return whom

    def own_array(self, whom):
        """alarm[2] and view_camera[0] are no arrays but places of their own."""
        if whom.kind == 'member' and self.who_is(whom.parts[0]).what != 'struct':
            own = OWN.get(whom.parts[1])
        else:
            own = whom.parts[1] if whom.kind == 'own' and len(whom.parts) == 2 else None
        return own if own and own.length else None

    def read_two(self, n):
        op, a, b = n.parts
        return self.two(op, self.expression(a), self.expression(b), n)

    def two(self, op, a, b, n):
        if op in ('&&', '||', '^^'):
            return Part({'&&': 'both', '||': 'either', '^^': 'differ'}[op], a, b, at=n.at, is_=kinds.BOOL)
        if op in ('<', '<=', '==', '!=', '>=', '>'):
            return Part('compare', op, a, b, at=n.at, is_=kinds.BOOL)
        if {a.kind, b.kind} <= {'number', 'int64'} and ('int64' in (a.kind, b.kind) or op in BITS):
            value = worked_out(op, a.parts[0], b.parts[0])
            if value is not None:
                return constant(value, n.at)
        if op in BITS:
            return Part('two', op, a, b, at=n.at, is_=kinds.INT64)
        made = Part('otherwise', a, b, at=n.at) if op == '??' else Part('two', op, a, b, at=n.at)
        depend(made, a)
        depend(made, b)
        return made

    def read_one(self, n):
        op, a = n.parts
        a = self.expression(a)
        if a.kind == 'number' and op == '-':
            return number(-a.parts[0])
        if a.kind == 'int64' and op != '!':
            return constant(-a.parts[0] if op == '-' else ~a.parts[0])
        if op == '-':
            made = Part('negate', a)
            depend(made, a)
            return made
        return Part('not', a, is_=kinds.BOOL) if op == '!' else Part('invert', a, is_=kinds.INT64)

    def read_choice(self, n):
        test, a, b = n.parts
        made = Part('choice', self.expression(test), self.expression(a), self.expression(b))
        depend(made, made.parts[1])
        depend(made, made.parts[2])
        return made

    def read_step(self, n):
        op, before, target = n.parts
        target = self.expression(target)
        made = Part('step', op, before, target)
        depend(made, target)
        return made if self.is_written(target, self.two(op, target, number(1.0), n), n) else target

    def read_list(self, n): return Part('list', [self.expression(v) for v in n.parts[0]], is_=kinds.ARRAY)

    def read_struct(self, n):
        members = []
        for name, value in n.parts[0]:
            self.hint = name
            value = self.method(value, 'struct') if value.kind == 'function' else self.expression(value)
            self.program.member_writes.append((A_STRUCT, name, value))
            members.append((name, value))
        return Part('struct', members, is_=kinds.STRUCT)

    def read_template(self, n):
        """$"a {b} c" is string("a {0} c", b)."""
        text, given = '', []
        for part in n.parts[0]:
            if isinstance(part, str):
                text += part
            else:
                text += '{%d}' % len(given)
                given.append(self.expression(part))
        return self.library('string', [Part('text', text, at=n.at, is_=kinds.TEXT), *given], n)

    def read_function(self, n): return self.method(n)

    def method(self, n, owner='self'):
        """A function inside of this one, bound to `self`, to the struct in whose braces it stands, or to nobody."""
        function = self.function.declared.get(n.parts[0]) or Function('inside', self.hint, self.function.text, n, self.function)
        self.program.direct.append((STRUCT if owner == 'struct' else self.who, ANYBODY, function))
        function.is_value = True
        self.program.every.append(function)
        Reader(self.program, function).read()
        return Part('method', function, owner, at=n.at, is_=kinds.METHOD)

    # --- Calls
    def read_call(self, n): return self.call_or_new(n.parts[0], n.parts[1], n, False)
    def read_new(self, n): return self.call_or_new(n.parts[0], n.parts[1], n, True)

    def call_or_new(self, what, given, n, is_new):
        function, program = self.function, self.program
        if what.kind == 'name' and what.parts[0] in words.ASK and not is_new:
            return words.ask(self, what.parts[0], given, n)
        self.hint = what.parts[-1] if what.kind in ('name', 'dot') else 'inner'
        arguments = [self.expression(a) for a in given]
        if what.kind == 'name' and what.parts[0] not in function.locals and what.parts[0] not in function.statics:
            name = what.parts[0]
            if name in program.library and not is_new:
                return self.library(name, arguments, n)
            if name in function.declared or name in program.functions:
                return self.script(function.declared.get(name) or program.functions[name], arguments, n, is_new)
            if name in program.names.left_out and not is_new:
                return Part('foreign', name, arguments, at=n.at, is_=kinds.ANY)
            if name == 'variable_get_hash':  # only for a quicker struct_get, which `library` makes of both
                return arguments[0]
            program.unknown.append((name, self.place(n)))
        what = self.expression(what)
        if is_new:
            return Part('new', what, arguments, at=n.at, is_=kinds.STRUCT)
        on = what.parts[0] if what.kind == 'member' else Part('globals', GLOBALS, at=n.at, is_=kinds.STRUCT) if what.kind == 'global' else None
        return Part('run', what, on, arguments, at=n.at, is_=kinds.ANY)

    def script(self, callee, arguments, n, is_new):
        self.function.calls.add(callee)
        self.program.direct.append((STRUCT if is_new else self.who, self.who if is_new else self.other, callee))
        if len(arguments) > len(callee.arguments):
            self.program.long_calls.append((callee, len(arguments), self.place(n)))
        for place in range(len(arguments), len(callee.arguments)):
            if callee.uses_arguments:
                depend(callee.arguments[place], UNDEFINED)
            else:
                arguments.append(self.left_out(callee, place))
        for local, value in zip(callee.arguments, arguments):
            depend(local, value)
        if is_new:
            return Part('new', callee, arguments, at=n.at, is_=kinds.STRUCT)
        made = Part('call', callee, arguments, at=n.at)
        depend(made, callee.answer)
        return made

    def left_out(self, callee, place):
        """What a function gets for an argument that a call leaves out: its default if that is a constant, otherwise undefined."""
        default = callee.node.parts[1][place][1]
        if default and default.kind in ('number', 'text', 'name', 'one', 'dot'):
            part = self.expression(default)
            if part.kind in ('number', 'text', 'bool', 'int64', 'asset'):
                return part
        return UNDEFINED

    def library(self, name, arguments, n):
        program = self.program
        if name == 'struct_get':
            name = 'variable_struct_get'
        is_key = len(arguments) > 1 and arguments[1].kind == 'text'
        if name in ('struct_get_from_hash', 'variable_struct_get') and len(arguments) == 2:
            key = arguments[1]
            if key.kind == 'text':
                made = Part('lenient', arguments[0], key.parts[0], at=n.at, is_=kinds.UNDEFINED)
                program.member_reads.append((made, self.function.text))
                return made
        if name in ('variable_struct_set', 'variable_instance_set') and is_key:
            program.member_writes.append((arguments[0], arguments[1].parts[0], arguments[2]))
        elif name == 'variable_global_set' and arguments[0].kind == 'text':
            variable = program.global_variable(arguments[0].parts[0])
            variable.writes += 1
            depend(variable, arguments[1])
        elif name in ('variable_struct_exists', 'struct_exists', 'variable_instance_exists') and is_key:
            program.asked_for.add(arguments[1].parts[0])
        elif name == 'variable_global_exists' and arguments[0].kind == 'text':
            program.asked_for.add(arguments[0].parts[0])
        elif name == 'int64' and len(arguments) == 1 and arguments[0].kind in ('number', 'int64') and float(arguments[0].parts[0]).is_integer():
            return Part('int64', int(arguments[0].parts[0]), None, at=n.at, is_=kinds.INT64)
        function = program.library[name]
        if not function.least <= len(arguments) <= function.most:
            self.trouble(n, f'{name} cannot take {len(arguments)} arguments')
        made = Part('library', function, arguments, at=n.at)
        if name in ('instance_create_layer', 'instance_create_depth') and len(arguments) == 5:
            program.made_with.append((made, self.function))
        if name in ('min', 'max', 'choose'):
            for argument in arguments:
                depend(made, argument)
        else:
            made.kinds = function.kinds
        return made
