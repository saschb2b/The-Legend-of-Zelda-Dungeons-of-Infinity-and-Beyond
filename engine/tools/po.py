"""Reads and writes the files with the words of the game: game/text/en/*.po for English, game/text/fr.po and so on for other languages.

They are gettext's PO files, so every editor for translators opens them. msgctxt is the key, msgid the English text. docs/TEXT.md has the rest."""
import re
from pathlib import Path

ESCAPES = {'n': '\n', 't': '\t', '"': '"', '\\': '\\'}


class Mistake(Exception):
    pass


class Entry:
    """One text. `texts` has one for each form of its number, or just one."""

    def __init__(self, key, source='', plural=None, texts=(), notes=(), remarks=(), flags=(), line=0, file=None, was=None):
        self.key, self.source, self.plural, self.texts = key, source, plural, list(texts)
        self.was = was                # `#| msgid` the English that this was translated from, if there is another one now
        self.notes = list(notes)      # `#. ` from who wrote the English text: where one reads it, and who says it
        self.remarks = list(remarks)  # `# ` from the translator
        self.flags = list(flags)
        self.line, self.file = line, file

    def __repr__(self):
        return f'<{self.key}>'

    @property
    def english(self):
        return [self.source] if self.plural is None else [self.source, self.plural]


class File:
    def __init__(self, path=None, header='', entries=(), remarks=()):
        self.path, self.header, self.entries, self.remarks = path, header, list(entries), list(remarks)

    def field(self, name):
        """What stands behind a name in the head of the file."""
        found = re.search(rf'^{re.escape(name)}:[ \t]*(.*)$', self.header, re.MULTILINE)
        return found.group(1).strip() if found else ''

    @property
    def in_the_game(self):
        """Whether builds have this language. One that is not ready says no in its head, and stays in the repository and on the website."""
        return self.field('X-In-The-Game').lower() != 'no'


def unquote(text, place):
    found = re.fullmatch(r'"((?:[^"\\]|\\.)*)"', text)
    if not found:
        raise Mistake(f'{place}: a text stands between two "')
    return re.sub(r'\\(.)', lambda escape: ESCAPES.get(escape.group(1), escape.group(0)), found.group(1))


def read(path):
    path = Path(path)
    file, entry, field = File(path), None, None

    def start(line):
        return Entry(None, line=line, file=path)

    def close():
        nonlocal entry
        if entry is None or not entry.fields:
            return
        fields = entry.fields
        key = fields.get('msgctxt')
        texts = [fields[name] for name in sorted((name for name in fields if name.startswith('msgstr')), key=lambda name: int(name[7:-1] or 0) if '[' in name else 0)]
        if key is None and fields.get('msgid') == '':
            file.header, file.remarks = ''.join(texts), entry.remarks
        elif key is None:
            raise Mistake(f'{path}:{entry.line}: a text without its key, msgctxt')
        else:
            entry.key, entry.source, entry.plural, entry.texts = key, fields.get('msgid', ''), fields.get('msgid_plural'), texts
            file.entries.append(entry)
        entry = None

    for number, line in enumerate(path.read_text(encoding='utf-8-sig').splitlines(), 1):
        line = line.strip()
        place = f'{path}:{number}'
        if not line or line.startswith('#~'):  # what an editor has put aside
            continue
        if line.startswith('#'):
            if entry is not None and entry.fields:
                close()
            if entry is None:
                entry, field = start(number), None
                entry.fields = {}
            if line.startswith('#.'):
                entry.notes.append(line[2:].strip())
            elif line.startswith('#,'):
                entry.flags += [flag.strip() for flag in line[2:].split(',')]
            elif line.startswith('#| msgid "'):
                entry.was = unquote(line[9:], place)
            elif line.startswith('#| "') and entry.was is not None:
                entry.was += unquote(line[3:], place)
            elif not line.startswith(('#:', '#|')):
                entry.remarks.append(line[1:].strip())
            continue
        if line.startswith('"'):
            if field is None:
                raise Mistake(f'{place}: this belongs to nothing')
            entry.fields[field] += unquote(line, place)
            continue
        found = re.fullmatch(r'(msgctxt|msgid|msgid_plural|msgstr(?:\[\d+\])?)\s*(".*)', line)
        if not found:
            raise Mistake(f'{place}: expected msgctxt, msgid or msgstr and a text')
        field, text = found.groups()
        if entry is not None and (field in entry.fields or field == 'msgctxt' and entry.fields or field == 'msgid' and 'msgstr' in entry.fields):
            close()
        if entry is None:
            entry = start(number)
            entry.fields = {}
        if not entry.fields:
            entry.line = number
        entry.fields[field] = unquote(text, place)
    close()
    return file


