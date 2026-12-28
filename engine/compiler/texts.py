#!/usr/bin/env python3
"""Makes the English words of the game a part of the program (docs/TEXT.md).

  texts.py FOLDER OUT      FOLDER is game/text/en

It writes texts.cpp, the table of all texts, language/keys.h, with which C++ code names them, and texts.json for the compiler of the scripts."""
import json
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).absolute().parents[1] / 'tools'))

import po  # noqa: E402
from cpp import KEYWORDS
from cpp import text as quote
from output import write

FIRST_VALUE = 'count'  # it picks the form of a text


def numbered(names, before):
    """The numbers of an earlier run stay, so that only those files are compiled again that a change concerns."""
    names = set(names)
    kept = [name if name in names else None for name in before]
    fresh = sorted(names - set(kept))
    places = [place for place, name in enumerate(kept) if name is None] + list(range(len(kept), len(kept) + len(fresh)))
    for place, name in zip(places, fresh):
        if place == len(kept):
            kept.append(name)
        else:
            kept[place] = name
    # Nothing is left out in between: the last ones move into the empty places
    while None in kept:
        last = kept.pop()
        if last is not None:
            kept[kept.index(None)] = last
    return {name: number for number, name in enumerate(kept)}


def number(entries, before=None):
    """What the compiler of the scripts has to know: {"texts": {key: names of its values}, "values": names of values}, both in the order of their numbers."""
    before = before or {}
    keys = numbered(entries, list(before.get('texts', {})))
    used = {key: sorted(set().union({FIRST_VALUE} if entry.plural is not None else (), *map(po.values, entry.english))) for key, entry in entries.items()}
    names = numbered(set().union(*used.values()) - {FIRST_VALUE}, [name for name in before.get('values', []) if name != FIRST_VALUE])
    values = [FIRST_VALUE, *sorted(names, key=names.get)]
    return {'texts': {key: used[key] for key in sorted(entries, key=keys.get)}, 'values': values}


def read(folder):
    return {entry.key: entry for entry in po.english(folder)}


def read_authors(path, keys):
    """The author's sentences, which stand in his data and not in our scripts: [(checksum, key)]. The file has one in a line, the key and the checksum."""
    found = []
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines() if path.exists() else [], 1):
        if not line.strip() or line.startswith('#'):
            continue
        key, checksum = line.split()
        if key not in keys:
            raise po.Mistake(f'{path}:{number}: game/text/en has no text {key}')
        found.append((int(checksum, 16), key))
    return sorted(found)


def make(folder, out):
    entries, known = read(folder), out / 'texts.json'
    numbers = number(entries, json.loads(known.read_text(encoding='utf-8')) if known.exists() else None)
    order, values = list(numbers['texts']), numbers['values']

    lines = ['// Made by compiler/texts.py of game/text/en', '#include "language/texts.h"', '', 'namespace beyond {', '', 'namespace {', '',
             'const EnglishText texts[] = {']
    for key in order:
        entry = entries[key]
        lines.append(f'    {{{quote(key)}, {quote(entry.source)}, {quote(entry.plural) if entry.plural is not None else "nullptr"}}},')
    authors = read_authors(folder.parent / 'authors.txt', entries)
    places = {key: place for place, key in enumerate(order)}
    lines += ['};', f'const char* const values[] = {{{", ".join(map(quote, values))}}};',
              *(['const AuthorsText authors[] = {', *(f'    {{0x{checksum:016X}, {places[key]}}},' for checksum, key in authors), '};'] if authors else
                ['const AuthorsText* const authors = nullptr;']), '', '}  // namespace', '',
              f'const EnglishTexts kEnglish = {{texts, {len(order)}, values, {len(values)}, authors, {len(authors)}}};', '', '}  // namespace beyond', '']
    write(out / 'texts.cpp', '\n'.join(lines))

    lines = ['// Made by compiler/texts.py of game/text/en: the numbers of the texts and of the names of their values', '#pragma once', '',
             'namespace beyond {', '', 'namespace text {']
    lines += [f'constexpr int {key.replace(".", "_")} = {place};' for place, key in enumerate(order)]
    lines += ['}  // namespace text', '', 'namespace value {', *(f'constexpr int {name}{"_" * (name in KEYWORDS)} = {place};' for place, name in enumerate(values)),
              '}  // namespace value', '', '}  // namespace beyond', '']
    (out / 'language').mkdir(exist_ok=True)
    write(out / 'language/keys.h', '\n'.join(lines))
    write(known, json.dumps(numbers, indent=0, ensure_ascii=False))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    try:
        make(Path(sys.argv[1]), out)
    except po.Mistake as mistake:
        sys.exit(f'{mistake}'.replace(': ', ': error: ', 1))


if __name__ == '__main__':
    main()
