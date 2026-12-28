"""Finds words that a player would read and that stand in a script or in the program instead of in game/text (docs/TEXT.md). `python3 tools/beyond.py text`
asks it.

A script is full of quoted names that nobody reads. So a text counts if it looks like a sentence, or if it stands where words are drawn: "Create" in
NovaHint_Select("Create") or behind `label:`. In the program only the files that draw letters or say texts are looked at, and what goes into the log does not
count. What it finds and what is right all the same stands in written_texts.txt, with the file. That list only gets shorter: a line whose text is gone has to go
as well."""
import re
import sys
from pathlib import Path

sys.path[:0] = [folder for folder in (str(Path(__file__).resolve().parent),) if folder not in sys.path]

import gml  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
LIST = Path(__file__).with_name('written_texts.txt')

# Functions that take names, keys of a file, or something for the log, and no words
NAMES = re.compile(r'(Say|SayAll|beyond_\w+|Error\w*|show_debug_message|shader_get_\w+|variable_\w+|struct_\w+|asset_get_\w+|layer_\w+|instance_create_\w+|WallObj_Create|ini_\w+|file_\w+|xzip_\w+|buffer_\w+'
                   r'|string_(pos|pos_ext|count|replace|replace_all|split|ord_at|char_at)|input_\w+|font_add\w*|sprite_add\w*|[GS]etPropertyValue|GetFloorLevelTMID|TemplateCheck|RoomTemplate_GetIndex|Nova(Option_\w+'
                   r'|Tell_\w+|Known_\w+|Data_\w+|Binding|Touch_Need|Tap_Press|Page_\w+|Menu_Appear|Menu_Is\w*))/\d+')
# Where words are drawn, so that a single one counts, too
DRAWN = re.compile(r'(draw_text\w*/2|string_width/0|string_height/0|Nova(UI|Hint|Message|Answer|Saying|Sign)_\w+/\d+|NovaMenu_(Heading|Hints|Dialog|Tabs|Help\w*|Choice\w*)/\d+|Msg\w*/\d+|\w*AddPrompt/\d+)'
                   r'|[=:]\.?([\w.\[\]]*\.)?(\w*(Names?|Titles?|Labels?|Words?|Texts?|Help)|labels?|titles?|names?|help|headings?|texts?|words|detail|answers|tabs|[iI]nfo|Msg|Dialogue|Response|hint|prompts?|lines?)(\[\])*')
TECHNICAL = ('compared', 'index')
# A file of the program that shows something to the player, a quoted text in it, a statement, and one that nobody reads
SHOWS = re.compile(r'#include "(app/(page_letters|first_page|waiting_light)|language/(texts|keys))\.h"')
QUOTED = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
STATEMENT = re.compile(r'(?:"(?:[^"\\\n]|\\.)*"|[^;{}"])+')
UNREAD = re.compile(r'#include|\b(log_line|error|find|put|make_program)\b')
WORD = re.compile(r"[^\W\d_]{2,}")


def name_of(node):
    if node is None:
        return ''
    if node.kind == 'name':
        return node.parts[0]
    if node.kind == 'dot':
        return f'{name_of(node.parts[0])}.{node.parts[1]}'
    if node.kind == 'at':
        return f'{name_of(node.parts[1])}[]'
    return node.kind


def quoted(node, where, found):
    """Every quoted text below `node`, with where it stands: Function/2, =variable, :member, or what it is compared with."""
    if isinstance(node, (list, tuple)):
        for part in node:
            quoted(part, where, found)
    if not isinstance(node, gml.Node):
        return
    kind, parts = node.kind, node.parts
    if kind in ('text', 'template'):
        found.append((where, node))
    elif kind == 'function':
        quoted([default for _, default in parts[1]], 'default', found)
        quoted(parts[4], '', found)
    elif kind in ('call', 'new'):
        quoted(parts[0], where, found)
        for number, value in enumerate(parts[1]):
            quoted(value, f'{name_of(parts[0])}/{number}', found)
    elif kind == 'set':
        quoted(parts[1], '', found)
        quoted(parts[2], f'={name_of(parts[1])}', found)
    elif kind in ('var', 'static', 'struct'):
        for name, value in parts[0]:
            quoted(value, f'{":" if kind == "struct" else "="}{name}', found)
    elif kind == 'two':
        quoted(parts[1:], 'compared' if parts[0] in ('==', '!=', '<', '>') else where, found)
    elif kind == 'switch':
        quoted(parts[0], 'compared', found)
        for value, body in parts[1]:
            quoted(value, 'compared', found)
            quoted(body, '', found)
    elif kind == 'return':
        quoted(parts[0], 'return', found)
    elif kind == 'at':
        quoted(parts[1], where, found)
        quoted(parts[2], 'index', found)
    else:
        quoted(parts, where, found)


