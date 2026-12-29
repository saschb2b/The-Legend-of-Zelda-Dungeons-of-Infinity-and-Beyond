#!/usr/bin/env python3
"""Reads the text of a pull request and says what is still missing, with lines to copy. docs/PULL-REQUESTS.md has the shape that it asks for.

check_pr_description.py DRAFT.md --title "What a player notices"    before the request is opened. DRAFT.md can be - for the standard input. What the
                                                                   branch has changed beside origin/main says what kind of proof it needs, --base
                                                                   COMMIT compares with another state
check_pr_description.py --pull 60                                   a request that is on GitHub, read with gh, for whoever reviews it

It only tells whoever has started it and writes nothing to GitHub: people answer people here. The answer is 0 if nothing is missing and 1 if something
is, advice does not count. The text may come from a stranger with bad intentions, so nothing of it is ever run and every search in it has an end."""
import argparse
import fnmatch
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import NamedTuple

OURS = 'saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond'
OWN = ("This is my own work. Nothing in it is generated art, comes from another player or editor for GameMaker games, from a decompiled game, "
       "or from Nintendo's files.")
TERMS = ("It comes under this project's licence, the GPL-3.0, so everybody may use and change it. The owner of the project may also publish it under other terms, "
         "for example to use a library that does not allow the GPL.")
TITLE = 80  # letters
FIRST = 10, 50  # words before the first heading
WHOLE = 220, 300  # words: what is good to read, and what is too much
PARAGRAPH = 60
POINTS = 6
# What a player sees. The rest needs no picture
SEEN = ('engine/view/*', 'engine/draw/*', 'game/shaders/*', 'game/objects/*', 'game/scripts/Nova*', 'game/pictures/*', 'game/buttons/*', 'game/touch/*', 'web/*')
TEXTS = ('*.md', 'docs/*', 'game/text/*', 'LICENSE', '.github/ISSUE_TEMPLATE/*')  # who only corrects or translates these needs no proof
RULES = ('engine/tests/rules/*',)  # every number of the game stands there

# The + behind a number takes nothing back: that keeps long rows of the same signs from taking minutes
PICTURE = re.compile(r'!\[[^\]\n]{0,300}+\]\(\s{0,9}+<?([^)\s>]{1,2000}+)[^)\n]{0,300}+\)'
                     r'|<(?:img|video|source)\b[^<>]{0,1500}?\bsrc\s{0,9}+=\s{0,9}+["\']?([^"\'\s<>]{1,2000}+)[^<>]{0,1500}+>?'
                     r'|(https://github\.com/user-attachments/assets/[\w-]{1,100})', re.I)
ATTACHED = re.compile(r'https://github\.com/user-attachments/assets/[\w-]+$')
PINNED = re.compile(r'https://(?:raw\.githubusercontent\.com/([\w.-]+)/[\w.-]+|github\.com/([\w.-]+)/[\w.-]+/raw)/[0-9a-f]{40}/\S')
IN_A_BRANCH = re.compile(r'https://(?:raw\.githubusercontent\.com|github\.com)/[\w.-]+/[\w.-]+/')
SEVERAL = re.compile(r'\b(?:fix(?:es|ed)?|close[sd]?|resolve[sd]?):? {1,3}#(\d{1,9})((?:(?:,| and| &|, and) {1,3}#\d{1,9})+)', re.I)
POINT = re.compile(r' {0,3}(?:[-*+]|\d{1,3}[.)]) +(?=\S)')
TICK = re.compile(r'\s{0,9}[-*+] +\[([ xX])\] +(?=\S)')


class Request(NamedTuple):
    title: 'str | None'  # None if nobody has said it yet
    text: str
    files: 'list[str]' = []
    writer: str = ''  # their name on GitHub, if it is known
    branch: str = ''
    fork: bool = False


class Point(NamedTuple):
    """Something that is missing: what it is, what to do, and lines to copy. Whoever fills them in replaces every …"""
    what: str
    how: str
    lines: str = ''


def read(text):
    """Every line that one sees, and whether it stands in a block of code. What is in comments is gone."""
    found, fence, hidden = [], '', False
    for line in text.replace('\r\n', '\n').split('\n'):
        if fence:
            if line.strip().startswith(fence) and not line.strip().strip(fence[0]):
                fence = ''
            else:
                found.append((line, True))
            continue
        seen = ''
        while line:
            if hidden:
                _, end, line = line.partition('-->')
                hidden = not end
            else:
                before, begin, line = line.partition('<!--')
                seen, hidden = seen + before, bool(begin)
        begin = re.match(r' {0,3}(`{3,}(?=[^`]*$)|~{3,})', seen)
        if begin:
            fence = begin[1]
        else:
            found.append((seen, False))
    return found


