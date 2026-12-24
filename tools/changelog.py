#!/usr/bin/env python3
"""The entries of the next release, one file for each pull request, as in Open Work Work.

changelog.py                          prints what the next release holds, by area
changelog.py check                    names every entry that CHANGELOG.md could not take as it is
changelog.py release 3.0.0-beta.2     moves all entries into CHANGELOG.md as "## 3.0.0-beta.2 (today)" and deletes their files
changelog.py notes 3.0.0-beta.2       prints a draft of docs/releases/v3.0.0-beta.2.md, the page that players read

An entry is written as CHANGELOG.md shows it: "- **A sentence in bold that stands for itself.** One or two more for players." More lines
of it begin with two spaces. It lies in changelog.d/AREA/TOPIC.md, and a file may hold several. If every pull request wrote into
CHANGELOG.md, each merge would put all others into a conflict."""
import datetime
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLACE = 'https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond'
UNRELEASED, HIGHLIGHTS, UNSORTED = '## Unreleased', 'Highlights', 'Unsorted'
VERSION = re.compile(r'\d+\.\d+\.\d+(-(beta|rc)\.\d+)?')
# The folder of an area and its heading, in the order of a release. changelog.d/README.md says what belongs where
AREAS = {
    'adventure': 'The adventure',
    'village': 'Rebel Village and its arcade',
    'looks': 'Looks and sound',
    'interface': 'Title, menus, map and status',
    'controls': 'Controls, touch and vibration',
    'platforms': 'Handhelds, PCs, phones and the browser',
    'updates': 'Installing and updates',
    'fixes': 'Fixes',
}
PICTURE = '<p align="center"><img src="../images/v{}/TODO.jpg" width="640" alt="TODO: what is really in it"></p>'


def files(root=ROOT):
    """Every file with entries, by area, then by name."""
    order = list(AREAS)
    found = [path for path in (root / 'changelog.d').rglob('*.md') if path.name != 'README.md']
    return sorted(found, key=lambda path: (order.index(area(path)) if area(path) in order else len(order), str(path)))


def area(path):
    return path.parent.name if path.parent.name != 'changelog.d' else ''


def problems(root=ROOT):
    for path in files(root):
        name = path.relative_to(root)
        if area(path) not in AREAS:
            yield f'{name}: lies in no area. They are {", ".join(AREAS)}'
        lines = path.read_text(encoding='utf-8').rstrip('\n').split('\n')
        if not lines[0].startswith('- **'):
            yield f'{name}: has to begin with "- **A sentence in bold.**"'
        for number, line in enumerate(lines, 1):
            if not line.startswith(('- **', '  ')):
                yield f'{name}:{number}: ' + ('an empty line inside of an entry' if not line else 'the next line of an entry begins with two spaces')
            elif line.startswith('- **') and not re.match(r'- \*\*[^*]+\*\*', line + ('**' if line.count('**') == 1 else '')):
                yield f'{name}:{number}: the first sentence is not in bold'


def section(text, version):
    """What stands in CHANGELOG.md below the heading of a version, or None."""
    found = re.search(rf'^## \[?{re.escape(version)}\]?[ (][^\n]*\n(.*?)(?=^## |\Z)', text, re.M | re.S)
    return found and found[1].strip()


def unreleased(root=ROOT):
    old = re.search(rf'^{UNRELEASED}\n(.*?)(?=^## |\Z)', (root / 'CHANGELOG.md').read_text(encoding='utf-8'), re.M | re.S)
    groups = {}
    for path in files(root):
        groups.setdefault(AREAS.get(area(path), UNSORTED), []).append(path.read_text(encoding='utf-8').strip('\n'))
    if old and old[1].strip():
        groups.setdefault(UNSORTED, []).append(old[1].strip())
    return '\n\n'.join(f'### {title}\n\n' + '\n'.join(groups[title]) for title in (*AREAS.values(), UNSORTED) if title in groups)


