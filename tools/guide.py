#!/usr/bin/env python3
"""Shows only the parts of the documents that a task needs.

  tools/guide.py                  all keys
  tools/guide.py water cost       these sections
  tools/guide.py find pot shadow  every section of every document that has all of these words, and whether the engine has such a function

The keys are the headings of docs/GUIDE.md and docs/DIRECTION.md, a key is the first word of its heading."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WITH_KEYS = ('docs/GUIDE.md', 'docs/DIRECTION.md')
LIBRARY = 'engine/compiler/library.txt'
MOST = 25  # lines that `find` shows


def documents():
    folders = [ROOT / 'docs', ROOT / 'engine/docs', ROOT / '.claude/skills']
    return [ROOT / 'AGENTS.md', ROOT / 'README.md', ROOT / 'engine/README.md', ROOT / 'game/README.md', *(path for folder in folders for path in sorted(folder.rglob('*.md')))]


def sections(path, level='##'):
    """(line, heading, text) of every section of a document. What stands before the first one has the heading of the document."""
    found = []
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        if not found or re.match(rf'#{{2,{len(level)}}} ', line):
            found.append((number, line.lstrip('# '), []))
        else:
            found[-1][2].append(line)
    return [(number, heading, '\n'.join(text).strip()) for number, heading, text in found]


def key_of(heading):
    return re.match(r'[\w-]+', heading.lower())[0]


def keys():
    """Every key with its document, its heading and its text."""
    return {key_of(heading): (name, heading, text) for name in WITH_KEYS for _, heading, text in sections(ROOT / name)[1:]}


def checks():
    """The table of docs/GUIDE.md that says what a change needs: (patterns of files, names of checks, what somebody has to look at)."""
    rows = []
    for line in keys()['checks'][2].splitlines():
        cells = [cell.strip() for cell in line.strip()[1:-1].split('|')]  # the last one may be empty
        if len(cells) == 3 and cells[0].startswith('`'):
            rows.append((re.findall(r'`([^`]+)`', cells[0]), re.findall(r'`([^`]+)`', cells[1]), cells[2]))
    return rows


def functions():
    """Every function of GameMaker that the engine has, with its numbers of arguments, and the line of the list that has it."""
    lines = (ROOT / LIBRARY).read_text(encoding='utf-8').splitlines()
    return {name: (f'{name}/{count}', number) for number, line in enumerate(lines, 1) for name, count in re.findall(r'\b(\w+)/([\d-]+)', line)}


def find(words):
    known = functions()
    found = [(10 ** 6, f'{LIBRARY}:{known[word][1]}  the engine has {known[word][0]}') for word in words if word in known and len(words) == 1]
    for path in documents():
        for number, heading, text in sections(path, '###'):
            count = [(heading + '\n' + text).lower().count(word.lower()) for word in words]
            if all(count):
                found.append((min(count), f'{path.relative_to(ROOT)}:{number}  {heading}'))
    return [line for _, line in sorted(found, key=lambda pair: -pair[0])]


def main(words):
    if words[:1] == ['find'] and words[1:]:
        found = find(words[1:])
        print(*found[:MOST], sep='\n')
        if len(found) > MOST:
            print(f'{len(found) - MOST} more, add a word')
        return 0 if found else 'No section has all of these words.'
    known = keys()
    wrong = [word for word in words if word not in known]
    if not words or wrong:
        print(__doc__.strip())
        for name in WITH_KEYS:
            print(f'\n{name}')
            print(*(f'  {key:12} {heading}' for key, (document, heading, _) in known.items() if document == name), sep='\n')
        return f'\nThere is no {", ".join(wrong)}.' if wrong and wrong != ['--help'] else 0
    print(*(f'## {known[word][1]}\n\n{known[word][2]}\n' for word in dict.fromkeys(words)), sep='\n')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
