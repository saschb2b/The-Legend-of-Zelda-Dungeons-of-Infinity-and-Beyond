"""What parts and functions do beside giving a value: what they read and change, whether they can fail, who they need.

GameMaker works out the arguments of a call from the last to the first and both sides of an operator from left to right. C++ promises
no order. So where the order can be seen, the compiler puts the parts that come first into variables of their own: see `conflict`."""
import kinds
from library import ACTS, CHANGES, LOOKS, RUNS
from parts import Function, everything_in, parts_of, roots_of

READS_LOCALS, WRITES_LOCALS, READS_VARIABLES, WRITES_VARIABLES, READS_ENGINE, WRITES_ENGINE = 1, 2, 4, 8, 16, 32
EVERYTHING = READS_VARIABLES | WRITES_VARIABLES | READS_ENGINE | WRITES_ENGINE
OF_LIBRARY = {0: 0, LOOKS: READS_VARIABLES | READS_ENGINE, ACTS: READS_VARIABLES | READS_ENGINE | WRITES_ENGINE, CHANGES: EVERYTHING, RUNS: EVERYTHING}
OF_PART = {'local': READS_LOCALS, 'argument': READS_LOCALS, 'global': READS_VARIABLES, 'static': READS_VARIABLES, 'member': READS_VARIABLES,
           'lenient': READS_VARIABLES, 'element': READS_VARIABLES, 'own': READS_VARIABLES | READS_ENGINE, 'foreign': EVERYTHING, 'run': EVERYTHING,
           'with': READS_VARIABLES | READS_ENGINE}
TARGET = {'set': 0, 'change': 1, 'step': 2}


def of_itself(part):
    """What a part touches apart from what is inside of it."""
    kind = part.kind
    if kind == 'library':
        return OF_LIBRARY[part.parts[0].effect]
    if kind in ('call', 'new'):
        return part.parts[0].touches if isinstance(part.parts[0], Function) else EVERYTHING
    if kind in TARGET:
        return WRITES_LOCALS if part.parts[TARGET[kind]].kind == 'local' else WRITES_VARIABLES | WRITES_ENGINE
    return OF_PART.get(kind, 0)


def touches(part):
    """What a part reads and writes, with all that is inside of it."""
    if part.touches is None:
        found = of_itself(part)
        for inner in parts_of(part):
            found |= touches(inner)
        part.touches = found
    return part.touches


def conflict(a, b):
    """Whether it matters which of two parts is worked out first."""
    a, b = touches(a), touches(b)
    return any(a & 2 * reads and b & 3 * reads or b & 2 * reads and a & 3 * reads for reads in (READS_LOCALS, READS_VARIABLES, READS_ENGINE))


# --- Errors --------------------------------------------------------------------------------------------------------------------------

NUMBERS = kinds.NUMBERS | kinds.REFERENCE
SAFE = {'number', 'int64', 'bool', 'text', 'undefined', 'null', 'asset', 'function', 'outside', 'builtin', 'self', 'other', 'globals',
        'argument_count', 'compare', 'not', 'both', 'either', 'differ', 'otherwise', 'choice', 'struct', 'list', 'method', 'static'}


def fails_itself(part):
    """Whether a part can end in an error even if everything inside of it does not."""
    kind, parts = part.kind, part.parts
    if kind in SAFE:
        return False
    if kind == 'local':
        return parts[0].is_unsure
    if kind == 'own':
        if len(parts) > 2 and not (parts[2].kind == 'number' and 0 <= parts[2].parts[0] < parts[1].length):
            return True
        return parts[0] is not None and (not parts[1].type or parts[0].kind not in ('self', 'other') or parts[0].parts[0].what != 'instance')
    if kind == 'two':
        op, a, b = parts
        if op in ('div', '%') and not (b.kind in ('number', 'int64') and abs(b.parts[0]) >= 1):
            return True
        return bool((a.kinds | b.kinds) & ~NUMBERS or not a.kinds or not b.kinds)
    if kind in ('negate', 'invert', 'step'):
        given = parts[-1].kinds
        return bool(given & ~NUMBERS or not given)
    if kind == 'call' or kind == 'new' and isinstance(parts[0], Function):
        return parts[0].fails
    if kind == 'library':
        way = parts[0].way(parts[1])
        return not way or way.fails
    return True


def may_fail(part):
    """Whether working out an expression can end in an error."""
    if part.fails is None:
        part.fails = fails_itself(part) or any(may_fail(inner) for inner in parts_of(part))
    return part.fails


STATEMENTS = {'block', 'set', 'change', 'do', 'if', 'while', 'until', 'repeat', 'for', 'switch', 'break', 'continue', 'return', 'try'}


