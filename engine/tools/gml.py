"""Read GameMaker's language (GML) into a tree.

  Source(text, name).tokens      words, numbers, texts and signs with their places
  parse(text, macros, name)      a Node of kind 'block' for a whole file

Kinds of nodes and their parts:
  statements   block [..] | var [(name, value)] | static [(name, value)] | globalvar [names] | set op target value
               if test yes no | while test body | until body test | repeat count body | for start test step body | with who body
               switch value [(case value or None, [..])] | break | continue | exit | return value | throw value | delete value
               try body (name, body) finally | function … | enum name [(name, value)] | do expression
  expressions  number n | text s | name n | dot whom name | at sign whom [places] | call what [arguments] | new what [arguments]
               two op a b | one op a | choice test yes no | list [..] | struct [(name, value)] | step op before target
               function name [(name, default)] parent constructor body | template [parts]
"""
import re


class Trouble(Exception):
    pass


class Node:
    __slots__ = ('kind', 'parts', 'at', 'end')

    def __init__(self, kind, *parts, at=0, end=0):
        self.kind, self.parts, self.at, self.end = kind, parts, at, end

    def __repr__(self):
        return f'({self.kind} {" ".join(map(repr, self.parts))})'

    def __iter__(self):
        return iter(self.parts)


SIGNS = sorted('''??= ... <<= >>= && || ^^ ?? += -= *= /= %= |= &= ^= ++ -- == != <> <= >= << >> :=
 + - * / % < > = ! ~ & | ^ ? : ; , . ( ) [ ] { }'''.split(), key=len, reverse=True)
WORDS = {'and': '&&', 'or': '||', 'xor': '^^', 'not': '!', 'begin': '{', 'end': '}', 'mod': '%'}
KEYWORDS = set('''if then else while do until for repeat with switch case default break continue exit return var static globalvar function
 enum new delete try catch finally throw constructor div'''.split())
NAME = re.compile(r'[A-Za-z_]\w*')
NUMBER = re.compile(r'0[xX][0-9A-Fa-f_]+|0[bB][01_]+|\$[0-9A-Fa-f_]+|(?:\d[\d_]*\.?[\d_]*|\.\d[\d_]*)(?:[eE][+-]?\d+)?')
SKIP = re.compile(r'(?:\s+|//[^\n]*|/\*.*?(?:\*/|\Z)|#(?:region|endregion)\b[^\n]*)+', re.S)
MACRO = re.compile(r'#macro[ \t]+(?:(\w+):)?(\w+)[ \t]*((?:\\\r?\n|[^\n])*)')
ESCAPES = {'n': '\n', 't': '\t', 'r': '\r', 'v': '\v', 'b': '\b', 'f': '\f', 'a': '\a', '0': '\0'}


class Token:
    __slots__ = ('kind', 'value', 'at', 'end', 'macro')

    def __init__(self, kind, value, at, end, macro=None):
        self.kind, self.value, self.at, self.end, self.macro = kind, value, at, end, macro

    def __repr__(self):
        return f'{self.kind}:{self.value!r}'


def unescape(s):
    def one(m):
        c = m[1]
        if c[0] in 'ux':
            return chr(int(c[1:], 16)) if len(c) > 1 else c
        return ESCAPES.get(c, c)
    return re.sub(r'\\(u[0-9A-Fa-f]+|x[0-9A-Fa-f]+|\r?\n|.)', lambda m: '' if m[1].endswith('\n') else one(m), s, flags=re.S)


