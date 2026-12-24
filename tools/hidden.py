"""Names in a class that hide a constant. The Clang of GitHub (18) refuses an enumerator of a class if a constant of the same name was read before it
in the same namespace or in a class around it. GCC and newer Clangs let it pass. `strict` asks that very compiler and takes minutes, this reads
nothing but the text and takes a second."""
import re

NO_CODE = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<!\w)\'(?:\\.|[^\'\\\n])*\'|^[ \t]*#[^\n]*', re.S | re.M)
NESTED = re.compile(r'\([^(){}\[\]]*\)|\{[^(){}\[\]]*\}|\[[^(){}\[\]]*\]')
SIGN = re.compile('[{};]')


def blank(part):
    return re.sub(r'[^\n]', ' ', part[0])


def flat(text):
    """The same text without what is in brackets, everything else at its old place"""
    count = 1
    while count:
        text, count = NESTED.subn(blank, text)
    return text


def names(text):
    """The constants and enumerators that a file declares outside of its functions, in their order: (place, path, name, whether it is an enumerator of
    a class). The path has the namespaces, '' without a name, and after them the classes, 'class NAME'."""
    found = []

    def closing(at):
        depth = 1
        while depth and at < len(text):
            depth += {'{': 1, '}': -1}.get(text[at], 0)
            at += 1
        return at

    def scope(at, path):
        start = at
        while sign := SIGN.search(text, at):
            head, at = text[start:sign.start()], sign.end()
            if sign[0] == '}':
                return at
            if sign[0] == ';':
                if re.search(r'\bconst(expr)?\b', head):
                    found.extend((start + one.start(), path, one[1], False) for one in re.finditer(r'(\w+)\s*(?:=[^,]*)?(?:,|$)', flat(head)))
                start = at
            elif opened := re.search(r'\bnamespace\b\s*([\w:]*)\s*$', head):
                start = at = scope(at, path + tuple(opened[1].split('::')))
            elif opened := re.search(r'\benum\b(\s+(?:class|struct)\b)?[^()]*$', head):
                begin, start = at, closing(at)
                at = start
                if not opened[1]:
                    in_class = any(' ' in part for part in path)
                    found.extend((begin + one.start(1), path, one[1], in_class) for one in re.finditer(r'(?:^|,)\s*(\w+)', flat(text[begin:at - 1])))
            elif opened := re.search(r'\b(?:struct|class|union)\b\s*(\w*)[^()=]*$', re.sub(r'\btemplate\s*<[^{}]*?>', '', head)):
                start = at = scope(at, (*path, f'class {opened[1]}'))
            else:  # a function, or the value of a constant, after which there may be more of them
                at = closing(at)
                if not re.match(r'\s*[,;]', text[at:at + 200]):
                    start = at
        return len(text)

    scope(0, ())
    return found


def compares(path, other):
    """Whether that Clang compares an enumerator of a class with a name at the other path"""
    spaces = tuple(part for part in path if ' ' not in part)
    return other[:len(spaces)] == spaces and not any(other[len(spaces):]) or len(spaces) < len(other) < len(path) and path[:len(other)] == other


def hidden(engine):
    """A line for each of these names in the engine"""
    files, told = {}, {}
    for path in sorted(engine.rglob('*.h')) + sorted(engine.rglob('*.cpp')):
        text, name = path.read_text(encoding='utf-8', errors='replace'), path.relative_to(engine).as_posix()
        code = NO_CODE.sub(blank, text)
        files[name] = re.findall(r'^#include "(.+)"', text, re.M), [(f'{name}:{code.count(chr(10), 0, at) + 1}', *what) for at, *what in names(code)]

    def follow(name, seen, known):
        if name in seen or name not in files:
            return
        seen.add(name)
        headers, own = files[name]
        for header in headers:
            follow(header if header in files else f'{name.rpartition("/")[0]}/{header}', seen, known)
        for place, path, what, is_in_class in own:
            if is_in_class:
                told.update({(place, what): there for other, there in known.get(what, ()) if compares(path, other)})
            known.setdefault(what, []).append((path, place))

    for name in files:
        if name.endswith('.cpp'):
            follow(name, set(), {})
    return [f'engine/{place}: error: {what} hides the one of engine/{there}, and the Clang of GitHub refuses that. It needs another name' for (place, what), there in sorted(told.items())]