def heading(line):
    """(level, name in small letters) of a heading, otherwise nothing."""
    bare = line.lstrip('#')
    level = len(line) - len(bare)
    return (level, bare.strip().rstrip('#: ').lower()) if 0 < level < 7 and bare[:1] in (' ', '\t') else None


def sections(lines):
    """The lines before the first heading, and those of every section with what stands below smaller headings in it."""
    heads = [(at, *head) for at, (line, is_code) in enumerate(lines) if not is_code and (head := heading(line))]
    found = {}
    for number, (at, level, name) in enumerate(heads):
        end = next((after for after, other, _ in heads[number + 1:] if other <= level), len(lines))
        found.setdefault(name, lines[at + 1:end])
    return lines[:heads[0][0]] if heads else lines, found


def is_table_rule(line):
    return '-' in line and '|' in line and not line.strip(' \t|:-')


def is_promise(line):
    return any(promise[:20].lower() in line.lower().replace('’', "'") for promise in (OWN, TERMS))


def prose(lines):
    """What somebody has to read, as text: no code, no addresses, no pictures and the rows that have nothing else, and not the sentences that everybody signs."""
    kept = []
    for line, is_code in lines:
        bare = PICTURE.sub(' ', line)
        if not is_code and not is_table_rule(line) and not is_promise(line) and (bare == line or bare.strip(' \t|')):
            bare = re.sub(r'\[([^\]\n]{0,300})\]\([^)\n]{0,2000}\)', r'\1', bare)
            kept.append(re.sub(r'https?://\S+|<[^>]{0,300}>', ' ', re.sub(r'`[^`]{1,300}`', ' code ', bare)))
        else:
            kept.append('')
    return kept


def count(lines):
    return len(re.findall(r"\w+(?:['’-]\w+)*", '\n'.join(prose(lines))))


def behind(lines, label):
    """What stands behind "**Label:**", '' if nothing does, None if it is nowhere."""
    found = None
    for line, is_code in lines:
        match = not is_code and re.match(r'[\s>*_+-]{0,12}' + re.escape(label) + r'[\s*_]{0,9}:[\s*_]{0,9}(.*)', line, re.I)
        if match:
            found = match[1].strip(' .…') and match[1].strip() or found or ''
    return found


def seen_in(lines):
    """The addresses of all pictures and films."""
    return [next(filter(None, found)) for found in PICTURE.findall('\n'.join(line for line, is_code in lines if not is_code))]


def quote(text, most=70):
    """Words of the writer, so that they stay words wherever our answer is copied to."""
    text = ' '.join(re.sub(r'[`\x00-\x1f]', ' ', text).split())
    return f'`{text[:most]}{"…" if len(text) > most else ""}`'


def matching(files, patterns):
    return [name for name in files if any(fnmatch.fnmatchcase(name, pattern) for pattern in patterns)]


def seen_by_players(files):
    return [name for name in matching(files, SEEN) if not name.endswith('.md')]


def has_table(lines):
    """Whether there is a table with something in it, below its head."""
    rows = [line for line, is_code in lines if not is_code]
    return any(is_table_rule(rule) and '|' in row and re.search(r'\w', row) for rule, row in zip(rows, rows[1:]))


def about_pictures(request, lines):
    """What is wrong with the addresses of pictures. A stranger has never heard of pr-media, so they hear of the way that always works."""
    known = {OURS.split('/')[0].lower(), request.writer.lower()} - {''}
    wrong = {}
    for address in seen_in(lines):
        pinned = PINNED.match(address)
        if ATTACHED.match(address) or pinned and (not request.writer or (pinned[1] or pinned[2]).lower() in known):
            continue
        if not re.match('https?://', address, re.I):
            why = 'lies on your computer, so nobody else can see it'
        elif pinned:
            why = 'is in the repository of somebody else, who can take it away'
        elif IN_A_BRANCH.match(address):
            why = "follows a branch, so it can change or vanish. An address with the commit's whole number instead of the branch's name stays"
        else:
            why = 'is on another server, where it can vanish'
        wrong.setdefault(why, address)
    if wrong:
        yield Point('Pictures that stay', ' '.join(f'{quote(address)} {why}.' for why, address in wrong.items())
                    + ' The easiest way: open the text on GitHub and drag the file of the picture into it. GitHub keeps it and writes its address for you.')


