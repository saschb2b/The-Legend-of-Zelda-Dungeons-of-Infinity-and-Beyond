#!/usr/bin/env python3
"""Reads game/additions.txt, checks everything in it and packs it with its files into one file for the program.

  engine/tools/additions.py GAME_FOLDER OUT [--original GAME_FILE]

docs/ADDITIONS.md describes the format. With the original game file it also checks the names and numbers that refer to it.
"""
import re
import sys
import zipfile
from pathlib import Path

import letter_pages
import levels
import packed
import po
import translations
from gamefile import GameFile

KINDS = ('sprite', 'tileset', 'sound', 'shader', 'object', 'room', 'file')


class Mistake(Exception):
    pass


def read(path):
    """A list of (kind, name, line number, settings). A setting is a list of words, the first one is its name."""
    entries = []
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        words = line.split('#')[0].split()
        if not words:
            continue
        if not line[0].isspace():
            if len(words) != 2 or words[0] not in KINDS:
                raise Mistake(f'{path}:{number}: expected one of {", ".join(KINDS)} and a name')
            entries.append((words[0], words[1], number, []))
        elif not entries:
            raise Mistake(f'{path}:{number}: a setting before the first entry')
        else:
            entries[-1][3].append((number, words))
    return entries


def png_size(data):
    if data[:8] != b'\x89PNG\r\n\x1a\n' or data[12:16] != b'IHDR':
        raise ValueError('not a PNG picture')
    return int.from_bytes(data[16:20], 'big'), int.from_bytes(data[20:24], 'big')


def sprite_table(path):
    """Release builds have the base tables but do not need a copy of the player's game."""
    sprites = {}
    for _, name, _, settings in read(path):
        size = next(words[1:] for _, words in settings if words[0] == 'size')
        count = sum(len(words) - 1 for _, words in settings if words[0] == 'frames')
        sprites[name] = (int(size[0]), int(size[1]), count)
    return sprites


