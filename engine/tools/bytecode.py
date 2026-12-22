#!/usr/bin/env python3
"""Decode the scripts of a GameMaker 2024.6 game file (bytecode 17), as text and with a check of every path through them.

  engine/tools/bytecode.py GAME check              decode everything and follow the stack through every function
  engine/tools/bytecode.py GAME show NAME...       print the instructions of code entries (NAME may end in *)
  engine/tools/bytecode.py GAME statistics         which instructions with which kinds of values occur, and how often
"""
import struct
import sys
from collections import Counter
from gamefile import GameFile

NAMES = {0x07: 'conv', 0x08: 'mul', 0x09: 'div', 0x0A: 'rem', 0x0B: 'mod', 0x0C: 'add', 0x0D: 'sub', 0x0E: 'and', 0x0F: 'or', 0x10: 'xor',
         0x11: 'neg', 0x12: 'not', 0x13: 'shl', 0x14: 'shr', 0x15: 'cmp', 0x45: 'pop', 0x84: 'pushi', 0x86: 'dup', 0x99: 'callv', 0x9C: 'ret',
         0x9D: 'exit', 0x9E: 'popz', 0xB6: 'b', 0xB7: 'bt', 0xB8: 'bf', 0xBA: 'pushenv', 0xBB: 'popenv', 0xC0: 'push', 0xC1: 'pushloc',
         0xC2: 'pushglb', 0xC3: 'pushbltn', 0xD9: 'call', 0xFF: 'break'}
KINDS = {0: 'd', 1: 'f', 2: 'i', 3: 'l', 4: 'b', 5: 'v', 6: 's', 15: 'e'}
SIZES = {'d': 8, 'f': 4, 'i': 4, 'l': 8, 'b': 4, 'v': 4, 's': 4, 'e': 0}  # of a constant that follows the instruction
STACK = {'d': 8, 'f': 4, 'i': 4, 'l': 8, 'b': 4, 'v': 16, 's': 4, 'e': 4, 'I': 4}  # of a value on GameMaker's stack
COMPARE = {1: '<', 2: '<=', 3: '==', 4: '!=', 5: '>=', 6: '>'}
SCOPES = {-1: 'self', -2: 'other', -3: 'all', -4: 'noone', -5: 'global', -6: 'builtin', -7: 'local', -9: 'stacktop', -15: 'argument', -16: 'static'}
REFERENCES = {0x00: 'array', 0x80: 'stacktop', 0xA0: 'normal', 0xE0: 'instance', 0x10: 'array_push', 0x90: 'array_pop'}
BREAKS = {-1: 'chkindex', -2: 'pushaf', -3: 'popaf', -4: 'pushac', -5: 'setowner', -6: 'isstaticok', -7: 'setstatic', -8: 'savearef',
          -9: 'restorearef', -10: 'isnullish', -11: 'pushref'}


class Instruction:
    __slots__ = ('at', 'word', 'name', 'a', 'b', 'number', 'value', 'target', 'reference', 'size', 'compare')

    def __repr__(self):
        kinds = self.a if self.name in ('ret', 'neg', 'not', 'dup', 'popz', 'callv', 'break', 'exit', 'push', 'pushi', 'call') else f'{self.a}.{self.b}'
        text = f'{self.name}.{kinds}'
        if self.name == 'cmp': text += ' ' + COMPARE[self.compare]
        if self.value is not None: text += f' {self.value!r}'
        if self.reference: text += f' ({self.reference})'
        if self.target is not None: text += f' -> {self.target}'
        if self.name in ('dup', 'call', 'callv'): text += f' #{self.number & 0xffff}'
        return text