def is_read(where, text):
    plain = re.sub(r'\\.', ' ', text)
    if where in TECHNICAL or where.startswith(':__') or NAMES.fullmatch(where) or not WORD.search(plain):  # __type belongs to the library Input
        return False
    if re.fullmatch(r'[a-z0-9_]+([./\-][a-z0-9_*]+)*[./]?', plain):  # a key, the name of a file or of a verb
        return False
    sentence = re.search(r"[^\W\d_][,;:]? +[^\W\d_]", plain) or re.search(r'[^\W\d_]{2}[!?.:|]+$', plain)
    return bool(sentence or DRAWN.fullmatch(where))


def written(root=ROOT / 'game'):
    """(file, line, text) of all words in the scripts, without those of the list."""
    files = [*sorted(root.glob('scripts/*.gml')), *sorted(root.glob('objects/*/*.gml'))]
    sources, macros, texts = {path: path.read_text(encoding='utf-8').lstrip('\ufeff') for path in files}, {}, []
    for path, source in sources.items():
        gml.read_macros(source, macros, str(path))
    for path, source in sources.items():
        found = []
        quoted(gml.parse(source, macros, str(path)), '', found)
        texts += [(str(path.relative_to(root)), source.count('\n', 0, node.at) + 1, source[node.at:node.end][1:-1]) for where, node in found
                  if source[node.at] == '"' and is_read(where, source[node.at:node.end][1:-1])]
    return texts


def in_program(folder=ROOT / 'engine/app'):
    """The same of the files that show something before a script can, or without one."""
    texts = []
    for path in sorted(folder.glob('*.cpp')):
        header = path.with_suffix('.h')
        if not any(SHOWS.search(file.read_text(encoding='utf-8')) for file in (path, header) if file.is_file()):
            continue
        # Remarks become empty, and everything stays at its place
        source = re.sub(r'"(?:[^"\\\n]|\\.)*"|//[^\n]*', lambda part: part[0] if part[0][0] == '"' else ' ' * len(part[0]), path.read_text(encoding='utf-8'))
        for statement in STATEMENT.finditer(source):
            for quote in QUOTED.finditer(statement[0]) if not UNREAD.search(statement[0]) else ():
                text = quote[1]
                is_file = re.fullmatch(r'\S+\.\w+', text)
                if not is_file and (re.match(r'[A-Z][a-z]', text) or re.search(r'[a-z][,.!?:]? +[A-Za-z]{2}', text)):
                    line = source.count('\n', 0, statement.start() + quote.start()) + 1
                    texts.append((f'engine/app/{path.name}', line, text))
    return texts


def allowed(path=LIST):
    """The list: a line with a file, then its texts, without a blank at their end. One that is * stands for all of them."""
    known, file = set(), ''
    for line in path.read_text(encoding='utf-8').splitlines() if path.is_file() else []:
        if line.startswith('  '):
            known.add((file, line[2:]))
        elif line and not line.startswith('#'):
            file = line
    return known


def look(root=ROOT / 'game', path=LIST, program=ROOT / 'engine/app'):
    """What is wrong, one line each."""
    known, texts = allowed(path), in_program(program)
    if (root / 'text/en/village.po').is_file():
        texts += written(root)
    else:  # the words still stand in the scripts, and `text move` takes them out
        known = {(file, text) for file, text in known if file.startswith('engine/')}
    texts = [(file, line, text.rstrip()) for file, line, text in texts]
    there = {(file, text) for file, _, text in texts} | {(file, '*') for file, _, _ in texts}
    return [f'{file if file.startswith("engine/") else f"{root.name}/{file}"}:{line}: "{text}" is written here. Its place is game/text/en, and here its key '
            f'(docs/TEXT.md). If nobody reads it: {path.name}'
            for file, line, text in texts if not known & {(file, text), (file, '*')}] + [
        f'{path.name}: {file} has no "{text}" any more, so its line can go' for file, text in sorted(known - there)]


if __name__ == '__main__':
    ending = look(*(Path(word) for word in sys.argv[1:]))
    print(*ending, sep='\n')
    sys.exit(bool(ending))
