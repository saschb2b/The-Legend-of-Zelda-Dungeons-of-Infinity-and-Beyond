"""Functions of the view that are there more than once (beyond.py bodies, `Parts` on its page): those that build and are much alike, where a part that both
use would do, and small ones that somebody has written down again, word for word."""
import collections
import difflib
import itertools
import re

WORD = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|[{};]', re.S)
SAY_NOTHING = {'{', '}', ';', 'auto', 'const', 'constexpr', 'double', 'float', 'int'}
STEPS = 4     # a function with fewer only calls such a part, with numbers of its own
LIKE = 0.42   # so much of the names in two copies are the same, in the same order. Of a hundred pairs drawn by lot only one has a quarter
FUNCTION = re.compile(r'^(?:template <.*>\n)?[A-Za-z][\w:<>*&, ]*[ *&](\w[\w:]*)\(([^;{}]*)\)(?: const)? \{(?: (.*) \}$|\n((?:(?!\}$).*\n)*)\}$)', re.M)
DECLARED = re.compile(r'(?:\b(?:auto|bool|int|float|double|size_t|\w+_t|[A-Z]\w*)|>)[ &*]+([a-z]\w*)(?= *[=:;{,)\[])')
LEAST = 16    # letters in a function. With fewer there is nothing to share


def names_in(text, line):
    """All names in the function that begins in this line, or nothing if it is a short one"""
    names, deep, steps = [], 0, 0
    for word in (found[0] for found in WORD.finditer(text, sum(map(len, text.splitlines(True)[:line - 1])))):
        if deep or word == '{':
            deep += (word == '{') - (word == '}')
            steps += word == ';'
            if word not in SAY_NOTHING and word[0] not in '/"\'':
                names.append(word)
            if not deep:
                break
    return names if steps >= STEPS else []


def twins(functions, tree):
    """(how much of them is the same, the number of one, the number of the other) for all such pairs, the most alike first"""
    texts, said, found = {}, [], []
    for number, one in enumerate(functions):
        path = tree / 'engine' / one['file']
        if one['builds'] and one['line'] and path.is_file():
            names = names_in(texts.setdefault(path, path.read_text(errors='replace')), one['line'])
            if names:
                said.append((len(names), number, names, collections.Counter(names)))
    said.sort(key=lambda one: one[0])
    for at, (short, first, names, many) in enumerate(said):
        match = difflib.SequenceMatcher(None, b=names, autojunk=False)
        for long, second, others, theirs in itertools.takewhile(lambda one: 2 * short >= LIKE * (short + one[0]), said[at + 1:]):
            if 2 * sum(min(count, theirs[name]) for name, count in many.items()) >= LIKE * (short + long):  # quick, and hardly any two pass it
                match.set_seq1(others)
                if match.ratio() >= LIKE:
                    found.append((round(match.ratio(), 2), first, second))
    return sorted(found, reverse=True)


def words_of(given, inside):
    """What a function does, whatever it calls its own values: whoever copies one may give them other names."""
    text = re.sub(r'//[^\n]*|\s+', ' ', f'{given})|{inside}')
    own = {name: f'~{number}' for number, name in enumerate(dict.fromkeys(DECLARED.findall(text)))}
    text = re.sub(r'(?<![\w.>:])[a-z]\w*', lambda name: own.get(name[0], name[0]), text.partition('|')[2])
    return re.sub(r' (?![\w~])|(?<![\w~]) ', '', text.strip())


def copies(tree):
    """The functions of the view that are there several times and do the same, also small ones and those that build nothing:
    [(the text of one, [(name, file, line), …]), …]. What takes the most room comes first."""
    groups = collections.defaultdict(list)
    for path in sorted((tree / 'engine/view').glob('*.[ch]*')):
        text = path.read_text(errors='replace')
        for found in () if path.stem.endswith('_shaders') else FUNCTION.finditer(text):
            groups[words_of(found[2], found[3] or found[4])].append((found[0], found[1], f'view/{path.name}', text.count('\n', 0, found.start()) + 1))
    several = [(words, all_) for words, all_ in groups.items() if len(all_) > 1 and len(words) >= LEAST]
    several.sort(key=lambda one: -len(one[0]) * (len(one[1]) - 1))
    return [(all_[0][0], [one[1:] for one in all_]) for _, all_ in several]
