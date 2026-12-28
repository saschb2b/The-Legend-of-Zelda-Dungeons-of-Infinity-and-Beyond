"""beyond.py text move: takes the words out of the scripts and puts them into game/text/en, once on every branch that still has them in its scripts.

What goes where stands in tools/words/*.txt:

  == scripts/NovaOptions.gml           the file
  -- NovaOption_Info                   and the function in it. Without a name it is the code of an event or what stands outside of functions
  options.hd2d "HD-2D view"            this text there becomes Say("options.hd2d")
  options.quality.* ["Low", "High"]    this list becomes SayAll("options.quality"), with options.quality.1 and options.quality.2
  options.off #2 "Off"                 only the second of the texts that are the same there, `#all` for all of them
  play.bag.more "MORE" => "More"       this text there becomes Say("play.bag.more"), and its English is another one now
  play.bag.more "MORE" => beyond_capitals     it becomes beyond_capitals(Say("play.bag.more")). Its English stands elsewhere
  id "About" => "about"                a word that the script compares or remembers gets a name of its own instead
  <<<                                  other code: what stands before === becomes what stands behind it. Spaces and line ends do not matter
  "Saved " + ago
  ===
  Say("options.saved", {ago: ago})
  >>>
  whole 5f3a1c02                       the whole function is another one, up to >>>. The number is a checksum of the old one, so that nobody's work is lost
  function Item_Name(which) { … }
  >>>
  maybe options.camera "Camera"        in front of any of these: only some branches have it, so nobody has to hear that it is not there
  options.saved + "Saved {ago}"        a text that such new code asks for, perhaps with a second one for several: + "{count} hour" / "{count} hours"
  note options.hd2d The rows of the page "Options"     for translators: where one reads all texts whose keys begin so, and who says them.
                                       Each text has the note of its longest beginning. The one of the first word stands at the head of the file
  note *.help …                        the same for all whose keys end so

What has been moved already is left alone, so it can run again.
authors.txt is no table. It says which sentences of the original's data have a text of ours, and goes along to game/text."""
import hashlib
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [folder for folder in (str(ROOT / 'engine/tools'),) if folder not in sys.path]

import gml  # noqa: E402
import po  # noqa: E402

GAME = ROOT / 'game'


class Move:
    def __init__(self, kind, file, function, key='', texts=(), which='', old='', new='', place='', english=None, through=''):
        self.kind, self.file, self.function, self.key, self.texts, self.which = kind, file, function, key, list(texts), which
        self.old, self.new, self.place = old, new, place
        self.english = self.texts if english is None else english  # none if the text only goes through a function
        self.through = through
        self.maybe = False


class Table:
    def __init__(self):
        self.moves, self.added, self.notes = [], {}, {}
        self.maybe = set()  # keys of texts that are only there if a script asks for them


TEXT = re.compile(r'"((?:[^"\\]|\\.)*)"')
NAME = re.compile(r'id\s+(?:(?P<which>#\d+|#all)\s+)?"(?P<old>(?:[^"\\]|\\.)*)"\s+=>\s+"(?P<new>[\w ]+)"$')
OTHER = re.compile(r'\s+=>\s+(?:"(?P<text>(?:[^"\\]|\\.)*)"|(?P<through>\w+))$')
LINE = re.compile(r'(?P<key>[a-z0-9_.]+(?:\.\*)?)\s+(?:(?P<which>#\d+|#all)\s+)?(?P<plus>\+\s*)?(?P<rest>["\[].*)$')


