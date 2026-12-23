#!/usr/bin/env python3
"""Reads game/additions.txt, checks everything in it and packs it with its files into one file for the program.

  engine/tools/additions.py GAME_FOLDER OUT [--original GAME_FILE]

docs/ADDITIONS.md describes the format. With the original game file it also checks the names and numbers that refer to it.
"""
import re
import sys
import zipfile
from pathlib import Path

from gamefile import GameFile

KINDS = ('sprite', 'sound', 'shader', 'object', 'room', 'file')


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


class Checker:
    # How many words each setting has after its name, and whether they are numbers.
    FORMS = {
        'sprite': {'size': 'nn', 'origin': 'nn', 'box': 'nnnn', 'speed': 'n', 'slices': 'nnnnnnnnn'},
        'sound': {'file': 'f', 'volume': 'n'},
        'shader': {'vertex': 'f', 'fragment': 'f'},
        'object': {'sprite': 'w', 'parent': 'w', 'depth': 'n', 'persistent': '', 'invisible': '', 'solid': ''},
        'room': {'height': 'n', 'width': 'n', 'view': 'nnnnnnn'},
        'file': {},
    }

    def __init__(self, folder, original):
        self.folder, self.path = folder, folder / 'additions.txt'
        self.entries = read(self.path)
        self.files = {}
        self.sprites = {s['name']: (s['width'], s['height'], len(s['pictures'])) for s in original.sprites()} if original else None
        self.objects = {o['name'] for o in original.objects()} if original else None
        self.rooms = {r['name'] for r in original.rooms()} if original else None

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
            if kind == 'n' and not re.fullmatch(r'-?\d+(\.\d+)?', word):
                self.fail(line, f'{word} is not a number')
            if kind == 'f':
                self.file(line, word)

    def picture(self, line, name, words):
        """picture N FILE [over SPRITE M], or picture N copy SPRITE M"""
        width, height, count = self.sprites_now[name]
        if len(words) < 3 or not words[1].isdigit() or int(words[1]) > count:
            self.fail(line, f'expected a picture with a number up to {count}')
        copies = words[2] == 'copy'
        source = words[3:] if copies else words[4:]
        if copies or len(words) > 3:
            if len(source) != 2 or not source[1].isdigit() or not copies and words[3] != 'over':
                self.fail(line, 'expected: picture N FILE [over SPRITE N], or: picture N copy SPRITE N')
            if self.sprites is not None:
                theirs = self.sprites.get(source[0])
                if theirs is None or int(source[1]) >= theirs[2] or theirs[:2] != (width, height):
                    self.fail(line, f'the original has no picture {source[1]} of {source[0]} with {width} x {height} pixels')
        if not copies and png_size(self.file(line, words[2])) != (width, height) and width:
            self.fail(line, f'{words[2]} does not have {width} x {height} pixels')
        self.sprites_now[name] = (width, height, max(count, int(words[1]) + 1))

    def check(self):
        seen = set()
        self.sprites_now = dict(self.sprites or {})
        objects = set(self.objects or ())
        for kind, name, line, settings in self.entries:
            if (kind, name) in seen:
                self.fail(line, f'{kind} {name} stands here twice')
            seen.add((kind, name))
            if kind == 'file':
                self.file(line, name)
            given = {}
            for at, words in settings:
                if words[0] in given and words[0] not in ('picture', 'view'):
                    self.fail(at, f'{words[0]} stands here twice')
                given[words[0]] = words[1:]
            if kind == 'sprite' and self.sprites is None and 'size' not in given:
                self.sprites_now[name] = (0, 0, sys.maxsize)  # changes a sprite of the original, which is not here
            if kind == 'sprite' and name not in self.sprites_now:
                if not {'size', 'origin', 'box', 'picture'} <= set(given):
                    self.fail(line, 'a new sprite needs size, origin, box and at least one picture')
                self.sprites_now[name] = (int(given['size'][0]), int(given['size'][1]), 0)
            for at, words in settings:
                if kind == 'sprite' and words[0] == 'picture':
                    self.picture(at, name, words)
                elif words[0] in self.FORMS[kind]:
                    self.words(at, self.FORMS[kind][words[0]], words)
                else:
                    self.fail(at, f'a {kind} has no {words[0]}')
            if kind == 'sound' and 'file' not in given or kind == 'shader' and not {'vertex', 'fragment'} <= set(given):
                self.fail(line, f'{kind} {name} lacks a file')
            if kind == 'object':
                if self.sprites is not None and given.get('sprite', [name])[0] not in (name, *self.sprites_now):
                    self.fail(line, f'there is no sprite {given["sprite"][0]}')
                if self.objects is not None and 'parent' in given and given['parent'][0] not in objects:
                    self.fail(line, f'there is no object {given["parent"][0]} before this one')
                objects.add(name)
            if kind == 'room' and self.rooms is not None and name not in self.rooms:
                self.fail(line, f'the original has no room {name}')
        for path in sorted(self.folder.rglob('*')):
            name = path.relative_to(self.folder).as_posix()
            if path.suffix in ('.png', '.ogg', '.wav', '.vsh', '.fsh') and name not in self.files:
                raise Mistake(f'{path}: nothing in {self.path.name} uses this file')


def pack(checker, out):
    """A ZIP that is always the same for the same contents."""
    with zipfile.ZipFile(out, 'w') as archive:
        def add(name, data, method):
            info = zipfile.ZipInfo(name, (2000, 1, 1, 0, 0, 0))
            info.compress_type, info.external_attr, info.create_system = method, 0o644 << 16, 3
            archive.writestr(info, data)
        add('additions.txt', checker.path.read_bytes(), zipfile.ZIP_DEFLATED)
        for name, data in sorted(checker.files.items()):
            add(name, data, zipfile.ZIP_DEFLATED if name.endswith('sh') else zipfile.ZIP_STORED)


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
    except Mistake as mistake:
        sys.exit(str(mistake))
    pack(checker, words[1])
    kinds = [kind for kind, *_ in checker.entries]
    print(', '.join(f'{kinds.count(k)} {k}s' for k in KINDS if k in kinds) + f', {Path(words[1]).stat().st_size} bytes')


if __name__ == '__main__':
    main()
