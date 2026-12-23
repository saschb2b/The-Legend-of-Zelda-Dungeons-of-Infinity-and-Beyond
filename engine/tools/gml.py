"""Read GameMaker's language (GML) into a tree.

  read_macros(text, macros, name)   put the macros of a text into a dictionary, as lists of tokens
  parse(text, macros, name)         a Node of kind 'block' for a whole file

Kinds of nodes and their parts:
  statements   block [..] | var [(name, value)] | static [(name, value)] | globalvar [names] | set op target value
               if test yes no | while test body | until body test | repeat count body | for start test step body | with who body
               switch value [(case value or None, [..])] | break | continue | exit | return value | throw value | delete value
               try body (name, body) finally | function … | enum name [(name, value)] | do expression
  expressions  number n | text s | name n | dot whom name | at sign whom [places] | call what [arguments] | new what [arguments]
               two op a b | one op a | choice test yes no | list [..] | struct [(name, value)] | step op before target
               function name [(name, default)] parent constructor body | template [parts]

`at` and `end` of a node are its place in the text. What comes from a macro has the place where the macro stands.
"""
import re


class Trouble(Exception):
    """A text that cannot be read. `at` is the place in it."""

    def __init__(self, name, text, at, why):
        self.name, self.line, self.why = name, text.count('\n', 0, at) + 1, why
        super().__init__(f'{name}:{self.line}: {why}')


class Node:
    __slots__ = ('kind', 'parts', 'at', 'end')

    def __init__(self, kind, *parts, at=0, end=0):
        self.kind, self.parts, self.at, self.end = kind, parts, at, end

    def __repr__(self):
        return f'({self.kind} {" ".join(map(repr, self.parts))})'

    def __iter__(self):
        return iter(self.parts)


# ---- Tokens ---------------------------------------------------------------------------------------------------------------------

SIGNS = sorted('''??= ... <<= >>= && || ^^ ?? += -= *= /= %= |= &= ^= ++ -- == != <> <= >= << >> :=
 + - * / % < > = ! ~ & | ^ ? : ; , . ( ) [ ] { }'''.split(), key=len, reverse=True)
WORDS = {'and': '&&', 'or': '||', 'xor': '^^', 'not': '!', 'begin': '{', 'end': '}', 'mod': '%'}
KEYWORDS = set('''if then else while do until for repeat with switch case default break continue exit return var static globalvar function
 enum new delete try catch finally throw constructor div'''.split())
TOKEN = re.compile(r'''
  (?P<skip>  \s+ | //[^\n]* | /\*.*?(?:\*/|\Z) | \#(?:region|endregion)\b[^\n]* )
| (?P<name>  [A-Za-z_]\w* )
| (?P<hex>   0[xX][0-9A-Fa-f_]+ | \$[0-9A-Fa-f][0-9A-Fa-f_]* | 0[bB][01_]+ )
| (?P<number> (?:\d[\d_]*\.?[\d_]*|\.\d[\d_]*)(?:[eE][+-]?\d+)? )
| (?P<text>  "(?:[^"\\]|\\.)*" )
| (?P<plain> @"[^"]*" | @'[^']*' )
| (?P<template> \$"(?:[^"\\{]|\\.|\{[^}]*\})*" )
| (?P<macro> \#macro[ \t]+(?:\w+:)?\w+[ \t]*(?:\\\r?\n|[^\n])* )
| (?P<colour> \#[0-9A-Fa-f]{6}\b )
| (?P<sign>  SIGNS )
'''.replace('SIGNS', '|'.join(map(re.escape, SIGNS))), re.X | re.S)
MACRO = re.compile(r'#macro[ \t]+(?:\w+:)?(\w+)[ \t]*(.*)', re.S)
ACCESSOR = re.compile(r'\s*([|?#@$])')
ESCAPES = {'n': '\n', 't': '\t', 'r': '\r', 'v': '\v', 'b': '\b', 'f': '\f', 'a': '\a', '0': '\0'}