def read(folder=ROOT / 'tools/words'):
    table = Table()
    for path in sorted(path for path in folder.glob('*.txt') if path.name != 'authors.txt'):
        file = function = ''
        lines = iter(enumerate(path.read_text(encoding='utf-8').splitlines(), 1))
        for number, line in lines:
            place = f'{path}:{number}'
            if not line.strip() or line.startswith('# '):
                continue
            known = len(table.moves)
            maybe = line.startswith('maybe ')
            line = line[len('maybe '):] if maybe else line
            if line.startswith('== '):
                file, function = line[3:].strip(), ''
            elif line.startswith('--'):
                function = line[2:].strip()
            elif line.startswith('note '):
                _, key, note = line.split(' ', 2)
                table.notes[key] = note
            elif line.startswith('id '):
                found = NAME.match(line)
                if not found:
                    raise po.Mistake(f'{place}: cannot be read: {line}')
                table.moves.append(Move('id', file, function, texts=[unescape(found['old'])], which=found['which'] or '', new=found['new'], place=place))
            elif line.startswith('whole '):
                checksum, code = line.split()[1], []
                for _, line in lines:
                    if line == '>>>':
                        break
                    code.append(line)
                table.moves.append(Move('whole', file, function, which=checksum, new='\n'.join(code), place=place))
            elif line.startswith('<<<'):
                parts = [[], []]
                side = 0
                for _, line in lines:
                    if line == '===':
                        side = 1
                    elif line == '>>>':
                        break
                    else:
                        parts[side].append(line)
                table.moves.append(Move('code', file, function, old='\n'.join(parts[0]), new='\n'.join(parts[1]), place=place))
            else:
                found = LINE.match(line)
                if not found:
                    raise po.Mistake(f'{place}: cannot be read: {line}')
                other = OTHER.search(found['rest'])
                texts = [unescape(text) for text in TEXT.findall(found['rest'][:other.start()] if other else found['rest'])]
                key = found['key']
                if found['plus']:
                    if table.added.get(key, texts) != texts:
                        raise po.Mistake(f'{place}: {key} has two texts')
                    table.added[key] = texts
                    if maybe:
                        table.maybe.add(key)
                elif key.endswith('.*'):
                    table.moves.append(Move('list', file, function, key[:-2], texts, found['which'] or '', place=place))
                else:
                    english = None if not other else [] if other['through'] else [unescape(other['text'])]
                    through = other['through'] or '' if other else ''
                    table.moves.append(Move('text', file, function, key, texts, found['which'] or '', place=place, english=english, through=through))
            for one in table.moves[known:]:
                one.maybe = maybe
    return table


def unescape(text):
    return re.sub(r'\\(.)', lambda sign: {'n': '\n', 't': '\t'}.get(sign[1], sign[1]), text)


def escape(text):
    return text.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')


# --- The words as a script has them, and as a translator does ------------------------------------------------------------------------

def for_translators(text):
    """{word} stands out in the scripts, and *word* does in the files. {@action} and {the @action} are buttons in both."""
    text = re.sub(r'([*\\])', r'\\\1', text)
    text = re.sub(r'\{([^{}@]*)\}', r'*\1*', text)
    return text


# In a message these stood out because the script looked for them. Now each text says it itself, so that every language can
WORDS = ('magic mushroom', 'mushroom', 'magic powder', 'magic cape', 'medallion', 'mirror', 'moon pearl', 'wishing stone', 'master key', 'treasure room key', 'spare key', 'keys', 'key',
         'kinstones', 'kinstone', '2 gems', '3 gems', 'gems', 'hookshot', 'boomerang', 'bombs', 'bomb bag', 'spread bow', 'bow', 'arrows', 'arrow quiver', 'oil lamp', 'lamp', 'compass',
         'power gloves', 'leather gloves', 'heart container', 'heart containers', 'inventory slot', 'inventory slots', 'coupon', 'master sword', 'diet book', 'gem bag', 'food bag',
         'pendant bag', 'treasure chest', 'letter', 'pendant of immunity', 'spin attack', "lanmola's lair", 'curse', 'cursed', 'effect:', 'task:', 'torches')
OUT = [re.compile(r'(?<![^\W\d_])(?:' + '|'.join(map(re.escape, sorted(WORDS, key=len, reverse=True))) + r')(?![^\W\d_])'), re.compile(r'(?:\d+|\{\w+\}) rupees?')]
BUTTON = re.compile(r'(?<= )((?:the )?)(action|sword) button')
MESSAGES = re.compile(r'(village|dungeon)\..+|items\..+\.(got|info)|play\.(shop\.\w+|curse\.(blocked|message|rupees|heart_container))')


def with_marks(key, text):
    if not MESSAGES.fullmatch(key) or '*' in text:
        return text
    plain = text.lower().replace('\n', ' ').replace('|', ' ').replace('\u2019', "'")
    found = [(hit.start(), hit.end(), '') for one in OUT for hit in one.finditer(plain)]
    found += [(hit.start(), hit.end(), f'{{{hit[1]}@{hit[2]}}}') for hit in BUTTON.finditer(plain)]
    for at, end, button in sorted(found, reverse=True):
        text = text[:at] + (button or f'*{text[at:end]}*') + text[end:]
    return text


# --- One script ------------------------------------------------------------------------------------------------------------------------

