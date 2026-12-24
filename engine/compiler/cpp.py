"""Small things about C++: which names are free, how constants are written, and pieces of text with their type."""
import re
from pathlib import Path

import kinds
from names import OWN

# --- Names that mean something ---------------------------------------------------------------------------------------------------------
# A script can call a thing whatever it likes. Three sorts of names mean something else in C++:
#   words of the language and names of our headers    those get a _ behind them
#   names of the compilers, which begin with __       those get a u in front
#   macros of the system's headers                    the C++ file takes them back, because each system has others: `maybe_macros`

# The words of C++ and of its compilers, and some of C that are there wherever a program looks.
KEYWORDS = set('''alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t class co_await co_return co_yield
compl concept const consteval constexpr constinit const_cast continue decltype default delete do double dynamic_cast else enum explicit export extern false
float for friend goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private protected public register
reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch template this thread_local throw true try typedef typeid
typename typeof union unsigned using virtual void volatile wchar_t while xor xor_eq
_Accum _Alignas _Alignof _Atomic _BitInt _Bool _Complex _Decimal128 _Decimal32 _Decimal64 _ExtInt _Float128 _Float128x _Float16 _Float32 _Float32x _Float64
_Float64x _Fract _Generic _Imaginary _Nonnull _Noreturn _Null_unspecified _Nullable _Nullable_result _Pragma _Sat _Static_assert _Thread_local _Unwind_Resume
assert daylight environ errno int32_t int64_t main optarg opterr optind optopt signgam size_t std stderr stdin stdout timezone tzname uint32_t uint8_t'''.split())
# What generated functions call their own things.
TAKEN = set('at call code game given global here library made native now other own recursion self the_slot the_text beyond'.split())
# Names that generated code makes with a number: test_12 stands in the macros for conditions.
NUMBERED = re.compile(r'(?:case|literal|test)_\d+_*')

ENGINE = Path(__file__).absolute().parents[1]


def headers():
    """The headers of ours that the generated code includes, without comments and texts."""
    found, open_ = {}, ['compiler/direct.h', 'script/native_code.h']
    for name in open_:
        path = ENGINE / name
        if name not in found and path.exists():
            text = path.read_text(encoding='utf-8')
            open_ += re.findall(r'^#include "([^"]+)"', text, re.M)
            found[name] = re.sub(r'//.*|"(?:[^"\\\n]|\\.)*"', '', text)
    return found


def macros_in(text):
    return set(re.findall(r'^\s*#\s*define\s+(\w+)', text, re.M))


def names_in(text):
    """What a header has outside of functions, structs and brackets: the names of all that it declares there, and types of ours.
    Our macros that declare something have its name first in their brackets."""
    text = re.sub(r'^\s*#(?:.*\\\n)*.*|\[\[.*?\]\]', '', text, flags=re.M)
    found, last, statement, is_value = set(), '', [], False
    open_ = []  # every bracket around a word, and whether names in it count all the same
    for word in re.findall(r'\w+|\S', text):
        is_outside = all(counts for _, counts in open_)
        if word in '({' or word == '<' and (last == 'template' or open_ and open_[-1][0] == '<'):
            of_all = word == '{' and ('namespace' in statement or 'enum' in statement and 'class' not in statement)
            open_.append((word, of_all or word == '(' and last.startswith('BEYOND_')))
        elif word in ')}' or word == '>' and open_ and open_[-1][0] == '<':
            open_.pop()
        elif word == ',' and open_ and open_[-1][0] == '(':
            open_[-1] = '(', False
        elif word[0].isalpha() and is_outside and not is_value and last != ':':
            found.add(word)
        if is_outside:
            is_value = word == '=' or is_value and word not in ',;{}'
        statement = [] if word in ';{}' else [*statement, word]
        last = word
    return found


OURS = set().union(*map(macros_in, headers().values()))
RESERVED = KEYWORDS | TAKEN | OURS | {f'{way}_{name}' for way in ('get', 'set') for name in OWN}.union(*map(names_in, headers().values()))
# What means something even where a name stands behind `at.`, `global.` or `own::`: the types there, and what is no name at all.
MEMBERS = KEYWORDS | OURS | {'Global', 'Literal', 'Place'}


def free_name(name, taken=RESERVED, used=()):
    """The name itself if it means nothing else in C++ and is not in use. It gets a _ for every sign that only a text can have. Different
    names stay different: what is called Place_ in a script gets another _ behind it because Place has one."""
    name = re.sub(r'\W|^(?=\d|$)', '_', name, flags=re.ASCII)
    if re.match('u*__', name):
        name = 'u' + name
    if name.rstrip('_') in taken or NUMBERED.fullmatch(name):
        name += '_'
    while name in taken or name in used:
        name += '_'
    return name


# Macros with small letters in the headers of GCC, Clang, MinGW, Emscripten and the kits for consoles.
MACROS = re.compile(r'''M_\w+f?\d*[lx]?|L_(?:ctermid|cuserid|tmpnam(?:_s)?)|(?:_|_w)?P_tmpdir|_\w+_(?:l|nolock)|_?va_(?:arg|copy|end|start)|_crt_va_\w+|
(?:be|le)(?:16|32|64)toh|hto(?:be|le)(?:16|32|64)|(?:f(?:getpos|open|reopen|seeko|setpos|stat|stati|tello)|fpos|off|w?stat|mko?stemps?|tmpfile|creat|open|lseek)64(?:_t)?|
_?(?:cdecl|stdcall|fastcall|thiscall|inline|far|near|huge|pascal|export|interface)|_?(?:alloca|malloca|countof|offsetof|setjmp|onexit)(?:_t)?|
_?w?f?stat(?:i64)?|_ftime(?:_s)?|_timeb|_wfind\w+|_?(?:daylight|timezone|tzname|environ)|_(?:wenviron|doserrno|fmode|iob|osplatform|osver|pw?ctype|wctype|w?pgmptr)|
_(?:threadid|winmajor|winminor|winver)|_?(?:nan|copysign|hypot)[fl]?|_?to(?:ascii|lower|upper)|isascii|iscanonical|iscsymf?|isinff?|isnanf?|issubnormal|isfinite|
_?(?:get|put|unget)w?c(?:har)?|clearerr|ferror|feof|fileno|w?popen|pclose|strn?(?:casecmp|dupa)|strtok_r|wcswcs|matherr|math_errhandling|fpclassify|signbit|
pthread_cleanup_\w+|sched_priority|sys_(?:errlist|nerr|siglist)|linux|unix|major|minor|makedev|small|hyper|_(?:CRT_|ISbit|WConst_)\w*|_GLIBCXX\w+'''.replace('\n', ''))


def maybe_macros(words):
    """Those of the names in a file that a system's header can have a macro for. Taking back one that is not there does nothing."""
    return {word for word in words if word not in OURS and (not re.search('[a-z]', word) or word not in RESERVED and MACROS.fullmatch(word))}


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
NOISE = re.compile(STRINGS.pattern + r'|/\*.*?\*/|//.*')


def words_in(code, without_owners=False):
    """The words of a piece of C++ outside of texts and comments. `without_owners`: only those that no `at.` or `own::` stands before."""
    return set(re.findall(r'(?<![\w.:])[A-Za-z_]\w*' if without_owners else r'\b[A-Za-z_]\w*', NOISE.sub('', code)))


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