class Bytecode:
    def __init__(self, game):
        self.game = game
        self.strings, self.variables, self.functions, self.codes = game.strings(), game.variables(), game.functions(), game.codes()
        self.referred = {}  # address of an instruction -> ('variable' or 'function', index)
        data = game.data
        for kind, table, back in (('variable', self.variables, 0), ('function', self.functions, 4)):
            for index, entry in enumerate(table):
                at = entry['first'] - back
                for step in range(entry['uses']):
                    if at in self.referred: raise ValueError(f'{at} is used twice')
                    self.referred[at] = (kind, index)
                    at += struct.unpack_from('<I', data, at + 4)[0] & 0x07FFFFFF

    def one(self, at):
        word = self.game.u32(at)
        i = Instruction()
        i.at, i.word, code = at, word, word >> 24
        i.name = NAMES[code]
        i.a, i.b = KINDS.get(word >> 16 & 15), KINDS.get(word >> 20 & 15)
        i.number = struct.unpack('<h', struct.pack('<H', word & 0xffff))[0]
        i.value = i.target = i.reference = i.compare = None
        i.size = 4
        name = i.name
        if name == 'cmp': i.compare = word >> 8 & 0xff
        elif name in ('b', 'bt', 'bf', 'pushenv', 'popenv'):
            i.a = i.b = ''
            offset = word & 0xffffff
            if name == 'popenv' and offset == 0xF00000: i.value = 'leave'  # the block was left by break, return or exit
            else: i.target = at + 4 * ((offset & 0x7fffff) - ((offset & 0x400000) << 1))  # signed, 23 bits
        elif name == 'pushi': i.value = i.number
        elif name in ('push', 'pushloc', 'pushglb', 'pushbltn', 'pop'):
            if name == 'pop' and i.a == 'e': i.value = f'swap {i.number}'; return i  # reorders the values of a compound assignment
            i.size += SIZES[i.a]
            if i.a == 'v' or name == 'pop': self.variable(i)
            elif i.a == 'e': i.value = i.number
            elif i.a == 's': i.value = self.strings[self.game.u32(at + 4)]
            elif i.a == 'i' and at in self.referred:  # a function to call later, or the number of a variable's name
                kind, index = self.referred[at]
                i.value = '&' + self.functions[index]['name'] if kind == 'function' else '#' + self.variables[index]['name']
            else: i.value = struct.unpack_from({'d': '<d', 'f': '<f', 'i': '<i', 'l': '<q', 'b': '<i'}[i.a], self.game.data, at + 4)[0]
        elif name == 'call':
            i.size, i.value = 8, self.functions[self.referred[at][1]]['name']
        elif name == 'break':
            i.value = BREAKS[i.number]
            if i.a == 'i':  # pushref: a function, or an asset as its kind (top byte) and its number
                i.size = 8
                if at in self.referred: i.value += ' &' + self.functions[self.referred[at][1]]['name']
                else: word = self.game.u32(at + 4); i.value += f' {word >> 24}:{word & 0xffffff}'
        return i

    def variable(self, i):
        kind, index = self.referred[i.at]
        if kind != 'variable': raise ValueError(f'{i.at} refers to a function')
        i.reference = REFERENCES[self.game.u32(i.at + 4) >> 24 & 0xF8]
        scope = SCOPES.get(i.number, f'object {i.number}')
        i.value = f'{scope}.{self.variables[index]["name"]}'

    def body(self, index):
        """The instructions of one code entry, without those of the functions inside it."""
        code = self.codes[index]
        start, end = code['start'] + code['offset'], code['start'] + code['size']
        found, at = [], start
        inside = {c['start'] + c['offset'] for c in self.codes if c['start'] == code['start'] and c['offset'] > code['offset']}
        while at < end:
            i = self.one(at); found.append(i); at += i.size
        return found, inside


def check(bytecode, index):
    """Follow every path of a function. Return the highest stack and the instructions reached."""
    data, code = bytecode.game.data, bytecode.codes[index]
    start, end = code['start'] + code['offset'], code['start'] + code['size']
    seen, todo, highest = {}, [(start, ())], 0
    while todo:
        at, stack = todo.pop()
        while True:
            if at >= end: break  # the end of a code entry leaves it like exit
            if at in seen:
                if len(seen[at]) != len(stack): raise ValueError(f'{code["name"]} {at - start}: {len(seen[at])} or {len(stack)} values')
                break
            seen[at] = stack
            i = bytecode.one(at)
            stack = effect(i, stack, code['name'])
            highest = max(highest, len(stack))
            if i.name in ('ret', 'exit') or i.value == '@@throw@@': break
            if i.name == 'b': at = i.target; continue
            if i.name in ('bt', 'bf', 'pushenv'): todo.append((i.target, stack))
            if i.name == 'popenv' and i.target is not None: todo.append((i.target, stack))
            at += i.size
    return highest, seen


