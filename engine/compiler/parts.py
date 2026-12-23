"""What the compiler makes of the scripts: parts, the variables they name and the functions they stand in.

A Part is an expression or a statement. Kinds of parts and what they consist of:
  constants    number n name | int64 n (enum, name) | bool b | text s | undefined | null | asset Asset | function Function | outside name | builtin name
               (a function as a value: one of ours, one that only the game file has, one of the library)
  who          self Who | other Who | globals
  variables    local Local | global Variable | static Static | own whom Own [index] | member whom name | element array index
               lenient whom name (undefined if it is missing) | argument index | argument_count
  calls        call Function [arguments] | foreign name [arguments] | library LibraryFunction [arguments]
               run what on [arguments] ('on' is None for a function without an owner) | new Function-or-Part [arguments]
  made         struct [(name, value)] | list [values] | method Function owner ('self', 'struct' or 'nobody')
  calculating  two op a b | compare op a b | negate a | invert a | not a | both a b | either a b | differ a b | otherwise a b
               choice test a b | step op before target
  statements   block [..] | set target value | change op target value | do expression | if test yes no | while test body | until body test
               repeat count body | for start test step body | with whom body | switch value [(case, [..])] | break | continue
               return value | throw value | try body Local handler
`whom` is None for GameMaker's variables that belong to nobody.
"""
import gml
import kinds


class Part(gml.Node):
    """`kinds` is the set of kinds that an expression can have, `users` are those whose kinds depend on it. `touches` and `fails` are
    for effects.py, `locals` for locals.py."""
    __slots__ = ('kinds', 'users', 'touches', 'fails', 'locals')

    def __init__(self, kind, *parts, at=0, end=0, is_=0):
        self.kind, self.parts, self.at, self.end, self.kinds, self.users = kind, parts, at, end, is_, None
        self.touches = self.fails = self.locals = None


class Variable:
    """Something that keeps a value. All members of the same name share one. `read_at` is a place where it is read."""
    __slots__ = ('name', 'kinds', 'users', 'writes', 'read_at')

    def __init__(self, name):
        self.name, self.kinds, self.users, self.writes, self.read_at = name, 0, None, 0, None


class Local(Variable):
    """A local variable or an argument (then `place` is its number). `cname` and `type` are its name and type in C++."""
    __slots__ = ('place', 'default', 'cname', 'is_unsure', 'type')

    def __init__(self, name, place=-1):
        super().__init__(name)
        self.place, self.default, self.cname, self.is_unsure, self.type = place, None, name, False, ''


class Static(Variable):
    __slots__ = ('function', 'place', 'cname')

    def __init__(self, name, function, place):
        super().__init__(name)
        self.function, self.place, self.cname = function, place, name


class Who:
    """What is known about `self` or `other`: an 'instance', a 'struct', or 'any' of both. For a function that is only called directly it
    is what its callers have, and '' until they are known."""
    __slots__ = ('what',)

    def __init__(self, what=''):
        self.what = what

    def join(self, other):
        """True if that has changed something."""
        before = self.what
        if other.what and self.what != other.what:
            self.what = 'any' if self.what else other.what
        return before != self.what

    @property
    def kinds(self):
        return {'instance': kinds.INSTANCE, 'struct': kinds.STRUCT}.get(self.what, kinds.INSTANCE | kinds.STRUCT)


INSTANCE, STRUCT, ANYBODY, GLOBALS = Who('instance'), Who('struct'), Who('any'), Who('struct')


class Function:
    """A piece of code: an 'event', the 'start' code of a script or room, or a 'script' function, or one 'inside' of another."""

    def __init__(self, what, name, text, node, outer=None):
        self.what, self.name, self.text, self.node, self.outer = what, name, text, node, outer
        self.arguments = [Local(name, place) for place, (name, _) in enumerate(node.parts[1])] if node.kind == 'function' else []
        self.locals, self.statics = {local.name: local for local in self.arguments}, {}
        self.declared = {}                    # the functions with a name inside of it
        self.parent, self.is_constructor = None, False
        self.body = None
        self.answer = Variable(name)          # the kinds of what it returns
        self.calls = set()                    # the functions of ours that it calls
        self.is_value = False                 # somebody can call it without the compiler knowing
        self.uses_arguments = False           # argument[n] or argument_count
        self.needs_self = self.needs_other = False
        self.self_is, self.other_is = Who(), Who()
        self.first = []                       # the static variables with their first values
        self.reaches_end = True               # it can come to its end without a `return`
        self.touches, self.fails, self.is_recursive = 0, False, False  # for effects.py

    @property
    def place(self):
        return self.text.place(self.node)


def parts_of(part):
    """The parts right inside of a part, also those in lists."""
    open_ = list(part.parts)
    if part.kind == 'run' and part.parts[0].kind == 'member':
        del open_[1]  # it is a part of the first one as well: a.b().c().d() would take twice as long with every call
    for thing in open_:
        if isinstance(thing, (list, tuple)):
            open_.extend(thing)
        elif isinstance(thing, Part):
            yield thing


def roots_of(function):
    """The trees that a function consists of."""
    roots = [function.body, *(value for _, value in function.first if value), *(a.default for a in function.arguments if a.default)]
    return roots + [function.parent] if function.parent else roots


def everything_in(function):
    open_ = roots_of(function)
    while open_:
        part = open_.pop()
        yield part
        open_.extend(parts_of(part))


def depend(user, source):
    """The kinds of `source` are among those of `user`, or matter for them."""
    if source.users is None:
        source.users = [user]
    else:
        source.users.append(user)


def number(value, at=0, name=None):
    """A constant. `name` is the one that GameMaker has for it, if the script used that."""
    return Part('number', value, name, at=at, is_=kinds.REAL)


A_STRUCT = Part('struct', [], is_=kinds.STRUCT)
UNDEFINED = Part('undefined', is_=kinds.UNDEFINED)
AN_ARRAY = Part('array', is_=kinds.ARRAY)