class Checker:
    # What stands after the name of each setting: n a number, c a count or an index, f a file, w another word.
    FORMS = {
        'sprite': {'size': 'cc', 'origin': 'nn', 'box': 'nnnn', 'speed': 'n', 'slices': 'nnnnnnnnn', 'picture': 'cf', 'pictures': 'cf', 'apart': ''},
        'tileset': {},
        'sound': {'file': 'f', 'volume': 'n', 'group': 'w'},
        'shader': {'vertex': 'f', 'fragment': 'f'},
        'object': {'sprite': 'w', 'parent': 'w', 'depth': 'n', 'persistent': '', 'invisible': '', 'solid': ''},
        'room': {'height': 'n', 'width': 'n', 'view': 'nnnnnnn'},
        'file': {},
    }

    def __init__(self, folder, original):
        self.folder, self.path = folder, folder / 'additions.txt'
        self.entries = read(self.path)
        self.files = {}
        later = folder / 'later.txt'  # what no release has yet
        self.later = {word for line in later.read_text(encoding='utf-8').splitlines() for word in line.split('#')[0].split()} if later.exists() else set()
        self.known = {}  # what the original has, by kind: {name: something about it}
        if original:
            self.known = {
                'sprite': {s['name']: (s['width'], s['height'], len(s['pictures'])) for s in original.sprites()},
                'tileset': {t['name']: (t['tile_width'], t['tile_height'], t['tiles']) for t in original.tilesets()},
                'sound': {s['name']: None for s in original.sounds()},
                'shader': {s['name']: None for s in original.shaders()},
                'object': {o['name']: None for o in original.objects()},
                'room': {r['name']: None for r in original.rooms()},
                'group': {name: None for name in original.audio_groups()},
            }
        elif (folder / 'base/sprites.txt').is_file():
            self.known['sprite'] = sprite_table(folder / 'base/sprites.txt')

    def fail(self, line, text):
        raise Mistake(f'{self.path}:{line}: {text}')

    def file(self, line, name):
        path = self.folder / name
        if name not in self.files:
            if not path.is_file():
                self.fail(line, f'there is no {path}')
            self.files[name] = path.read_bytes()
        return self.files[name]

    def words(self, line, form, words):
        if len(words) != len(form) + 1:
            self.fail(line, f'{words[0]} takes {len(form)} values')
        for kind, word in zip(form, words[1:]):
            if not re.fullmatch({'n': r'-?\d+(\.\d+)?', 'c': r'\d+'}.get(kind, '.*'), word):
                self.fail(line, f'{word} is not a number')
            if kind == 'f':
                self.file(line, word)

    def sprite(self, line, name, given, settings, fresh):
        """The size and the pictures. `sprites` holds the size and the number of pictures of every sprite so far."""
        width, height, count = (0, 0, 0) if fresh else self.sprites[name]
        if 'size' in given:
            width, height = int(given['size'][0]), int(given['size'][1])
            replaces_all = 'pictures' in given or 'original' in given
            if 'sprite' in self.known and not fresh and not replaces_all and sum(words[0] == 'picture' for _, words in settings) < count:
                self.fail(line, f'{name} gets another size, so it needs all {count} pictures')
        if 'original' in given:
            if 'pictures' in given or 'apart' in given:
                self.fail(line, 'original cannot be combined with pictures or apart')
            count = 0
        for at, words in settings:
            if words[0] == 'original':
                if len(words) < 3 or not all(re.fullmatch('[0-9]+', n) for n in words[2:]):
                    self.fail(at, 'expected: original SPRITE NUMBER ...')
                if words[1] not in self.known.get('sprite', {}):
                    self.fail(at, f'the original has no sprite {words[1]}')
                w, h, frames = self.known['sprite'][words[1]]
                if (w, h) != (width, height):
                    self.fail(at, f'{words[1]} does not have {width} x {height} pixels')
                if any(int(n) >= frames for n in words[2:]):
                    self.fail(at, f'{words[1]} has only {frames} frames')
                count += len(words) - 2
                continue
            if words[0] not in ('picture', 'pictures'):
                continue
            number, size = int(words[1]), png_size(self.file(at, words[2]))
            if words[0] == 'picture':
                if number > count:
                    self.fail(at, f'the next picture of {name} has the number {count}')
                count = max(count, number + 1)
                if width and size != (width, height):
                    self.fail(at, f'{words[2]} does not have {width} x {height} pixels')
            else:
                count = number
                if width and (size[0] % width or size[1] != height * -(-number // (size[0] // width))):
                    self.fail(at, f'{words[2]} does not hold {number} pictures of {width} x {height} pixels')
        self.sprites[name] = (width, height, count)

    def tileset(self, name, settings):
        for at, words in settings:
            if words[0] != 'tiles' or len(words) < 3 or not all(word.isdigit() for word in words[1:-1]):
                self.fail(at, 'expected: tiles NUMBER ... FILE')
            size, numbers = png_size(self.file(at, words[-1])), [int(word) for word in words[1:-1]]
            if 'tileset' in self.known:
                width, height, count = self.known['tileset'][name]
                if size[0] % width or size[1] % height or size[0] // width * (size[1] // height) != len(numbers):
                    self.fail(at, f'{words[-1]} does not hold {len(numbers)} tiles of {width} x {height} pixels')
                if max(numbers) >= count:
                    self.fail(at, f'{name} has only {count} tiles')

    def check(self):
        needs = {'sprite': {'size', 'origin', 'box'}, 'sound': {'file'}, 'shader': {'vertex', 'fragment'}}
        seen, many = set(), ('picture', 'original', 'view', 'tiles')
        self.sprites = dict(self.known.get('sprite', {}))
        for kind, name, line, settings in self.entries:
            if (kind, name) in seen:
                self.fail(line, f'{kind} {name} stands here twice')
            given = {}
            for at, words in settings:
                if words[0] in given and words[0] not in many:
                    self.fail(at, f'{words[0]} stands here twice')
                given[words[0]] = words[1:]
                if kind == 'tileset' or (kind == 'sprite' and words[0] == 'original'):
                    continue
                if words[0] not in self.FORMS[kind]:
                    self.fail(at, f'a {kind} has no {words[0]}')
                self.words(at, self.FORMS[kind][words[0]], words)
            if kind == 'file':
                self.file(line, name)
                continue
            fresh = kind in self.known and name not in self.known[kind]
            if fresh and kind in ('room', 'tileset'):
                self.fail(line, f'the original has no {kind} {name}')
            if fresh and not needs.get(kind, set()) <= set(given):
                self.fail(line, f'a new {kind} needs {", ".join(sorted(needs[kind]))}')
            if kind == 'sprite':
                if 'sprite' not in self.known:
                    self.sprites[name] = (0, 0, sys.maxsize)
                self.sprite(line, name, given, settings, fresh)
                if not self.sprites[name][2]:
                    self.fail(line, 'a new sprite needs a picture')
            if kind == 'tileset':
                self.tileset(name, settings)
            for word, other in (('sprite', 'sprite'), ('parent', 'object'), ('group', 'group')):
                if other in self.known and word in given and given[word][0] not in self.known[other] and (other, given[word][0]) not in seen:
                    self.fail(line, f'there is no {other} {given[word][0]} before this entry')
            seen.add((kind, name))
        for path in sorted(self.folder.rglob('*')):
            name = path.relative_to(self.folder).as_posix()
            if name in {f'pictures/letters_{code}.png' for code in letter_pages.NAMES}:
                continue  # source of the sheets chosen below for each language
            if path.suffix in ('.png', '.ogg', '.wav', '.vsh', '.fsh', '.glb') and name not in self.files and name not in self.later:
                raise Mistake(f'{path}: nothing in {self.path.name} uses this file')


def languages(folder):
    """What the pack has of game/text (docs/TEXT.md): a file for each language besides English, with nothing but what the program reads of it, and a list of
    them with the names that they have for themselves, and with who has translated them."""
    files, names = {}, []
    english = None
    for path in sorted((folder / 'text').glob('*.po')):
        language = po.read(path)
        if not language.in_the_game:
            continue
        fields, by = {name: language.field(name) for name in ('Language', 'X-Language-Name', 'Plural-Forms')}, language.field('X-Translators')
        english = english or po.english(folder / 'text/en')
        wrong = [str(finding) for finding in translations.look_at(language, english) if finding.kind == 'wrong']
        if wrong:
            raise Mistake('\n'.join(wrong))
        names.append(f'{path.stem} {fields["X-Language-Name"]}' + (f'\t{by}' if by else '') + '\n')
        said = [entry for entry in language.entries if any(entry.texts)]
        for entry in said:
            entry.source, entry.plural, entry.notes, entry.remarks, entry.flags = '', '' if len(entry.texts) > 1 else None, [], [], []
        files[f'text/{path.name}'] = po.text_of(po.File(header=''.join(f'{name}: {field}\n' for name, field in fields.items()), entries=said)).encode()
    if files:
        files['text/languages.txt'] = ''.join(names).encode()
    return files


def pack(checker, out):
    """A ZIP that is always the same for the same contents."""
    with zipfile.ZipFile(out, 'w') as archive:
        def add(name, data, method):
            info = zipfile.ZipInfo(name, (2000, 1, 1, 0, 0, 0))
            info.compress_type, info.external_attr, info.create_system = method, 0o644 << 16, 3
            archive.writestr(info, data)
        add('additions.txt', checker.path.read_bytes(), zipfile.ZIP_DEFLATED)
        for table in sorted((checker.folder / 'base').glob('*.txt')):
            add('base/' + table.name, table.read_bytes(), zipfile.ZIP_DEFLATED)
        for name, data in sorted(checker.files.items()):
            add(name, data, zipfile.ZIP_DEFLATED if name.endswith(('sh', '.glb', 'palette.json')) else zipfile.ZIP_STORED)
        base = checker.folder / 'base'
        if (base / 'rooms').is_dir() or (base / 'plans').is_dir():
            for name in ('data_d', 'data_r'):
                add('levels/data/' + name, packed.pack(levels.read(base, name)), zipfile.ZIP_STORED)
        for name, data in checker.languages.items():
            add(name, data, zipfile.ZIP_DEFLATED)


def main():
    words = sys.argv[1:]
    original = None
    if '--original' in words:
        at = words.index('--original')
        original = GameFile(words[at + 1])
        del words[at:at + 2]
    if len(words) != 2:
        sys.exit(__doc__)
    try:
        checker = Checker(Path(words[0]), original)
        checker.check()
        pages = letter_pages.pages(checker.folder)
        checker.languages = languages(checker.folder)
        checker.languages.update(pages)
    except (Mistake, po.Mistake, ValueError) as mistake:
        sys.exit(str(mistake))
    pack(checker, words[1])
    kinds = [kind for kind, *_ in checker.entries]
    counts = [(kinds.count(kind), kind) for kind in KINDS if kind in kinds]
    print(', '.join(f'{count} {kind}' + 's' * (count != 1) for count, kind in counts) + f', {Path(words[1]).stat().st_size} bytes')


if __name__ == '__main__':
    main()