def effect(i, stack, where):
    """The kinds of the values on the stack after an instruction. A whole number -9 gets the kind I: a value lies below it."""
    stack = list(stack)

    def pop(kind=None):
        if not stack: raise ValueError(f'{where} {i}: nothing on the stack')
        value = stack.pop()
        if kind and STACK[kind] != STACK[value]: raise ValueError(f'{where} {i}: {value} on the stack')
        return value

    def owner():
        """Whose variable is meant: an object or instance number, or -9 with the instance or struct itself below."""
        if pop('i') == 'I': pop('v')

    name = i.name
    if name == 'conv': pop(i.a); stack.append(i.b)
    elif name in ('mul', 'div', 'rem', 'mod', 'add', 'sub', 'and', 'or', 'xor', 'shl', 'shr'):
        pop(i.a); pop(i.b); stack.append(max(i.a, i.b, key='sbefildv'.index))
    elif name in ('neg', 'not'): stack.append(pop(i.a))
    elif name == 'cmp': pop(i.a); pop(i.b); stack.append('b')
    elif name == 'pop':
        if i.a == 'e':  # moves the value on top below its place: 5 for owner and value, 6 with an index
            value = pop('v'); below = take(stack, 4 * (i.number - 4), where, i)
            if below and below[-1] == 'I': below = take(stack, 16, where, i) + below
            stack.append(value); stack.extend(below)
        elif i.reference in ('array', 'stacktop'):
            if i.a == 'i': pop(i.b)  # a compound assignment: the value lies above its place
            if i.reference == 'array': pop('i')
            owner()
            if i.a != 'i': pop(i.b)
        else: pop(i.b)
    elif name in ('push', 'pushloc', 'pushglb', 'pushbltn', 'pushi'):
        if i.reference in ('array', 'array_push', 'array_pop'): pop('i'); owner()
        elif i.reference == 'stacktop': owner()
        elif i.number == -9 and i.a == 'v': pop('v')  # a member of the value on top, before callv
        stack.append(('I' if i.value == -9 else 'i') if name == 'pushi' or i.a == 'e' else i.a)
    elif name == 'dup': duplicate(i, stack, where)
    elif name == 'callv': pop('v'); pop('v'); [pop('v') for _ in range(i.number)]; stack.append('v')
    elif name == 'call': [pop('v') for _ in range(i.number & 0xffff)]; stack.append('v')
    elif name == 'ret': pop('v')
    elif name == 'popz': pop(i.a)
    elif name in ('bt', 'bf'): pop('b')
    elif name == 'pushenv':
        owner()
    elif name == 'break':
        what = i.value.split()[0]
        if what in ('pushaf', 'pushac'): pop('i'); pop('v'); stack.append('v')
        elif what == 'popaf': pop('i'); pop('v'); pop('v')
        elif what == 'setowner': pop('i')
        elif what in ('isstaticok', 'isnullish'): stack.append('b')
        elif what == 'pushref': stack.append('v')
    return tuple(stack)


def duplicate(i, stack, where):
    size, extra = i.word & 0xff, i.word >> 8 & 0xff
    unit = STACK[i.a]
    if extra & 0x80:  # swaps the topmost values with those below them
        moved = (extra >> 3 & 15) * unit
        top, below = take(stack, size * unit, where, i), take(stack, moved, where, i)
        stack.extend(top); stack.extend(below)
        return
    top = take(stack, (size + 1) * unit, where, i)
    stack.extend(top); stack.extend(top)


def take(stack, size, where, i):
    taken = []
    while size > 0:
        if not stack: raise ValueError(f'{where} {i}: nothing on the stack')
        taken.insert(0, stack.pop()); size -= STACK[taken[0]]
    if size: raise ValueError(f'{where} {i}: cuts a value')
    return taken


def main():
    bytecode, command = Bytecode(GameFile(sys.argv[1])), sys.argv[2]
    if command == 'show':
        for index, code in enumerate(bytecode.codes):
            if any(code['name'] == n or n.endswith('*') and code['name'].startswith(n[:-1]) for n in sys.argv[3:]):
                print(f'{code["name"]}: {code["arguments"]} arguments, {code["locals"]} locals')
                _, seen = check(bytecode, index)
                for at in sorted(seen): print(f'  {at}: {bytecode.one(at)!r}   [{" ".join(seen[at])}]')
    elif command == 'check':
        problems = Counter(); reached = set()
        for index, code in enumerate(bytecode.codes):
            try: reached |= set(check(bytecode, index)[1])
            except (ValueError, KeyError) as problem: problems[str(problem)[:200]] += 1
        total = sum(c['size'] for c in bytecode.codes if c['offset'] == 0)
        print(f'{len(bytecode.codes)} code entries, {total} bytes, {len(reached)} instructions reached, {sum(problems.values())} problems')
        for text, count in problems.most_common(25): print('  ', count, text)
    elif command == 'statistics':
        counts = Counter()
        for index, code in enumerate(bytecode.codes):
            try: reached = check(bytecode, index)[1]
            except ValueError: continue
            for at in reached:
                i = bytecode.one(at); key = f'{i.name}.{i.a}.{i.b}' if i.b else i.name
                if i.name == 'break': key = 'break ' + i.value.split()[0]
                elif i.name == 'cmp': key += ' ' + COMPARE[i.compare]
                elif i.reference: key += f' {i.reference} {i.value.split(".")[0] if not i.value.startswith("object") else "object"}'
                elif i.name == 'dup': key += f' {i.word & 0xffff:#x}'
                elif i.name == 'pop': key += f' {i.value}'
                elif i.name == 'popenv' and i.value: key += ' leave'
                counts[key] += 1
        for key, count in sorted(counts.items(), key=lambda x: (-x[1], x[0])): print(count, key)


if __name__ == '__main__':
    main()
