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
ENTRY = r'^- .*(?:\n  .*)*'


def files(root=ROOT):
    """Every file with entries, by area, then by name."""
    order = list(AREAS)
    found = [path for path in (root / 'changelog.d').rglob('*.md') if path.name != 'README.md']
    return sorted(found, key=lambda path: (order.index(area(path)) if area(path) in order else len(order), str(path)))


def area(path):
    return path.parent.name if path.parent.name != 'changelog.d' else ''


def problems(root=ROOT):
    log = root / 'CHANGELOG.md'
    told = {*re.findall(ENTRY, log.read_text(encoding='utf-8'), re.M)} if log.exists() else ()
    for path in files(root):
        name = path.relative_to(root)
        if area(path) not in AREAS:
            yield f'{name}: lies in no area. They are {", ".join(AREAS)}'
        words = path.read_text(encoding='utf-8')
        for entry in (entry for entry in re.findall(ENTRY, words, re.M) if entry in told):
            yield f'{name}: a version has told this already, it is in CHANGELOG.md: {entry.partition(chr(10))[0]}'
        lines = words.rstrip('\n').split('\n')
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
    joined = [' '.join(line.strip() for line in entry.split('\n')) for entry in re.findall(ENTRY, text, re.M)]
    return [re.match(r'- \*\*(.+?)\*\*\s*(.*)', entry).groups() for entry in joined]


def choose(version, news, highlights, root=ROOT):
    """Puts the news below the heading of a version, and the entries of its highlights above all others. A highlight is a list of how its entries begin: one may stand
    for several about the same thing, and nothing is said twice."""
    log = root / 'CHANGELOG.md'
    text = log.read_text(encoding='utf-8')
    old, chosen = section(text, version), []
    areas = [(title, re.findall(ENTRY, body, re.M)) for title, body in zip(*[iter(re.split(r'^### (.+)\n', old, flags=re.M)[1:])] * 2)]
    for lead in (lead for leads in highlights for lead in leads):
        found = next(((entries, entry) for _, entries in areas for entry in entries if entries_of(entry)[0][0].startswith(lead)), None)
        if not found:
            raise SystemExit(f'no entry of {version} begins with "{lead}"')
        found[0].remove(found[1])
        chosen.append(found[1])
    parts = [f'### {title}\n\n' + '\n'.join(entries) for title, entries in [(HIGHLIGHTS, chosen), *areas] if entries]
    log.write_text(text.replace(old, '\n\n'.join([news, *parts]), 1), encoding='utf-8')


def counted(page):
    """A page whose lists say how many entries they really have, whatever somebody has made a highlight since"""
    return re.sub(r'(<summary><b>[^<]*</b> \()\d+(\)</summary>)(.*?)(?=</details>)', lambda found: f'{found[1]}{len(re.findall("^- ", found[3], re.M))}{found[2]}{found[3]}', page, flags=re.S)


def notes(version, root=ROOT):
    """A draft of the page of a release that is in CHANGELOG.md."""
    text = section((root / 'CHANGELOG.md').read_text(encoding='utf-8'), version)
    if text is None or f'### {HIGHLIGHTS}\n' not in text:
        raise SystemExit(f'CHANGELOG.md has no {version}, or no "### {HIGHLIGHTS}" in it yet: choose them first')
    return draft(version, text)


def draft(version, text, before=''):
    """A draft of the page of a release out of its entries, as docs/releases/overview.md wants it. What it cannot know is marked with TODO. BEFORE is the page of the
    one before: a pre-release says in the same places that it is one, and what is not in it yet."""
    news, *parts = re.split(r'^### (.+)\n', text, flags=re.M)
    parts = dict(zip(parts[::2], parts[1::2]))
    says = re.findall(r'^<p align="center">(?!<img)(.*)</p>$', before.partition('\n---\n')[0], re.M)[1:-1]  # between the news and where mistakes go
    listed = lambda body: [f'- {sentence}{"." * (sentence[-1] not in ".!?")}' for sentence, _ in entries_of(body)]  # in its entry a sentence may go on behind what is bold
    page = [f'# Dungeons of Infinity and Beyond {version}', PICTURE.format(version), '<h2 align="center">TODO: a title</h2>',
            f'<p align="center">{" ".join(news.split()) or "TODO: the news in one paragraph"}</p>', *(f'<p align="center">TODO, is this right now? {words}</p>' for words in says),
            f'<p align="center">Report bugs and share ideas on <a href="{PLACE}/issues">GitHub</a>.</p>', '---', '## ✨ Highlights']
    for sentence, rest in entries_of(parts.pop(HIGHLIGHTS, '')) or [('TODO: the sentence of an entry from below', 'TODO: its text')]:
        page += [f'### {sentence}', PICTURE.format(version), re.sub(r'\]\(docs/', '](../', rest)]
    fixes = parts.pop(AREAS['fixes'], '')
    if parts:
        page += ['## 🧭 Everything else', f'The [changelog]({PLACE}/blob/v{version}/CHANGELOG.md) has every entry in full.']
    for title, body in parts.items():
        lines = listed(body)
        page.append(f'<details markdown>\n<summary><b>{title}</b> ({len(lines)})</summary>\n\n' + '\n'.join(lines) + '\n\n</details>')
    if fixes:
        page += ['## 🔧 Fixes', '\n'.join(listed(fixes))]
    if '\n## 🚧' in before:
        page.append('## 🚧' + before.partition('\n## 🚧')[2].partition('\n## ')[0].rstrip('\n').replace('\n\n', '\n\nTODO, is this right now?\n\n', 1))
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