def words(text, macros=None, name=''):
    """The tokens of a text. Macros found on the way go into `macros` as lists of tokens."""
    out, at, size = [], 0, len(text)
    while True:
        m = SKIP.match(text, at)
        if m:
            at = m.end()
        if at >= size:
            break
        c = text[at]
        if c == '#':
            m = MACRO.match(text, at)
            if m:
                if macros is not None:
                    macros[m[2]] = words(re.sub(r'\\\r?\n', '\n', m[3]))
                at = m.end()
                continue
            m = re.compile(r'#[0-9A-Fa-f]{6}\b').match(text, at)
            if m:
                rgb = int(m[0][1:], 16)
                out.append(Token('number', (rgb & 255) << 16 | rgb & 0xff00 | rgb >> 16, at, m.end()))
                at = m.end()
                continue
        if c == '"' or c in '@$' and text[at + 1:at + 2] in ('"', "'"):
            if c == '@':
                end = text.index(text[at + 1], at + 2)
                out.append(Token('text', text[at + 2:end], at, end + 1))
                at = end + 1
                continue
            start = at + (c == '$')
            end = start + 1
            depth = 0
            while depth or text[end] != '"':
                if text[end] == '\\' and not depth:
                    end += 1
                elif c == '$' and text[end] == '{':
                    depth += 1
                elif c == '$' and text[end] == '}':
                    depth -= 1
                end += 1
            body = text[start + 1:end]
            if c == '$':
                parts, last = [], 0
                for m in re.finditer(r'\{([^{}]*)\}', body):
                    parts += [unescape(body[last:m.start()]), words(m[1])]
                    last = m.end()
                out.append(Token('template', parts + [unescape(body[last:])], at, end + 1))
            else:
                out.append(Token('text', unescape(body), at, end + 1))
            at = end + 1
            continue
        m = NAME.match(text, at)
        if m:
            word = m[0]
            if word in WORDS:
                out.append(Token('sign', WORDS[word], at, m.end()))
            else:
                out.append(Token('word' if word in KEYWORDS else 'name', word, at, m.end()))
            at = m.end()
            continue
        if c == '[' and out and (out[-1].kind == 'name' or out[-1].kind == 'sign' and out[-1].value in (')', ']')):
            m = re.compile(r'\[\s*([|?#@$])').match(text, at)
            if m:
                out.append(Token('sign', '[' + m[1], at, m.end()))
                at = m.end()
                continue
        m = NUMBER.match(text, at)
        if m and m[0] not in ('.', '$'):
            word = m[0].replace('_', '')
            if word[0] == '$':
                value = int(word[1:], 16)
            elif word[:2] in ('0x', '0X'):
                value = int(word[2:], 16)
            elif word[:2] in ('0b', '0B'):
                value = int(word[2:], 2)
            else:
                value = float(word)
            out.append(Token('number', value, at, m.end()))
            at = m.end()
            continue
        for sign in SIGNS:
            if text.startswith(sign, at):
                out.append(Token('sign', sign, at, at + len(sign)))
                at += len(sign)
                break
        else:
            raise Trouble(f'{name}: line {text.count(chr(10), 0, at) + 1}: what is {text[at:at + 20]!r}')
    return out


ASSIGN = {'=': '=', ':=': '=', '+=': '+', '-=': '-', '*=': '*', '/=': '/', '%=': '%', '&=': '&', '|=': '|', '^=': '^', '<<=': '<<', '>>=': '>>', '??=': '??'}
LEVELS = [['??'], ['||'], ['^^'], ['&&'], ['<', '<=', '>', '>=', '==', '=', '!=', '<>'], ['|', '^', '&'], ['<<', '>>'], ['+', '-'], ['*', '/', '%', 'div']]