def release(version, root=ROOT, today=None):
    """Moves the entries into CHANGELOG.md. Gives how many files that were."""
    wrong = list(problems(root))
    if wrong:
        raise SystemExit('\n'.join(wrong))
    log, entries, gone = root / 'CHANGELOG.md', unreleased(root), files(root)
    text = log.read_text(encoding='utf-8')
    if not entries or section(text, version) is not None or text.count(f'\n{UNRELEASED}\n') != 1:
        raise SystemExit(f'nothing new, {version} is already there, or CHANGELOG.md has not exactly one "{UNRELEASED}"')
    head, rest = text.split(f'\n{UNRELEASED}\n')
    older = re.search(r'^## ', rest, re.M)
    text = f'{head}\n{UNRELEASED}\n\n## {version} ({today or datetime.date.today().isoformat()})\n\n{entries}\n' + ('\n' + rest[older.start():] if older else '')
    log.write_text(text, encoding='utf-8')
    for path in gone:
        path.unlink()
        if area(path) and not any(path.parent.iterdir()):
            path.parent.rmdir()
    return len(gone)


def entries_of(text):
    """The sentence in bold and the rest of each entry, each on one line."""
    joined = [' '.join(line.strip() for line in entry.split('\n')) for entry in re.findall(r'^- .*(?:\n  .*)*', text, re.M)]
    return [re.match(r'- \*\*(.+?)\*\*\s*(.*)', entry).groups() for entry in joined]


def notes(version, root=ROOT):
    """A draft of the page of a release, as docs/releases/overview.md wants it. What it cannot know is marked with TODO."""
    text = section((root / 'CHANGELOG.md').read_text(encoding='utf-8'), version)
    if text is None or f'### {HIGHLIGHTS}\n' not in text:
        raise SystemExit(f'CHANGELOG.md has no {version}, or no "### {HIGHLIGHTS}" in it yet: choose them first')
    news, *parts = re.split(r'^### (.+)\n', text, flags=re.M)
    parts = dict(zip(parts[::2], parts[1::2]))
    page = [f'# Dungeons of Infinity and Beyond {version}', PICTURE.format(version), '<h2 align="center">TODO: a title</h2>',
            f'<p align="center">{" ".join(news.split()) or "TODO: the news in one paragraph"}</p>',
            f'<p align="center">Report bugs and share ideas on <a href="{PLACE}/issues">GitHub</a>.</p>', '---', '## ✨ Highlights']
    for sentence, rest in entries_of(parts.pop(HIGHLIGHTS)):
        page += [f'### {sentence}', PICTURE.format(version), re.sub(r'\]\(docs/', '](../', rest)]
    fixes = parts.pop(AREAS['fixes'], '')
    if parts:
        page += ['## 🧭 Everything else', f'The [changelog]({PLACE}/blob/v{version}/CHANGELOG.md) has every entry in full.']
    for title, body in parts.items():
        lines = [f'- {sentence}' for sentence, _ in entries_of(body)]
        page.append(f'<details markdown>\n<summary><b>{title}</b> ({len(lines)})</summary>\n\n' + '\n'.join(lines) + '\n\n</details>')
    if fixes:
        page += ['## 🔧 Fixes', '\n'.join(f'- {sentence}' for sentence, _ in entries_of(fixes))]
    return '\n\n'.join(page) + '\n'


def main(words):
    if not words:
        print(unreleased())
    elif words == ['check']:
        wrong = list(problems())
        print('\n'.join(wrong) or f'{len(files())} files with entries, all right')
        return bool(wrong)
    elif len(words) == 2 and VERSION.fullmatch(words[1]) and words[0] == 'release':
        print(f'{release(words[1])} files are now in CHANGELOG.md. Choose the highlights, then: changelog.py notes {words[1]}')
    elif len(words) == 2 and VERSION.fullmatch(words[1]) and words[0] == 'notes':
        print(notes(words[1]), end='')
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