def fails_as_statement(part):
    """The same for any part of a function, while the functions that it calls are still open."""
    kind, parts = part.kind, part.parts
    if kind in STATEMENTS:
        if kind in ('set', 'change'):
            target, value = parts[TARGET[kind]], parts[-1]
            if target.kind == 'own' or kind == 'change' and parts[0] != '??':
                return bool(value.kinds & ~NUMBERS or not value.kinds) or kind == 'change' and bool(target.kinds & ~NUMBERS or not target.kinds)
        return False
    return kind == 'throw' or kind == 'with' and bool(parts[0].kinds & kinds.TEXT) or kind != 'with' and fails_itself(part)


# --- Functions -----------------------------------------------------------------------------------------------------------------------


def spread(functions, first, of_callee):
    """Functions call each other. `first` is what each of them does by itself, `of_callee` adds what comes from one that it calls."""
    changed = True
    while changed:
        changed = False
        for function in functions:
            found = first[function]
            for callee in function.calls:
                found = of_callee(found, first[callee])
            if found != first[function]:
                first[function], changed = found, True
    return first


def look_at_functions(program):
    """What each function touches, whether it can fail, whether it can lead back to itself, and whether it needs `self` and `other`."""
    every = program.every
    # string() of a struct calls its method toString if it has one. Two structs of the library Input do, but these only read.
    if not any(name == 'toString' for _, name, _ in program.member_writes):
        program.library['string'].effect, program.library['string'].looks_at_self = LOOKS, False
    for function in every:
        function.touches, function.fails = 0, False
    parts = {function: list(everything_in(function)) for function in every}
    first = {}
    for function in every:
        found = READS_VARIABLES | WRITES_VARIABLES if function.first else 0
        for part in parts[function]:
            found |= of_itself(part)
        first[function] = found & EVERYTHING
    for function, found in spread(every, first, lambda a, b: a | b).items():
        function.touches = found

    find_circles(every)
    # Writing a variable of `self` cannot fail, although reading it can.
    targets = {p.parts[0] for function in every for p in parts[function] if p.kind == 'set' and p.parts[0].kind == 'member'}
    targets = {target for target in targets if target.parts[0].kind in ('self', 'other')}
    fails = {function: function.is_recursive or any(fails_as_statement(p) for p in parts[function] if p not in targets) for function in every}
    for function, found in spread(every, fails, lambda a, b: a or b).items():
        function.fails = found
    find_needs(program)


def find_circles(functions):
    """Marks the functions that can lead back to themselves by direct calls (Tarjan's strongly connected components)."""
    number, low, open_, is_open = {}, {}, [], set()
    for start in functions:
        if start in number:
            continue
        work = [(start, iter(start.calls))]
        number[start] = low[start] = len(number)
        open_.append(start), is_open.add(start)
        while work:
            function, callees = work[-1]
            for callee in callees:
                if callee not in number:
                    number[callee] = low[callee] = len(number)
                    open_.append(callee), is_open.add(callee)
                    work.append((callee, iter(callee.calls)))
                    break
                if callee in is_open:
                    low[function] = min(low[function], number[callee])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[function])
                if low[function] == number[function]:
                    circle = []
                    while not circle or circle[-1] is not function:
                        circle.append(open_.pop())
                        is_open.discard(circle[-1])
                    for one in circle:
                        one.is_recursive = len(circle) > 1 or one in one.calls


def find_needs(program):
    """`self` and `other` are only passed to functions that ask for them or that call one which does."""
    calls = {}
    for function in program.every:
        found = calls[function] = []

        def look(part, depth):
            """`depth` counts the `with` blocks around. In the first one `other` is what `self` is outside."""
            kind, parts = part.kind, part.parts
            def need(self, other=False):
                function.needs_self |= self and depth == 0 or other and depth == 1
                function.needs_other |= other and depth == 0
            if kind in ('self', 'run') or kind == 'method' and parts[1] == 'self':
                need(True)
            elif kind == 'other':
                need(False, True)
            elif kind == 'foreign':
                need(True, True)
            elif kind == 'library' and parts[0].wants_self(parts[1]):
                need(True, parts[0].effect == RUNS)
            elif kind == 'new' and not isinstance(parts[0], Function):
                need(True)
            elif kind in ('call', 'new'):
                found.append((parts[0], depth, kind == 'new'))
            elif kind == 'with':
                look(parts[0], depth)
                look(parts[1], depth + 1)
                return
            for inner in parts_of(part):
                look(inner, depth)

        for root in roots_of(function):
            look(root, 0)
    changed = True
    while changed:
        changed = False
        for function in program.every:
            before = function.needs_self, function.needs_other
            for callee, depth, is_new in calls[function]:
                if is_new:  # its `self` is the new struct, its `other` the `self` of here
                    function.needs_self |= callee.needs_other and depth == 0
                else:
                    function.needs_self |= callee.needs_self and depth == 0 or callee.needs_other and depth == 1
                    function.needs_other |= callee.needs_other and depth == 0
            changed |= before != (function.needs_self, function.needs_other)