def quote(text):
    return '"' + text.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t') + '"'


def written(name, text):
    """A field. A text of several lines stands on several lines."""
    if '\n' not in text[:-1]:
        return [f'{name} {quote(text)}']
    return [f'{name} ""', *(quote(line) for line in re.findall(r'[^\n]*\n|[^\n]+$', text))]


def show(entry, translated=True):
    lines = [f'# {remark}'.rstrip() for remark in entry.remarks] + [f'#. {note}' for note in entry.notes]
    if entry.flags:
        lines.append('#, ' + ', '.join(entry.flags))
    if entry.was is not None:
        lines += [f'#| {line}' for line in written('msgid', entry.was)]
    lines += written('msgctxt', entry.key) + written('msgid', entry.source)
    if entry.plural is not None:
        lines += written('msgid_plural', entry.plural)
    if translated and entry.plural is not None:
        for number, text in enumerate(entry.texts or ['', '']):
            lines += written(f'msgstr[{number}]', text)
    elif translated:
        lines += written('msgstr', entry.texts[0] if entry.texts else '')
    return '\n'.join(lines) + '\n'


def text_of(file, translated=True):
    parts = []
    if file.header or file.remarks:
        parts.append('\n'.join([f'# {remark}'.rstrip() for remark in file.remarks] + ['msgid ""'] + written('msgstr', file.header)) + '\n')
    parts += [show(entry, translated) for entry in file.entries]
    return '\n'.join(parts)


def write(file, path=None):
    Path(path or file.path).write_text(text_of(file), encoding='utf-8')


# --- What a text may hold: {count} is a value, {@action} or {the @action} a button, *word* stands out, \* and \{ are only signs

BUTTONS = ('@action', '@Action', '@sword', '@Sword', '@join')  # with a capital where a sentence begins with the name of the button
MARKS = re.compile(r'\\([-*{}\\])|\{([^{}]*)\}|([*{}])')


def button_of(name):
    """The "@action" of {@action} and of {the @action}. What stands before the @ is only read where the game writes the name of the button and shows no picture."""
    return name[name.index('@'):] if '@' in name else ''


def values(text):
    """The names of the values in a text."""
    return {name for sign, name, _ in MARKS.findall(text) if not sign and name and not button_of(name)}


def buttons(text):
    """The buttons in a text. Whether the name of one begins with a capital is a matter of the language."""
    return {button_of(name).lower() for sign, name, _ in MARKS.findall(text) if not sign and button_of(name)}


def faults(text):
    """What is wrong with the marks of a text."""
    found, stars = [], 0
    for sign, name, other in MARKS.findall(text):
        if sign:
            continue
        if other == '*':
            stars += 1
        elif other:
            found.append(f'"{other}" has no counterpart')
        elif button_of(name) and button_of(name) not in BUTTONS:
            found.append(f'there is no button "{{{name}}}"')
        elif not button_of(name) and not re.fullmatch(r'[a-z_]+', name):
            found.append(f'"{{{name}}}" is no name of a value')
    if stars % 2:
        found.append('a "*" has no counterpart')
    return found


# --- English

KEY = re.compile(r'[a-z0-9_]+(\.[a-z0-9_]+)+')


def english(folder):
    """All texts of the game in their order, the files by their names."""
    entries, known = [], {}
    for path in sorted(Path(folder).glob('*.po')):
        for entry in read(path).entries:
            place = f'{path}:{entry.line}'
            if not KEY.fullmatch(entry.key):
                raise Mistake(f'{place}: a key is made of small letters, digits, _ and at least one dot, and "{entry.key}" is not')
            if entry.key.split('.')[0] != path.stem:
                raise Mistake(f'{place}: {entry.key} belongs into {entry.key.split(".")[0]}.po')
            if entry.key in known:
                raise Mistake(f'{place}: {entry.key} stands in {known[entry.key]}, too')
            if not entry.source:
                raise Mistake(f'{place}: {entry.key} has no text')
            for text in entry.english:
                for fault in faults(text):
                    raise Mistake(f'{place}: {entry.key}: {fault}')
            known[entry.key] = place
            entries.append(entry)
    if not entries:
        raise Mistake(f'{folder} has no texts')
    names = set().union(*(values(text) for entry in entries for text in entry.english))
    if len(names) > 250:
        raise Mistake(f'{folder} has {len(names)} names of values, and a text keeps each as one byte (library/said.cpp)')
    return entries