def about_proof(request, part):
    everything, seen = read(request.text), seen_by_players(request.files)
    if part and seen_in(part) or request.files and len(matching(request.files, TEXTS)) == len(request.files):
        return
    if part is None and seen_in(everything):
        yield Point('Proof', 'Your pictures belong under a heading of their own, so that everybody finds them at once.', '## Proof')
    elif seen and not behind(everything, 'Looks the same'):
        names = ', '.join(quote(name) for name in seen[:3]) + (f' and {len(seen) - 3} more' if len(seen) > 3 else '')
        yield Point('Proof', f'You have changed something that players see ({names}). Show it with whole pictures of the game, before and after, or with a film of '
                    'what moves. A table of words does not show it. `python3 tools/beyond.py shot village --at 6:2 --before` takes both and lays them beside each '
                    'other in `build/pairs/village.png`; drag that file into the text on GitHub. Does everything look as before, because it is only faster or safer '
                    'now? Then write `**Looks the same:**` and why, and show the numbers or the lines of a test.',
                    '## Proof\n\nWhich floor and room, and what to look at: …\n\n| Before | After |\n| --- | --- |\n| … | … |')
    elif not has_table(part or []) and not any(is_code and line.strip(' .…') for line, is_code in part or []):
        yield Point('Proof', 'Something that shows it works: numbers in a table for speed and memory, or three to five lines of what a test says, before and after.',
                    '## Proof\n\n```text\n…\n```')


def about_promises(text):
    """The two sentences at the end, ticked and in their own words. Without them we may not take what stands above."""
    flat = ' '.join(re.sub(r'[*_]', '', text.replace('’', "'")).split()).lower()
    for what, promise, why in (('Your own work', OWN, 'We can only take what is yours to give.'),
                               ('The licence', TERMS, 'Whatever goes into the game has to be free for everybody, and CONTRIBUTING.md says why the owner needs the second half.')):
        if f'[x] {promise.lower()}' in flat:
            continue
        if f'[ ] {promise.lower()}' in flat:
            how = 'This line has a box that nobody has ticked. Read it, and click on the box, or put an x between its brackets.'
        else:
            how = 'Is this sentence true for all of it? Then put it at the end, ticked and with these words.'
        yield Point(what, f'{why} {how} If it is not true for a part, say for which one, and we look for a way together.', f'- [x] {promise}')


