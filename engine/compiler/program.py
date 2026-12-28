"""The whole game as the compiler sees it: every function, every global variable, every member."""
import re

import gml
import kinds
from names import CONSTANTS, FROM_DATA, LOOKS_LIKE_A_CONSTANT, NOT_THERE, OWN
from parts import ANYBODY, GLOBALS, Function, Variable, Who, everything_in
from reader import UNKNOWN_ENUM, Reader
from source import EVENTS
from words import Words


class Program:
    """`report(place, why)` hears about everything that is wrong."""

    def __init__(self, texts, names, library, report, words=None):
        self.texts, self.names, self.library, self.report = texts, names, library, report
        self.words = words or Words()                   # what Say("play.curse.buy") can say
        self.functions, self.every, self.enums = {}, [], {}
        self.globals, self.globalvars = {}, set()
        self.of_instances, self.of_structs = {}, {}     # the members of all instances and of all structs by name
        self.direct = []                                # calls of our own functions: (caller's self, caller's other, function)
        self.member_reads, self.member_writes = [], []  # every use of a member, for the time when all owners are known
        self.own_elements = []                          # alarm[2]
        self.made_with = []                             # instance_create_layer(…, {hp: 5}): (the call, its function)
        self.long_calls = []                            # calls with more arguments than the function names
        self.unknown = []                               # calls of a name that has to be a variable, because there is no such function
        self.asked_for = set()                          # variables that a script asks for with variable_struct_exists and the like
        for text in texts:
            self.find_functions(text)
        for name, function in self.functions.items():
            function.is_value = name in names.used_outside or names.is_left_out(name)  # interpreted code can call it, with anything
        self.find_enums()
        for function in list(self.every):
            Reader(self, function).read()
        for callee, count, place in self.long_calls:
            if not callee.uses_arguments:
                report(place, f'{callee.name} cannot take {count} arguments')
        self.find_owners()
        self.find_first_values()

    # --- What stands at the top of the texts
    def find_functions(self, text):
        if text.what == 'event':
            wrong = self.wrong_event(text)
            if wrong:
                return self.report(text.shown, wrong)
            function = Function('event', f'{text.owner}_{text.event}', text, text.tree)
            function.self_is = function.other_is = Who('instance')
        else:
            function = Function('start', f'{text.owner}_start' if text.what == 'script' else f'{text.owner}_{text.event}', text, text.tree)
            function.self_is = function.other_is = GLOBALS
        self.every.append(function)
        for node in text.tree.parts[0] if text.what == 'script' else ():
            name = node.parts[0] if node.kind == 'function' else None
            if name in self.functions:
                self.report(text.place(node), f'the function {name} is already in {self.functions[name].place}')
            elif name and name not in self.library:  # a function of the library takes the place of one with the same name
                self.functions[name] = Function('script', name, text, node, function)
                self.every.append(self.functions[name])
                self.functions[name].uses_arguments = bool(ARGUMENTS.search(text.text, node.at, node.end))

    def wrong_event(self, text):
        event, _, number = text.event.partition('_')
        if text.owner not in self.names.objects:
            return f'there is no object {text.owner}'
        if event not in EVENTS or not (number in self.names.objects if event == 'Collision' else number.isdigit()):
            return f'there is no event {text.event}'

    def find_enums(self):
        found = {}
        for text in self.texts:
            if 'enum' in text.text or 'globalvar' in text.text:
                for node in sorted(walk(text.tree), key=lambda node: node.at):
                    if node.kind == 'enum' and node.parts[0] in found and node.parts[0] != UNKNOWN_ENUM:
                        first, at = found[node.parts[0]]
                        self.report(text.place(node), f'the enum {node.parts[0]} is already in {first.place(at)}')
                    elif node.kind == 'enum':
                        found[node.parts[0]] = (text, node)
                    elif node.kind == 'globalvar':
                        self.globalvars.update(node.parts[0])

        def value_of(node, text, own):
            """The whole number that an expression of constants stands for."""
            if node.kind == 'number':
                return int(node.parts[0])
            if node.kind == 'name' and node.parts[0] in own:
                return own[node.parts[0]]
            if node.kind == 'name' and node.parts[0] in CONSTANTS:
                return int(CONSTANTS[node.parts[0]])
            if node.kind == 'dot' and node.parts[0].kind == 'name' and node.parts[0].parts[0] in found:
                members = members_of(node.parts[0].parts[0])
                if node.parts[1] in members:
                    return members[node.parts[1]]
            if node.kind == 'one' and node.parts[0] == '-':
                return -value_of(node.parts[1], text, own)
            if node.kind == 'two' and node.parts[0] in ('+', '-', '*', '|', '&', '<<', '>>'):
                a, b = value_of(node.parts[1], text, own), value_of(node.parts[2], text, own)
                return {'+': a + b, '-': a - b, '*': a * b, '|': a | b, '&': a & b, '<<': a << b if b >= 0 else 0, '>>': a >> b if b >= 0 else 0}[node.parts[0]]
            self.report(text.place(node), 'the value of an enum has to be a whole constant')
            return 0

        def members_of(name):
            if name not in self.enums:
                text, node = found[name]
                members = self.enums[name] = {}
                last = -1
                for member, value in node.parts[1]:
                    last = members[member] = last + 1 if value is None else value_of(value, text, members)
            return self.enums[name]

        for name in found:
            members_of(name)

    def find_owners(self):
        """Who `self` and `other` are in the functions, then what the names of members mean."""
        for function in self.every:
            if function.is_value and function.what == 'script':
                function.other_is.join(ANYBODY)
                if not function.is_constructor:
                    function.self_is.join(ANYBODY)
        self.spread_owners()
        for function in self.every:  # nobody calls them, except perhaps by a name that a script puts together
            for who in (function.self_is, function.other_is):
                who.what = who.what or 'any'
        self.spread_owners()
        for part, _ in self.member_reads:
            whom, name = part.parts
            own = OWN.get(name)
            if part.kind == 'member' and whom.kind in ('self', 'other') and own and own.of_instance and whom.parts[0].what == 'instance':
                part.kind, part.parts, part.kinds = 'own', (whom, own), own.kinds
        for part in self.own_elements:
            whom = part.parts[0]
            if whom and whom.kind != 'asset' and not (whom.kind in ('self', 'other') and whom.parts[0].what == 'instance'):
                part.kinds = kinds.ANY  # it can be a struct with an array of this name

    def spread_owners(self):
        """From the callers to those that they call."""
        changed = True
        while changed:
            changed = False
            for self_is, other_is, callee in self.direct:
                changed |= callee.self_is.join(self_is) | callee.other_is.join(other_is)

    def find_first_values(self):
        """The struct behind instance_create_layer(…, {hp: 5}) sets variables of the new instance."""
        for call, function in self.made_with:
            given = call.parts[1][-1]
            structs = [given]
            if given.kind == 'local':
                local = given.parts[0]
                values = [s.parts for s in everything_in(function) if s.kind == 'set' and s.parts[0].kind == 'local']
                structs = [value for target, value in values if target.parts[0] is local] if local.place < 0 else [given]
            for struct in structs:
                if struct.kind == 'struct':
                    self.member_writes += [(call, name, value) for name, value in struct.parts[0] if name not in OWN]
                else:
                    self.report(function.text.place(call), 'write a struct in curly braces: the compiler has to see which variables the new instance gets')

    # --- Variables that everybody shares
    def global_variable(self, name):
        if name not in self.globals:
            self.globals[name] = Variable(name)
        return self.globals[name]

    def member_variable(self, name, of_structs):
        """The variable that a member with this name is, one for all structs and another one for all instances."""
        table = self.of_structs if of_structs else self.of_instances
        if name not in table:
            variable = table[name] = Variable(name)
            if of_structs and name in FROM_DATA:
                variable.kinds, variable.writes = FROM_DATA[name], 1
            elif not of_structs and name in OWN:
                variable.kinds, variable.writes = OWN[name].kinds, 1
        return table[name]

    def report_missing(self):
        """What nobody ever sets, unless a script knows that it may be missing."""
        place = lambda variable: variable.read_at[0].place(variable.read_at[1])
        functions = set()
        for name, called_at in self.unknown:
            if not any(name in table and table[name].writes for table in (self.of_structs, self.of_instances, self.globals)):
                functions.add(name)
                self.report(called_at, f'there is no function {name}')
        for function in self.every:
            for name, variable in function.locals.items():
                if not variable.writes and variable.place < 0 and variable.read_at:
                    self.report(place(variable), f'the local variable {name} never gets a value')
        written = {name for _, name, _ in self.member_writes}
        for part, text in self.member_reads:
            whom, name = part.parts
            if part.kind == 'member' and not whom.kinds and name not in written:  # in a function that nobody calls
                variable = self.member_variable(name, True)
                variable.read_at = variable.read_at or (text, part)
        for name in sorted({*self.of_structs, *self.of_instances}):
            both = [table[name] for table in (self.of_structs, self.of_instances) if name in table]
            read = next((v for v in both if v.read_at), None)
            if not read or any(v.writes for v in both) or name in functions or name in self.asked_for:
                continue
            if name in NOT_THERE:
                self.report(place(read), f"this engine does not have GameMaker's variable {name}")
            elif LOOKS_LIKE_A_CONSTANT.match(name):
                self.report(place(read), f'compiler/constants.txt has no {name}')
            else:
                self.report(place(read), f'nothing ever sets {name}')
        for name, variable in sorted(self.globals.items()):
            if variable.read_at and not variable.writes and name not in self.asked_for:
                self.report(place(variable), f'nothing ever sets global.{name}')


# How a function asks for all of its arguments, however many a call has.
ARGUMENTS = re.compile(r'\bargument(\d+|_count|\s*\[)')


def walk(node):
    """All nodes of a tree of gml.py."""
    open_ = [node]
    while open_:
        node = open_.pop()
        if isinstance(node, gml.Node):
            yield node
            open_.extend(node.parts)
        elif isinstance(node, (list, tuple)):
            open_.extend(node)