class Parser:
    def __init__(self, tokens, macros, name, text=''):
        self.tokens, self.macros, self.name, self.text, self.i = list(tokens), macros, name, text, 0

    # ---- tokens
    def peek(self, ahead=0):
        while self.i + ahead < len(self.tokens):
            t = self.tokens[self.i + ahead]
            if t.kind == 'name' and self.macros and t.value in self.macros and t.macro is not False:
                before = self.tokens[self.i + ahead - 1] if self.i + ahead else None
                if not (before is not None and before.kind == 'sign' and before.value == '.'):
                    body = [Token(x.kind, x.value, t.at, t.end, x.macro) for x in self.macros[t.value]]
                    self.tokens[self.i + ahead:self.i + ahead + 1] = body
                    continue
            return t
        return Token('over', None, len(self.text), len(self.text))

    def take(self):
        t = self.peek()
        self.i += 1
        return t

    def sign(self, *values, ahead=0):
        t = self.peek(ahead)
        return t.kind == 'sign' and t.value in values

    def word(self, *values):
        t = self.peek()
        return t.kind == 'word' and t.value in values

    def accept(self, value):
        t = self.peek()
        if t.kind in ('sign', 'word') and t.value == value:
            self.i += 1
            return True
        return False

    def expect(self, value):
        if not self.accept(value):
            self.fail(f'expected {value!r}')

    def fail(self, why):
        t = self.peek()
        line = self.text.count('\n', 0, t.at) + 1
        raise Trouble(f'{self.name}: line {line}: {why}, found {t!r}')

    def last_end(self):
        return self.tokens[self.i - 1].end if self.i else 0

    # ---- statements
    def file(self):
        body = []
        while self.peek().kind != 'over':
            s = self.statement()
            if s is not None:
                body.append(s)
        return Node('block', body, at=0, end=len(self.text))

    def block(self):
        at = self.peek().at
        self.expect('{')
        body = []
        while not self.sign('}'):
            if self.peek().kind == 'over':
                self.fail('the block has no end')
            s = self.statement()
            if s is not None:
                body.append(s)
        self.expect('}')
        return Node('block', body, at=at, end=self.last_end())

    def body(self):
        s = self.statement()
        if s is None:
            return Node('block', [], at=self.last_end(), end=self.last_end())
        return s if s.kind == 'block' else Node('block', [s], at=s.at, end=s.end)

    def statement(self):
        t = self.peek()
        at = t.at
        if t.kind == 'sign':
            if t.value == ';':
                self.i += 1
                return None
            if t.value == '{':
                return self.block()
        if t.kind == 'word':
            made = getattr(self, 'do_' + t.value, None)
            if made and t.value != 'new':
                self.i += 1
                node = made(at)
                if node is not None:
                    node.at = at
                    self.accept(';')
                    node.end = self.last_end()
                return node
            if t.value not in ('function', 'new'):
                self.fail('not expected here')
        node = self.simple()
        node.at = at
        self.accept(';')
        node.end = self.last_end()
        return node

    def simple(self):
        """An assignment, a call, or a declared function."""
        at = self.peek().at
        if self.sign('++', '--'):
            op = self.take().value
            return Node('set', op[0], self.postfix(), Node('number', 1.0, at=at), at=at)
        if self.word('function'):
            return self.function(statement=True)
        target = self.postfix()
        t = self.peek()
        if t.kind == 'sign' and t.value in ASSIGN:
            self.i += 1
            value = self.expression()
            return Node('set', ASSIGN[t.value], target, value, at=at)
        if target.kind == 'step':
            return Node('set', target.parts[0], target.parts[2], Node('number', 1.0, at=at), at=at)
        return Node('do', target, at=at)

    def declared(self):
        found = []
        while True:
            t = self.take()
            if t.kind != 'name':
                self.i -= 1
                self.fail('expected a name')
            found.append((t.value, self.expression() if self.accept('=') or self.accept(':=') else None))
            if not self.accept(','):
                return found
            if self.sign(';'):
                return found

    def do_var(self, at): return Node('var', self.declared())
    def do_static(self, at): return Node('static', self.declared())
    def do_globalvar(self, at): return Node('globalvar', [n for n, _ in self.declared()])
    def do_break(self, at): return Node('break')
    def do_continue(self, at): return Node('continue')
    def do_exit(self, at): return Node('exit')
    def do_throw(self, at): return Node('throw', self.expression())
    def do_delete(self, at): return Node('delete', self.postfix())

    def do_return(self, at):
        if self.sign(';', '}') or self.peek().kind == 'over':
            return Node('return', None)
        return Node('return', self.expression())

    def do_if(self, at):
        test = self.expression()
        self.accept('then')
        yes = self.body()
        while self.sign(';') and self.peek(1).kind == 'word' and self.peek(1).value == 'else':
            self.i += 1
        return Node('if', test, yes, self.body() if self.accept('else') else None)

    def do_while(self, at):
        test = self.expression()
        self.accept('do')
        return Node('while', test, self.body())

    def do_do(self, at):
        body = self.body()
        self.accept(';')
        self.expect('until')
        return Node('until', body, self.expression())

    def do_repeat(self, at): return Node('repeat', self.expression(), self.body())

    def do_with(self, at):
        who = self.expression()
        self.accept('do')
        return Node('with', who, self.body())

    def do_for(self, at):
        self.expect('(')
        start = None if self.sign(';') else self.statement_plain()
        self.accept(';')
        test = None if self.sign(';') else self.expression()
        self.accept(';')
        step = None if self.sign(')') else self.statement_plain()
        self.accept(';')
        self.expect(')')
        return Node('for', start, test, step, self.body())

    def statement_plain(self):
        if self.word('var'):
            self.i += 1
            return Node('var', self.declared())
        if self.sign('{'):
            return self.block()
        first = self.simple()
        if self.sign(','):
            many = [first]
            while self.accept(','):
                many.append(self.simple())
            return Node('block', many)
        return first

    def do_switch(self, at):
        value = self.expression()
        self.expect('{')
        cases = []
        while not self.accept('}'):
            t = self.peek()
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

    def do_try(self, at):
        body, caught, last = self.block(), None, None
        if self.accept('catch'):
            name = None
            if self.accept('('):
                name = self.take().value
                self.expect(')')
            caught = (name, self.block())
        if self.accept('finally'):
            last = self.block()
        return Node('try', body, caught, last)

    def do_enum(self, at):
        name = self.take().value
        self.expect('{')
        members = []
        while not self.accept('}'):
            t = self.take()
            members.append((t.value, self.expression() if self.accept('=') else None))
            self.accept(',')
        return Node('enum', name, members)

    # ---- expressions
    def expression(self):
        at = self.peek().at
        test = self.level(0)
        if self.accept('?'):
            yes = self.expression()
            self.expect(':')
            return Node('choice', test, yes, self.expression(), at=at, end=self.last_end())
        return test

    def level(self, n):
        if n == len(LEVELS):
            return self.unary()
        at = self.peek().at
        left = self.level(n + 1)
        while True:
            t = self.peek()
            if t.kind not in ('sign', 'word') or t.value not in LEVELS[n]:
                return left
            self.i += 1
            op = {'=': '==', '<>': '!='}.get(t.value, t.value)
            left = Node('two', op, left, self.level(n + 1), at=at, end=self.last_end())

    def unary(self):
        t = self.peek()
        if t.kind == 'sign':
            if t.value in ('-', '!', '~', '+'):
                self.i += 1
                inside = self.unary()
                return inside if t.value == '+' else Node('one', t.value, inside, at=t.at, end=self.last_end())
            if t.value in ('++', '--'):
                self.i += 1
                return Node('step', t.value[0], True, self.postfix(), at=t.at, end=self.last_end())
        return self.postfix()

    def arguments(self):
        given = []
        self.expect('(')
        while not self.accept(')'):
            if self.sign(','):
                given.append(Node('name', 'undefined', at=self.peek().at))
            else:
                given.append(self.expression())
            if not self.sign(')'):
                self.expect(',')
        return given

    def postfix(self):
        at = self.peek().at
        node = self.primary()
        while True:
            t = self.peek()
            if t.kind != 'sign':
                break
            if t.value == '.':
                self.i += 1
                n = self.tokens[self.i]
                self.i += 1
                node = Node('dot', node, n.value)
            elif t.value[0] == '[' and t.value != '[' or t.value == '[':
                self.i += 1
                places = [self.expression()]
                while self.accept(','):
                    places.append(self.expression())
                self.expect(']')
                node = Node('at', t.value[1:], node, places)
            elif t.value == '(':
                node = Node('call', node, self.arguments())
            elif t.value in ('++', '--'):
                self.i += 1
                node = Node('step', t.value[0], False, node)
            else:
                break
            node.at, node.end = at, self.last_end()
        return node

    def primary(self):
        t = self.take()
        if t.kind == 'number':
            return Node('number', t.value, at=t.at, end=t.end)
        if t.kind == 'text':
            return Node('text', t.value, at=t.at, end=t.end)
        if t.kind == 'name':
            return Node('name', t.value, at=t.at, end=t.end)
        if t.kind == 'template':
            parts = [p if isinstance(p, str) else Parser(p, self.macros, self.name, self.text).expression() for p in t.value]
            return Node('template', parts, at=t.at, end=t.end)
        if t.kind == 'sign':
            if t.value == '(':
                inside = self.expression()
                self.expect(')')
                return inside
            if t.value == '[':
                items = []
                while not self.accept(']'):
                    items.append(self.expression())
                    if not self.sign(']'):
                        self.expect(',')
                return Node('list', items, at=t.at, end=self.last_end())
            if t.value == '{':
                members = []
                while not self.accept('}'):
                    n = self.take()
                    members.append((n.value, self.expression() if self.accept(':') else Node('name', n.value, at=n.at, end=n.end)))
                    if not self.sign('}'):
                        self.expect(',')
                return Node('struct', members, at=t.at, end=self.last_end())
        if t.kind == 'word':
            if t.value == 'function':
                self.i -= 1
                return self.function()
            if t.value == 'new':
                what = self.primary()
                while self.sign('.'):
                    self.i += 1
                    what = Node('dot', what, self.take().value)
                return Node('new', what, self.arguments(), at=t.at, end=self.last_end())
            if t.value == 'constructor':  # also a plain word
                return Node('name', t.value, at=t.at, end=t.end)
        self.i -= 1
        self.fail('expected a value')

    def function(self, statement=False):
        at = self.peek().at
        self.expect('function')
        name = self.take().value if self.peek().kind == 'name' else None
        self.expect('(')
        given = []
        while not self.accept(')'):
            n = self.take()
            if n.kind != 'name':
                self.i -= 1
                self.fail('expected a name')
            given.append((n.value, self.expression() if self.accept('=') else None))
            if not self.sign(')'):
                self.expect(',')
        parent = None
        if self.accept(':'):
            what = self.primary()
            while self.accept('.'):
                what = Node('dot', what, self.take().value)
            parent = (what, self.arguments())
        makes = self.accept('constructor')
        return Node('function', name, given, parent, makes, self.block(), at=at, end=self.last_end())


def read_macros(text, macros, name=''):
    words(text, macros, name)


def parse(text, macros=None, name=''):
    text = text.lstrip('\ufeff')
    return Parser(words(text, None, name), macros or {}, name, text).file()