def check(request):
    """(what is missing, advice) as lists of Point. A release tells of everything since the one before: it may be long, and others have signed for their work."""
    missing, advice = [], []
    lines = read(request.text)
    first, parts = sections(lines)
    is_release = request.branch.startswith(('release/', 'release-')) and not request.fork

    if request.title is not None and not is_release:
        letters = len(request.title.strip())
        if not letters or letters > TITLE:
            missing.append(Point('A short title', f'It has {letters} letters, and at most {TITLE} fit into a list. Say in a few words what a player notices, for example '
                                 '"The lantern stays lit in a doorway".'))
        elif re.match(r'\w{2,12}(\([^)]{0,40}\))?!?: ', request.title) and request.title.split(':')[0].split('(')[0].rstrip('!').lower() in (
                'feat', 'fix', 'chore', 'docs', 'refactor', 'test', 'tests', 'perf', 'build', 'ci', 'style'):
            advice.append(Point('The title', f'It can begin with what a player notices. {quote(request.title.split(":")[0] + ":")} says nothing to them.'))

    words = count(first)
    if not words:
        missing.append(Point('The first lines', 'Before the first heading, say in one or two sentences what was wrong or missing, and what a player sees now. For example: '
                             '"The lantern went out in every doorway, so the next room was dark for a second. It stays lit now." If there is an issue about it, '
                             '`Fixes #` with its number closes it.', '…'))
    elif words > FIRST[1] and not is_release:
        missing.append(Point('Shorter first lines', f'Before the first heading stand {words} words, and at most {FIRST[1]} belong there: what was wrong or missing, and what a '
                             'player sees now. The rest fits under `## What changed`.'))
    elif words < FIRST[0]:
        advice.append(Point('The first lines', 'They can say both: what was wrong or missing, and what a player sees now.'))

    points = [line[match.end():] for line, is_code in parts.get('what changed', []) if not is_code and (match := POINT.match(line)) and not TICK.match(line)]
    points = [point for point in points if re.search(r'\w', point)]
    if not points or not any(point.startswith(('**', '__')) for point in points):
        missing.append(Point('What changed', 'A list of two to six points under this heading, one is enough for something small. Each begins in bold with what a player notices.',
                             '## What changed\n\n- **…:** …\n- **…:** …'))
    elif len(points) > POINTS and not is_release:
        advice.append(Point('What changed', f'These are {len(points)} points. At most {POINTS} are easier to read: put together what belongs together.'))

    missing += about_proof(request, parts.get('proof'))
    missing += about_pictures(request, lines)

    if not any((tick := not is_code and TICK.match(line)) and tick[1] != ' ' and not is_promise(line) and re.search(r'\w', line[tick.end():])
               and not line.rstrip().endswith('…') for line, is_code in parts.get('checked', [])):
        missing.append(Point('Checked', 'What you have run or tried yourself, each in a ticked line with what came out. Only what really ran: "I looked at floor 6 on my '
                             'phone" is a good line, too.', '## Checked\n\n- [x] `python3 tools/beyond.py check`: …'))
    if not behind(lines, 'Adventures and saves'):
        missing.append(Point('Adventures and saves', 'One line that says what happens to the adventures and saves that players have already. In most cases it is this one.',
                             '**Adventures and saves:** unchanged.'))
    if not behind(lines, 'Open'):
        advice.append(Point('Open', 'A line `**Open:**` says what is left, or what you could not try, a real handheld for example.'))
    if matching(request.files, RULES) and 'decision for the owner' not in parts:
        advice.append(Point('Rules', 'You have changed the list of the game\'s numbers. If a rule, the balance or the controls change, ask for it under '
                            '`## Decision for the owner`.'))
    if not is_release:
        missing = [*about_promises(request.text), *missing]  # the first thing that whoever reviews it looks at

    for match in SEVERAL.finditer('\n'.join(line for line, is_code in lines if not is_code)):
        numbers = [match[1], *re.findall(r'\d+', match[2])]
        missing.append(Point('The issues that this closes', f'GitHub only closes the first one of {quote(match[0])}. Each number needs the word in front of it.',
                             ', '.join(f'{"Fixes" if at == 0 else "fixes"} #{number}' for at, number in enumerate(numbers))))

    words = count(lines)
    if words > WHOLE[1] and not is_release:
        missing.append(Point('Fewer words', f'The text has {words} words, and nobody reads more than {WHOLE[1]} before the pictures. How it works inside belongs into the '
                             'commits and the documents: link to them.'))
    elif words > WHOLE[0] and not is_release:
        advice.append(Point('Words', f'The text has {words} of them. Up to {WHOLE[0]} read well.'))
    if not is_release:
        paragraphs = '\n'.join('' if re.match(r'\s{0,9}([-*+#|>]|\d+[.)])', line) else line for line in prose(lines)).split('\n\n')
        longest = max((len(paragraph.split()) for paragraph in paragraphs), default=0)
        if longest > PARAGRAPH:
            advice.append(Point('A long paragraph', f'One has {longest} words. Two short ones, or points, are easier to read.'))
    return missing, advice


def said(*command):
    """What a program answers, nothing if it cannot."""
    done = subprocess.run(command, capture_output=True, text=True)
    return done.stdout if done.returncode == 0 else ''


def asked(given):
    """The request that these words of the command line mean."""
    if given.pull:
        address = f'repos/{OURS}/pulls/{given.pull}'
        pull, files = said('gh', 'api', address), said('gh', 'api', '--paginate', f'{address}/files?per_page=100', '--jq', '.[].filename')
        if not pull:
            raise SystemExit(f'gh cannot read the pull request {given.pull}. Try `gh auth status`.')
        pull = json.loads(pull)
        fork = (pull['head'].get('repo') or {}).get('full_name') != OURS  # a fork that is gone has none
        return Request(pull['title'], pull['body'] or '', files.splitlines(), pull['user']['login'], pull['head']['ref'], fork)
    text = sys.stdin.read() if given.draft == '-' else Path(given.draft).read_text(encoding='utf-8')
    return Request(given.title, text, said('git', 'diff', '--name-only', f'{given.base}...HEAD').splitlines(), branch=said('git', 'branch', '--show-current').strip())


def main(words):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('draft', nargs='?')
    parser.add_argument('--title')
    parser.add_argument('--base', default='origin/main')
    parser.add_argument('--pull', type=int, metavar='NUMBER')
    given = parser.parse_args(words)
    if bool(given.draft) == bool(given.pull):
        parser.error('either DRAFT.md or --pull NUMBER')
    request = asked(given)
    missing, advice = check(request)
    for point in missing:
        print(f'MISSING  {point.what}. {point.how}', *(f'         | {line}' for line in point.lines.split('\n') if point.lines), sep='\n')
    for point in advice:
        print(f'advice   {point.what}. {point.how}')
    lines = read(request.text)
    print(f'{len(missing)} missing, {len(advice)} advice. {count(sections(lines)[0])} words before the first heading, {count(lines)} in all.'
          + (' docs/PULL-REQUESTS.md has an example.' if missing else ''))
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
