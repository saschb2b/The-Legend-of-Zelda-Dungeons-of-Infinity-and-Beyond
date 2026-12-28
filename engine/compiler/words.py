"""Say("play.curse.buy", {count: 3}) and SayAll("village.gambler"): how scripts ask for the words of the game (docs/TEXT.md).

The key stands there as it is, so that everybody can find who says a text. Where there are several, they all stand there: Say(won ? "arcade.won" :
"arcade.lost"), Say(["items.orb.fire", "items.orb.ice"][index]).

The compiler makes numbers of the keys and of the names, so a text that is not there, or one without a value that it needs, is a mistake here and not in
the game: Say(41, 0, 3), and SayAll(2, 57, 58) for village.gambler.1 and village.gambler.2."""
import kinds
from parts import Part, number

ASK = 'Say', 'SayAll'


class Words:
    """`numbers` is what compiler/texts.py has written into texts.json: {"texts": {key: names of its values}, "values": names}."""

    def __init__(self, numbers=None):
        numbers = numbers or {'texts': {}, 'values': []}
        self.values_of = {key: set(values) for key, values in numbers['texts'].items()}
        self.keys = {key: place for place, key in enumerate(numbers['texts'])}
        self.names = {name: place for place, name in enumerate(numbers['values'])}

    def all_of(self, key):
        """The keys of village.gambler.1, village.gambler.2 …"""
        found = []
        while f'{key}.{len(found) + 1}' in self.keys:
            found.append(f'{key}.{len(found) + 1}')
        return found


def ask(reader, name, given, n):
    """The call of one of the two as the library gets it."""
    words = reader.program.words
    wants_all = name == 'SayAll'
    used = []  # the names that the texts need, for each key

    def wrong(node, why):
        reader.trouble(node, why)
        return number(0.0, n.at)

    def key_part(node):
        """The number of a key, or the choice between several."""
        if node.kind == 'choice':
            test, a, b = node.parts
            return Part('choice', reader.expression(test), key_part(a), key_part(b), at=node.at, is_=kinds.REAL)
        if node.kind == 'at' and not node.parts[0] and node.parts[1].kind == 'list' and len(node.parts[2]) == 1:
            keys = [key_part(item) for item in node.parts[1].parts[0]]
            return reader.library('beyond_pick', [reader.expression(node.parts[2][0]), *keys], node)
        if node.kind != 'text':
            return wrong(node, f'{name} needs the key of a text between two ", so that everybody can find who says it')
        key = node.parts[0]
        if key not in words.keys:
            return wrong(node, f'game/text/en has no text {key}')
        used.append(words.values_of[key])
        return number(float(words.keys[key]), node.at)

    if not given or len(given) > 2:
        return wrong(n, f'{name} takes the key of a text and perhaps its values, {{count: 3}}')
    if not wants_all:
        arguments = [key_part(given[0])]
    elif given[0].kind != 'text' or not words.all_of(given[0].parts[0]):
        return wrong(given[0], f'SayAll needs what stands before the numbers in "village.gambler.1", "village.gambler.2", and game/text/en has no such texts')
    else:
        keys = words.all_of(given[0].parts[0])
        used += [words.values_of[key] for key in keys]
        arguments = [number(float(len(keys)), n.at), *(number(float(words.keys[key]), n.at) for key in keys)]
    values = given[1].parts[0] if len(given) == 2 and given[1].kind == 'struct' else []
    if len(given) == 2 and given[1].kind != 'struct':
        wrong(given[1], 'write the values of a text in curly braces, {count: 3}')
    needed, there = set().union(*used), {value for value, _ in values}
    if len(used) and (len(given) < 2 or given[1].kind == 'struct'):
        for value in sorted(needed - there):
            wrong(n, f'the text needs a value for {{{value}}}')
        for value in sorted(there - needed):
            wrong(n, f'the text has no {{{value}}}')
    for value, node in values:
        if value in words.names:
            arguments += [number(float(words.names[value]), n.at), reader.expression(node)]
    return reader.library(name, arguments, n)