class Script:
    def __init__(self, path, shown):
        self.path, self.shown, self.text = path, shown, path.read_text(encoding='utf-8')
        self.changes = []  # (from, to, new code)

    def parse(self):
        macros = {}
        gml.read_macros(self.text, macros, self.shown)
        self.tree = gml.parse(self.text, macros, self.shown)
        self.functions, self.nodes = {}, []
        self.visit(self.tree, '')

    def visit(self, node, function):
        if isinstance(node, gml.Node):
            if node.kind == 'function' and node.parts[0]:
                function = node.parts[0]
                self.functions[function] = node
            if node.kind in ('text', 'list'):
                self.nodes.append((function, node))
            if node.kind == 'struct':
                for _, value in node.parts[0]:
                    self.visit(value, function)
                return
            for part in node.parts:
                self.visit(part, function)
        elif isinstance(node, (list, tuple)):
            for part in node:
                self.visit(part, function)

    def find_texts(self, function, text):
        return [node for where, node in self.nodes if where == function and node.kind == 'text' and node.parts[0] == text]

    def find_lists(self, function, texts):
        return [node for where, node in self.nodes if where == function and node.kind == 'list'
                and [item.parts[0] if item.kind == 'text' else None for item in node.parts[0]] == texts]

    def code_of(self, function):
        node = self.functions.get(function)
        return self.text[node.at:node.end] if node else self.text

    def change(self, node, new):
        self.changes.append((node.at, node.end, new))

    def changed(self):
        text = self.text
        for at, end, new in sorted(self.changes, reverse=True):
            text = text[:at] + new + text[end:]
        return text


def indented(new, text, at):
    """Code of a table that begins at the first column gets the place of the code it replaces."""
    own_place = new.strip('\n').startswith((' ', '\t'))
    new = new.strip()
    before = text[text.rfind('\n', 0, at) + 1:at]
    lines = new.split('\n')
    if own_place or before.strip() or all(line.startswith((' ', '\t')) for line in lines[1:] if line):
        return new
    return '\n'.join([lines[0]] + [before + line if line else line for line in lines[1:]])


def words_of(code):
    return re.findall(r'"(?:[^"\\]|\\.)*"|\w+|[^\w\s]', code)


def pattern(code):
    """Code as a pattern for which spaces and line ends do not matter."""
    return re.compile(r'\s*'.join(map(re.escape, words_of(code))))


def is_gone(code, text):
    """Whether code that a table takes away is away and has not only changed: none of its functions is there, or of other code not its first line."""
    names = re.findall(r'^function (\w+)\(', code, re.MULTILINE)
    if names:
        return not any(re.search(rf'\bfunction {name}\(', text) for name in names)
    return not pattern(next(line for line in code.splitlines() if line.strip() and not line.strip().startswith('//'))).search(text)


def checksum_of(code):
    return hashlib.sha256('\0'.join(words_of(code)).encode()).hexdigest()[:8]


