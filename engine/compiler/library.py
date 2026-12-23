"""What the compiler knows about the functions of the library, read from library.txt and direct.h."""
import re
from pathlib import Path

import kinds

EFFECTS = {'free': 0, 'looks': 1, 'acts': 2, 'changes': 3, 'runs': 4}
FREE, LOOKS, ACTS, CHANGES, RUNS = range(5)


class Way:
    """A short way to a function, from direct.h: the types of its arguments and its answer, whether it can fail, and whether it wants `self`."""

    def __init__(self, types, answer, fails):
        self.takes_self = bool(types) and types[0] == 'Struct&'
        self.types, self.answer, self.fails = types[self.takes_self:], answer, fails

    def fits(self, arguments):
        return len(self.types) == len(arguments) and all(
            type in ('const Value&', 'bool') or type == 'double' and part.kinds == kinds.REAL or type == 'Asset' and part.kind == 'asset'
            for type, part in zip(self.types, arguments))


class LibraryFunction:
    __slots__ = ('name', 'least', 'most', 'effect', 'kinds', 'looks_at_self', 'ways')

    def __init__(self, name, least, most, effect, answer, looks_at_self):
        self.name, self.least, self.most, self.effect, self.kinds, self.looks_at_self = name, least, most, effect, answer, looks_at_self
        self.ways = []

    def way(self, arguments):
        """The short way that takes these arguments, None if they need the function itself."""
        return next((way for way in self.ways if way.fits(arguments)), None)

    def wants_self(self, arguments):
        way = self.way(arguments)
        return way.takes_self if way else self.looks_at_self


WAY = re.compile(r'^inline (double|bool|Value) (\w+)\(([^()]*)\) \{(  // can fail)?', re.MULTILINE)


def read(folder=Path(__file__).parent):
    """{name: LibraryFunction}"""
    functions = {}
    for line in (folder / 'library.txt').read_text(encoding='utf-8').splitlines():
        if not line.strip() or line[0] == '#':
            continue
        if not line[0].isspace():
            head, line = line.split(':', 1)
            effect, answer = head.split()
        for word in line.split():
            name, counts = word.rstrip('*').split('/')
            least, dash, most = counts.partition('-')
            most = int(most) if most else 0x7FFF if dash else int(least)
            functions[name] = LibraryFunction(name, int(least), most, EFFECTS[effect], kinds.of(answer), word[-1] == '*')
            functions[name.replace('color', 'colour')] = functions[name]
    for answer, name, arguments, fails in WAY.findall((folder / 'direct.h').read_text(encoding='utf-8')):
        if name in functions:
            functions[name].ways.append(Way([argument.rsplit(' ', 1)[0] for argument in arguments.split(', ')], answer, bool(fails)))
    return functions
