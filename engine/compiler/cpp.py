"""Small things about C++: which names are free, how constants are written, and pieces of text with their type."""
import re
from pathlib import Path

import kinds
from names import OWN

KEYWORDS = set('''alignas alignof and and_eq asm auto bitand bitor bool break case catch char char16_t char32_t class compl const constexpr const_cast continue
decltype default delete do double dynamic_cast else enum explicit export extern false float for friend goto if inline int long mutable namespace new noexcept
not not_eq nullptr operator or or_eq private protected public register reinterpret_cast return short signed sizeof static static_assert static_cast struct
switch template this thread_local throw true try typedef typeid typename typeof union unsigned using virtual void volatile wchar_t while xor xor_eq
linux unix assert errno stdin stdout stderr main int64_t int32_t uint32_t size_t std'''.split())
# What generated functions call their own things, and the types that they use.
TAKEN = set('''at here self other global given code own library beyond native game now the_text the_slot
Value Struct Instance Array Text Method Ref Thing Kind Call Slot Name'''.split())


def names_in(header):
    """Every name that a header of ours gives to a function, type, macro or constant."""
    text = header.read_text(encoding='utf-8')
    found = set(re.findall(r'\b([A-Za-z_]\w*)\s*\(', text)) | set(re.findall(r'(?:struct|class|namespace|#define|using)\s+(\w+)', text))
    return found | set(re.findall(r'constexpr\s+\w+\s+(\w+)', text)) | {f'{way}_{name}' for way in ('get', 'set') for name in OWN}


ENGINE = Path(__file__).absolute().parents[1]
HEADERS = 'script/native_values.h', 'script/native_access.h', 'script/native_calls.h', 'compiler/direct.h'
RESERVED = KEYWORDS | TAKEN | set().union(*(names_in(ENGINE / header) for header in HEADERS))


def free_name(name, taken=RESERVED):
    """The name itself if C++ allows it. It gets a _ for every sign that only a text can have, and one behind it if it means something else."""
    name = re.sub(r'\W|^(?=\d|$)', '_', name, flags=re.ASCII)
    while name in taken:
        name += '_'
    return name


def new_name(name, taken):
    """The name, or the first of name_2, name_3 … that nobody has."""
    n, wanted = 1, name
    while name in taken:
        n += 1
        name = f'{wanted}_{n}'
    return name


# How tightly an expression holds together, from a name or a call to a choice.
NAME, SIGN, PRODUCT, SUM, SHIFT, ORDER, EQUAL, BIT_AND, BIT_XOR, BIT_OR, AND, OR, CHOICE = range(13)


class Code:
    """A piece of C++. `type` is one of
      double, bool, int64_t   the types of C++
      int, whole              a constant of the script: a whole number, or one that is an int64 in GML
      Value                   a new value                  local   a variable of the function that holds a Value
      lent                    a `const Value&` to a place that others can change
      fixed                   a `const Value&` that never changes, or something that turns into one
      Asset, void
      Struct                  a struct or an instance as the owner of a variable"""
    __slots__ = ('text', 'type', 'level')

    def __init__(self, text, type, level=NAME):
        self.text, self.type, self.level = text, type, level

    def within(self, level):
        """In brackets if it holds together less tightly than its place needs."""
        return self.text if self.level <= level else f'({self.text})'


# The type of a variable that keeps such a piece.
KEPT = {'int': 'double', 'whole': 'int64_t', 'double': 'double', 'bool': 'bool', 'int64_t': 'int64_t'}


def type_of(found):
    """The C++ type for a variable or an answer that can have these kinds."""
    return {kinds.REAL: 'double', kinds.BOOL: 'bool', kinds.INT64: 'int64_t'}.get(found, 'Value')


def number(value):
    if value != value:
        return Code('kNaN', 'double')
    if value in (float('inf'), float('-inf')):
        return Code('kInfinity', 'double') if value > 0 else Code('-kInfinity', 'double', SIGN)
    level = SIGN if str(value)[0] == '-' else NAME
    if value == int(value) and abs(value) < 2 ** 31 and str(value) != '-0.0':
        return Code(str(int(value)), 'int', level)
    return Code(repr(float(value)), 'double', level)


def as_double(code):
    """A whole constant beside another one, so that C++ does not calculate with whole numbers."""
    return Code(code.text + '.0', 'double', code.level) if code.type == 'int' and code.text.lstrip('-').isdigit() else code


LETTERS = {'\n': '\\n', '\t': '\\t', '\r': '\\r', '"': '\\"', '\\': '\\\\'}


def text(content):
    """A text in quotes. Letters beyond ASCII stay as they are, control characters become octal numbers of three digits."""
    return '"' + ''.join(LETTERS.get(c) or (c if c >= ' ' and c != '\x7f' else f'\\{ord(c):03o}') for c in content).replace('??', '?\\?') + '"'


STRINGS = re.compile(r'"(?:[^"\\]|\\.)*"')


TAIL = re.compile(r';  (?:// \d+|(?:TRY_)?CHECK\([^()]*\);)$')


def wrapped(line, width=150):
    """A long line in several ones. It breaks behind a comma or an operator, as far outside as possible, never inside of a text.
    What stands behind a statement does not count."""
    indent = len(line) - len(line.lstrip())
    tail = TAIL.search(line)
    tail = len(tail[0]) - 1 if tail else 0
    lines = []
    while len(line) - tail > width:
        texts = [m.span() for m in STRINGS.finditer(line)]
        depth, best, i = 0, None, indent
        while i < width:
            if texts and i == texts[0][0]:
                i = texts.pop(0)[1]
                continue
            c = line[i]
            depth += (c in '([{') - (c in ')]}')
            if c == ' ' and i > indent + 40 and (line[i - 1] in ',;{' or line[i - 2:i] in ('&&', '||', ' ?', ' :')) and (best is None or depth <= best[0]):
                best = depth, i
            i += 1
        if best is None:
            break
        lines.append(line[:best[1]].rstrip())
        line = ' ' * (indent + 4) + line[best[1]:].lstrip()
    return lines + [line]