def move(table, folder=GAME):
    """Changes the scripts. Gives the texts that came out of them, {key: [English, for several]}, and what to tell."""
    said, texts, told, moved, already = {}, {}, [], 0, 0
    scripts = {}
    by_file = {}
    for one in table.moves:
        by_file.setdefault(one.file, []).append(one)
    for file, moves in by_file.items():
        path = folder / file
        if not path.is_file():
            if not all(one.maybe for one in moves):
                told.append(f'{file} is not there')
            continue
        script = Script(path, file)
        # Other code first: the simple texts are looked for in what comes of it
        for one in moves:
            if one.kind != 'code':
                continue
            found = list(pattern(one.old).finditer(script.text))
            # A new function before the old code, for example: there the old code is found again after the move
            if one.new.strip() and pattern(one.old).search(one.new) and pattern(one.new).search(script.text):
                already += 1
            elif len(found) == 1:
                at, end = found[0].span()
                if not one.new.strip():  # with its line, and the empty ones below it
                    at = script.text.rfind('\n', 0, at) + 1 if not script.text[script.text.rfind('\n', 0, at) + 1:at].strip() else at
                    end = re.compile(r'[ \t]*\n*').match(script.text, end).end()
                script.text = script.text[:at] + indented(one.new, script.text, at) + script.text[end:]
                moved += 1
            elif not found and (pattern(one.new).search(script.text) if one.new.strip() else is_gone(one.old, script.text)):
                already += 1
            elif not one.maybe or found:
                told.append(f'{one.place}: {file} has this code {len(found)} times: {one.old.strip().splitlines()[0][:100]}')
        script.parse()
        whole = [one for one in moves if one.kind == 'whole']
        for one in whole:
            node = script.functions.get(one.function)
            if node and checksum_of(script.text[node.at:node.end]) == one.which:
                script.change(node, one.new.strip())
                moved += 1
            elif pattern(one.new).search(script.text):
                already += 1
            elif node or not one.maybe:
                told.append(f'{one.place}: {file}, {one.function} is another one since' + (f' ({checksum_of(script.text[node.at:node.end])} now)' if node else ''))
        if script.changes:
            script.text, script.changes = script.changed(), []
            script.parse()
        for one in moves:
            if one.kind in ('code', 'whole'):
                continue
            ask = f'"{one.new}"' if one.kind == 'id' else f'Say("{one.key}")' if one.kind == 'text' else f'SayAll("{one.key}")'
            if one.through:
                ask = f'{one.through}({ask})'
            found = script.find_lists(one.function, one.texts) if one.kind == 'list' else script.find_texts(one.function, one.texts[0])
            if one.which == '#all' and found:
                chosen = found
            elif one.which and len(found) >= int(one.which[1:] if one.which != '#all' else 1):
                chosen = [found[int(one.which[1:]) - 1]]
            else:
                chosen = found if len(found) == 1 and not one.which else []
            if chosen:
                for node in chosen:
                    script.change(node, ask)
                moved += 1
            elif ask in script.code_of(one.function):
                already += 1
                if one.maybe:  # nobody knows any more whether it was this text, or another one of the same place
                    continue
            else:
                if found or not one.maybe:
                    told.append(f'{one.place}: {file}, {one.function or "outside of functions"}, has this text {len(found)} times: {one.texts[0][:80]}')
                continue
            if one.kind != 'id':
                keys = [one.key] if one.kind == 'text' else [f'{one.key}.{number}' for number in range(1, len(one.texts) + 1)]
                for key, text in zip(keys, one.english):
                    if texts.setdefault(key, [for_translators(text)]) != [for_translators(text)]:
                        told.append(f'{one.place}: {key} is another text already: {texts[key][0][:80]}')
        scripts[path] = script.changed()
    for key, given in table.added.items():
        if key not in table.maybe or any(f'"{key}"' in text for text in scripts.values()):
            texts.setdefault(key, given)
    said.update(texts)
    return scripts, said, told, moved, already


def note_of(table, key):
    """The one of the longest beginning, and the one of the end."""
    words = key.split('.')
    names = ['.'.join(words[:count]) for count in range(len(words), 1, -1)]
    return [table.notes[name] for name in [next((name for name in names if name in table.notes), None), '*.' + words[-1]] if name in table.notes]


HEADER = 'Language: en\nMIME-Version: 1.0\nContent-Type: text/plain; charset=UTF-8\nContent-Transfer-Encoding: 8bit\n'


def write_english(table, texts, folder=GAME / 'text/en'):
    """New texts come into their files, each behind the others whose keys begin like its own. Those that are there already stay as they are."""
    folder.mkdir(parents=True, exist_ok=True)
    for name in sorted({key.split('.')[0] for key in texts}):
        path = folder / f'{name}.po'
        file = po.read(path) if path.exists() else po.File(path)
        file.header = file.header or HEADER
        file.remarks = file.remarks or [table.notes[name] for name in [name] if name in table.notes]
        there = {entry.key for entry in file.entries}
        for key, english in texts.items():
            if key.split('.')[0] != name or key in there:
                continue
            forms = [with_marks(key, text) for text in english]
            entry = po.Entry(key, forms[0], forms[1] if len(forms) > 1 else None, notes=note_of(table, key))
            file.entries.insert(place_for(file.entries, key), entry)
        path.write_text(po.text_of(file, translated=False), encoding='utf-8')


def place_for(entries, key):
    words = key.split('.')
    for count in range(len(words) - 1, 0, -1):
        begin = words[:count]
        last = max((place for place, entry in enumerate(entries) if entry.key.split('.')[:count] == begin), default=-1)
        if last >= 0:
            return last + 1
    return len(entries)


def main(write=True):
    table = read()
    scripts, texts, told, moved, already = move(table)
    if write:
        for path, text in scripts.items():
            if path.read_text(encoding='utf-8') != text:
                path.write_text(text, encoding='utf-8')
        write_english(table, texts)
        shutil.copyfile(ROOT / 'tools/words/authors.txt', GAME / 'text/authors.txt')
    return told + [f'{moved} moved, {already} were already, {len(told)} not found, {len(texts)} texts']


if __name__ == '__main__':
    print(*main('--try' not in sys.argv), sep='\n')