class Token:
    """`op` is the sign or the word, and None for everything that is neither."""
    __slots__ = ('kind', 'value', 'at', 'end', 'op')

    def __init__(self, kind, value, at, end, op=None):
        self.kind, self.value, self.at, self.end, self.op = kind, value, at, end, op

    def __repr__(self):
        return {'over': 'the end'}.get(self.kind, repr(self.value))


def unescape(s):
    if '\\' not in s:
        return s

    def one(m):
        c = m[1]
        if c[-1] == '\n':
            return ''
        return chr(int(c[1:], 16)) if c[0] in 'ux' and len(c) > 1 else ESCAPES.get(c, c)
    return re.sub(r'\\(u[0-9A-Fa-f]+|x[0-9A-Fa-f]+|\r?\n|.)', one, s, flags=re.S)


def whole(word):
    word = word.replace('_', '')
    return int(word[1:], 16) if word[0] == '$' else int(word, 0)


def words(text, macros=None, name='', start=0, stop=None):
    """The tokens of a text. Macros found on the way go into `macros`."""
    out = []
    add, match, at, stop = out.append, TOKEN.match, start, len(text) if stop is None else stop
    while at < stop:
        m = match(text, at, stop)
        if not m:
            raise Trouble(name, text, at, f'cannot read {text[at:at + 20]!r}')
        kind, begin, at = m.lastgroup, at, m.end()
        if kind == 'skip':
            continue
        value = m[0]
        if kind == 'name':
            if value in KEYWORDS:
                add(Token('word', value, begin, at, value))
            elif value in WORDS:
                add(Token('sign', WORDS[value], begin, at, WORDS[value]))
            else:
                add(Token('name', value, begin, at))
        elif kind == 'sign':
            if value == '[' and out and (out[-1].kind == 'name' or out[-1].op in (')', ']')):
                accessor = ACCESSOR.match(text, at, stop)
                if accessor:
                    value, at = '[' + accessor[1], accessor.end()
            add(Token('sign', value, begin, at, value))
        elif kind == 'number':
            digits = value.replace('_', '')
            is_long = digits.isdigit() and int(digits) >= 2 ** 31  # an int64: a double could not hold all of them
            add(Token('number', int(digits) if is_long else float(digits), begin, at))
        elif kind == 'text':
            add(Token('text', unescape(value[1:-1]), begin, at))
        elif kind == 'hex':
            add(Token('number', whole(value), begin, at))
        elif kind == 'plain':
            add(Token('text', value[2:-1], begin, at))
        elif kind == 'colour':
            rgb = int(value[1:], 16)
            add(Token('number', (rgb & 255) << 16 | rgb & 0xff00 | rgb >> 16, begin, at))
        elif kind == 'macro':
            if macros is not None:
                macro = MACRO.match(value)
                macros[macro[1]] = words(re.sub(r'\\\r?\n', '\n', macro[2]), None, name)
        else:  # template: texts and lists of tokens in turn
            parts, last = [], begin + 2
            for hole in re.finditer(r'\\.|\{([^}]*)\}', text[last:at - 1], re.S):
                if hole[1] is None:
                    continue
                inside = begin + 2 + hole.start()
                parts += [unescape(text[last:inside]), words(text, None, name, inside + 1, begin + 1 + hole.end())]
                last = begin + 2 + hole.end()
            add(Token('template', parts + [unescape(text[last:at - 1])], begin, at))
    return out


def expand(tokens, macros, inside=()):
    """Puts the texts of the macros into their places. A name after a point is a variable and no macro."""
    out = []
    for token in tokens:
        if token.kind == 'name' and token.value in macros and token.value not in inside and not (out and out[-1].op == '.'):
            for t in expand(macros[token.value], macros, (*inside, token.value)):
                out.append(Token(t.kind, t.value, token.at, token.end, t.op))
        else:
            out.append(token)
    return out


# ---- The tree -------------------------------------------------------------------------------------------------------------------

ASSIGN = {'=': '=', ':=': '=', '+=': '+', '-=': '-', '*=': '*', '/=': '/', '%=': '%', '&=': '&', '|=': '|', '^=': '^', '<<=': '<<', '>>=': '>>', '??=': '??'}
LEVELS = [['??'], ['||'], ['^^'], ['&&'], ['<', '<=', '>', '>=', '==', '=', '!=', '<>'], ['|', '^', '&'], ['<<', '>>'], ['+', '-'], ['*', '/', '%', 'div']]
LEVEL = {sign: n for n, signs in enumerate(LEVELS) for sign in signs}
OTHER_NAMES = {'=': '==', '<>': '!='}


class Parser:
    def __init__(self, tokens, macros, name, text):
        self.macros, self.name, self.text, self.i = macros, name, text, 0
        self.tokens = expand(tokens, macros) if macros else tokens
        self.tokens.append(Token('over', None, len(text), len(text)))

    # ---- tokens
    def accept(self, sign):
        if self.tokens[self.i].op == sign:
            self.i += 1
            return True
        return False

    def expect(self, sign):
        if self.tokens[self.i].op != sign:
            self.fail(f'expected {sign!r}')
        self.i += 1

    def fail(self, why):
        token = self.tokens[self.i]
        raise Trouble(self.name, self.text, token.at, f'{why}, found {token!r}')

    def last_end(self):
        return self.tokens[self.i - 1].end if self.i else 0

    def named(self):
        token = self.tokens[self.i]
        if token.kind != 'name' and token.op != 'constructor':  # that is also a plain word
            self.fail('expected a name')
        self.i += 1
        return token.value

    def member(self):
        """The name behind a point or in a struct, where the words of the language mean nothing."""
        token = self.tokens[self.i]
        if token.kind not in ('name', 'word'):
            self.fail('expected the name of a member')
        self.i += 1
        return token.value

    # ---- statements
    def file(self):
        body = []
        while self.tokens[self.i].kind != 'over':
            s = self.statement()
            if s is not None:
                body.append(s)
        return Node('block', body, at=0, end=len(self.text))

    def block(self):
        at = self.tokens[self.i].at
        self.expect('{')
        body = []
        while self.tokens[self.i].op != '}':
            if self.tokens[self.i].kind == 'over':
                raise Trouble(self.name, self.text, at, 'the block that begins here has no end')
            s = self.statement()
            if s is not None:
                body.append(s)
        self.i += 1
        return Node('block', body, at=at, end=self.last_end())

    def body(self):
        s = self.statement()
        if s is None:
            return Node('block', [], at=self.last_end(), end=self.last_end())
        return s if s.kind == 'block' else Node('block', [s], at=s.at, end=s.end)

    def statement(self):
        token = self.tokens[self.i]
        if token.op is not None:
            if token.op == ';':
                self.i += 1
                return None
            if token.op == '{':
                return self.block()
            if token.kind == 'word' and token.op not in ('function', 'new'):
                made = getattr(self, 'do_' + token.op, None)
                if not made:
                    self.fail('expected a statement')
                self.i += 1
                node = made()
                node.at = token.at
                self.accept(';')
                node.end = self.last_end()
                return node
        node = self.simple()
        self.accept(';')
        node.end = self.last_end()
        return node

    def simple(self):
        """An assignment, a call, or a declared function."""
        token = self.tokens[self.i]
        at = token.at
        if token.op == 'function':
            return self.function()
        if token.op in ('++', '--'):
            self.i += 1
            return Node('set', token.op[0], self.postfix(), Node('number', 1.0, at=at), at=at)
        target = self.postfix()
        op = ASSIGN.get(self.tokens[self.i].op)
        if op:
            self.i += 1
            return Node('set', op, target, self.expression(), at=at)
        if target.kind == 'step':
            return Node('set', target.parts[0], target.parts[2], Node('number', 1.0, at=at), at=at)
        if target.kind not in ('call', 'new'):
            self.i -= 1
            self.fail('expected an assignment or a call')
        return Node('do', target, at=at)

    def declared(self):
        found = []
        while True:
            name = self.named()
            found.append((name, self.expression() if self.accept('=') or self.accept(':=') else None))
            if not self.accept(',') or self.tokens[self.i].op == ';':
                return found

    def do_var(self): return Node('var', self.declared())
    def do_static(self): return Node('static', self.declared())
    def do_globalvar(self): return Node('globalvar', [name for name, _ in self.declared()])
    def do_break(self): return Node('break')
    def do_continue(self): return Node('continue')
    def do_exit(self): return Node('exit')
    def do_throw(self): return Node('throw', self.expression())
    def do_delete(self): return Node('delete', self.postfix())

    def do_return(self):
        nothing = self.tokens[self.i].op in (';', '}') or self.tokens[self.i].kind == 'over'
        return Node('return', None if nothing else self.expression())

    def do_if(self):
        test = self.expression()
        self.accept('then')
        yes = self.body()
        while self.tokens[self.i].op == ';' and self.tokens[self.i + 1].op == 'else':
            self.i += 1
        return Node('if', test, yes, self.body() if self.accept('else') else None)

    def do_while(self):
        test = self.expression()
        self.accept('do')
        return Node('while', test, self.body())

    def do_do(self):
        body = self.body()
        self.accept(';')
        self.expect('until')
        return Node('until', body, self.expression())

    def do_repeat(self): return Node('repeat', self.expression(), self.body())

    def do_with(self):
        who = self.expression()
        self.accept('do')
        return Node('with', who, self.body())

    def do_for(self):
        self.expect('(')
        start = None if self.tokens[self.i].op == ';' else self.part_of_for()
        self.accept(';')
        test = None if self.tokens[self.i].op == ';' else self.expression()
        self.accept(';')
        step = None if self.tokens[self.i].op == ')' else self.part_of_for()
        self.accept(';')
        self.expect(')')
        return Node('for', start, test, step, self.body())

    def part_of_for(self):
        at = self.tokens[self.i].at
        if self.accept('var'):
            return Node('var', self.declared(), at=at, end=self.last_end())
        if self.tokens[self.i].op == '{':
            return self.block()
        many = [self.simple()]
        while self.accept(','):
            many.append(self.simple())
        return many[0] if len(many) == 1 else Node('block', many, at=at, end=self.last_end())

    def do_switch(self):
        value = self.expression()
        self.expect('{')
        cases = []
        while not self.accept('}'):
            if self.accept('case'):
                cases.append((self.expression(), []))
                self.expect(':')
            elif self.accept('default'):
                self.expect(':')
                cases.append((None, []))
            elif not cases:
                self.fail('expected a case')
            else:
                s = self.statement()
                if s is not None:
                    cases[-1][1].append(s)
        return Node('switch', value, cases)

    def do_try(self):
        body, caught, last = self.block(), None, None
        if self.accept('catch'):
            name = None
            if self.accept('('):
                name = self.named()
                self.expect(')')
            caught = (name, self.block())
        if self.accept('finally'):
            last = self.block()
        return Node('try', body, caught, last)

    def do_enum(self):
        name = self.named()
        self.expect('{')
        members = []
        while not self.accept('}'):
            member = self.named()
            members.append((member, self.expression() if self.accept('=') else None))
            if self.tokens[self.i].op != '}':
                self.expect(',')
        return Node('enum', name, members)

    # ---- expressions
    def expression(self):
        test = self.binary(0)
        if self.tokens[self.i].op != '?':
            return test
        self.i += 1
        yes = self.expression()
        self.expect(':')
        return Node('choice', test, yes, self.expression(), at=test.at, end=self.last_end())

    def binary(self, least):
        """Operators from a level on. Those of the same level go from the left to the right."""
        left = self.unary()
        while True:
            op = self.tokens[self.i].op
            level = LEVEL.get(op, -1)
            if level < least:
                return left
            self.i += 1
            left = Node('two', OTHER_NAMES.get(op, op), left, self.binary(level + 1), at=left.at, end=self.last_end())

    def unary(self):
        token = self.tokens[self.i]
        if token.op in ('-', '!', '~'):
            self.i += 1
            return Node('one', token.op, self.unary(), at=token.at, end=self.last_end())
        if token.op == '+':
            self.i += 1
            return self.unary()
        if token.op in ('++', '--'):
            self.i += 1
            return Node('step', token.op[0], True, self.postfix(), at=token.at, end=self.last_end())
        return self.postfix()

    def arguments(self):
        given = []
        self.expect('(')
        while not self.accept(')'):
            token = self.tokens[self.i]
            given.append(Node('name', 'undefined', at=token.at, end=token.at) if token.op == ',' else self.expression())
            if self.tokens[self.i].op != ')':
                self.expect(',')
        return given

    def postfix(self):
        node = self.primary()
        at = node.at
        while True:
            op = self.tokens[self.i].op
            if op == '.':
                self.i += 1
                node = Node('dot', node, self.member())
            elif op == '(':
                node = Node('call', node, self.arguments())
            elif op is not None and op[0] == '[':
                self.i += 1
                places = [self.expression()]
                while self.accept(','):
                    places.append(self.expression())
                self.expect(']')
                node = Node('at', op[1:], node, places)
            elif op in ('++', '--'):
                self.i += 1
                node = Node('step', op[0], False, node)
            else:
                return node
            node.at, node.end = at, self.last_end()

    def primary(self):
        token = self.tokens[self.i]
        self.i += 1
        kind = token.kind
        if kind in ('name', 'number', 'text'):
            return Node(kind, token.value, at=token.at, end=token.end)
        op = token.op
        if op == '(':
            inside = self.expression()
            self.expect(')')
            return inside
        if op == '[':
            items = []
            while not self.accept(']'):
                items.append(self.expression())
                if self.tokens[self.i].op != ']':
                    self.expect(',')
            return Node('list', items, at=token.at, end=self.last_end())
        if op == '{':
            members = []
            while not self.accept('}'):
                token = self.tokens[self.i]
                if token.kind == 'text':
                    self.i += 1
                member = token.value if token.kind == 'text' else self.member()
                members.append((member, self.expression() if self.accept(':') else Node('name', member, at=token.at, end=token.end)))
                if self.tokens[self.i].op != '}':
                    self.expect(',')
            return Node('struct', members, at=token.at, end=self.last_end())
        if op == 'function':
            self.i -= 1
            return self.function()
        if op == 'new':
            what = self.constructor()
            return Node('new', what, self.arguments(), at=token.at, end=self.last_end())
        if op == 'constructor':
            return Node('name', op, at=token.at, end=token.end)
        if kind == 'template':
            parts = [p if isinstance(p, str) else Parser(p, self.macros, self.name, self.text).expression() for p in token.value]
            return Node('template', parts, at=token.at, end=token.end)
        self.i -= 1
        self.fail('expected a value')

    def constructor(self):
        """What `new` makes and what another constructor inherits from: a name, or a member of something."""
        what = self.primary()
        while self.accept('.'):
            what = Node('dot', what, self.member(), at=what.at, end=self.last_end())
        return what

    def function(self):
        at = self.tokens[self.i].at
        self.expect('function')
        name = self.named() if self.tokens[self.i].op != '(' else None
        self.expect('(')
        given = []
        while not self.accept(')'):
            given.append((self.named(), self.expression() if self.accept('=') else None))
            if self.tokens[self.i].op != ')':
                self.expect(',')
        parent = (self.constructor(), self.arguments()) if self.accept(':') else None
        makes = self.accept('constructor')
        return Node('function', name, given, parent, makes, self.block(), at=at, end=self.last_end())


def read_macros(text, macros, name=''):
    if '#macro' in text:
        words(text, macros, name)


def parse(text, macros=None, name=''):
    text = text.lstrip('\ufeff')
    return Parser(words(text, None, name), macros or {}, name, text).file()
