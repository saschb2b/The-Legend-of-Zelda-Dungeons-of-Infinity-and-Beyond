"""The folder of a version, .build/release/VERSION, for tools/release.py: its plan and its page, what they still lack, and what of a state may not be meant for
everybody."""
import contextlib
import functools
import getpass
import io
import json
import re
import socket
import subprocess
import tarfile
import tempfile
import tomllib
from pathlib import Path

import changelog
import changes
import release_notes
import shared
import workflows
from shared import ROOT, Problem, near

# What everybody could read and should not. .build/release/words.txt may have more of these, one in each line, that nobody should read here either
PRIVATE = [r'/home/\w', r'/Users/\w', r'\b(192\.168|10\.\d+)\.\d+\.\d+', r'[\w.+-]+@(?!example\.)[\w-]+\.(com|de|net|org)\b', 'BEGIN [A-Z ]*PRIVATE KEY',
           r'(password|secret|token|api.?key)["\']?\s*[=:]\s*["\']\w']
PLAN = '''# What is particular to {version}. TODO marks what somebody has to write, and `python3 tools/beyond.py release plan {version}` says what is missing.
before = "{before}"
overview = "TODO: what is new, in one line like those of the others"  # for docs/releases/overview.md

# A highlight of page.md is the sentence of an entry in changelog.d. If it has other words or stands for several entries, this says how these begin.
[highlights]
# "Shutters fall, and locks break off." = ["A shutter that closes behind Link", "The lock of a door"]

# A picture is a `shot` or a `tour` with the options of tools/beyond.py, or a command to `run`, and the `file` that this leaves. A shot has the best quality,
# 1280x960 and an ordinary day in May if it says nothing else. The page shows it as ../images/v{version}/NAME.jpg, `width` wide (1280 if left out). The pull
# request `shows` it with these words, and with `pair = true` it has the version before beside it there.
# [picture.chest]
# shot = '--at 12:41 --do "202 safe" --shots 262'
# file = "shot_262.png"
# shows = "A large chest has an inside"
#
# What one only sees in motion has `seconds`. It becomes NAME.webp, a film without sound that begins again and again, and the page shows that. `from` is the
# second of its `file` with which it begins. It has 640 pixels across and a `quality` of 60 if nothing else is said, and at most 1 MB.
# [picture.flames]
# shot = '--at 3:7 --film 240:450'
# file = "film.mp4"
# from = 0.5
# seconds = 3
# shows = "Fire moves"

# The commits. Each takes what those above it have left of its files, and the last one all others. One whose files have not changed needs no words.
{commits}
[request]  # the words of the pull request, below the highlights
why = ""
checked = """
- [x] TODO: what really ran on this state, and what came of it"""
saves = "TODO: what happens to the adventures and saves of older versions. Mostly it is unchanged."
open = "TODO: what could not be tried, and what is left"
'''
LARGEST = 1_000_000  # bytes of a film. A page has several of them, and a phone loads them all
AREAS = ('engine/system engine/app engine/library engine/draw engine/world engine/core engine/compiler engine/sound engine/script engine/data engine/android',
         'engine/view engine/catalogue engine/CMakeLists.txt', 'game', 'engine/tests engine/tools', 'platforms tests .github tools', '.')


def git(*words, tree=None, **settings):
    """What git answers. shared.git says nothing if it cannot, but here that must not go on."""
    done = subprocess.run(['git', '-C', str(tree or ROOT), *map(str, words)], capture_output=True, text=True, **settings)
    if done.returncode:
        raise Problem(f'git {words[0]}: {(done.stderr or done.stdout).strip()}')
    return done.stdout.strip()


def holds(*words, tree=None):
    """Whether git says yes"""
    return subprocess.run(['git', '-C', str(tree or ROOT), *map(str, words)], capture_output=True).returncode == 0


def differ(old, new, tree=None):
    """The files that are not the same in two states"""
    return [name for name in git('diff', '--name-only', '--no-renames', '-z', old, new, tree=tree).split('\0') if name]


def text(path):
    return path.read_text(encoding='utf-8')


def file_of(name, what):
    """What becomes of a picture of the plan on the page"""
    return f'{name}.webp' if 'seconds' in what else f'{name}.jpg'


class Release:
    """A version, its folder, and where everything lies that its steps need."""

    def __init__(self, given):
        if not changelog.VERSION.fullmatch(given.version):
            raise Problem(f'A version is a number like 3.0.0 or 3.0.0-beta.6, not "{given.version}".')
        self.given, self.version, self.tag, self.branch = given, given.version, f'v{given.version}', f'release/{given.version}'
        self.all = shared.shared().parent / 'release'
        self.place = self.all / self.version
        self.files, self.tree, self.is_pre, self.next = self.place / 'files', self.place / 'tree', '-' in self.version, ''
        self.media, self.saves, self.switch = (Path(named or usual).resolve() for named, usual in (
            (given.media, self.all.parent / 'pr-media'), (given.saves, self.place / 'saves'), (given.switch, self.all / 'switch')))
        self.state = git('rev-parse', '--verify', f'{given.state or "HEAD"}^{{commit}}')

    def read(self, name):
        if not (self.place / name).exists():
            raise Problem(f'There is no {near(self.place / name)}. `release plan {self.version}` makes it.')
        return text(self.place / name)

    @functools.cached_property
    def page(self):
        return changelog.counted(self.read('page.md'))

    @functools.cached_property
    def plan(self):
        try:
            return tomllib.loads(self.read('plan.toml'))
        except tomllib.TOMLDecodeError as problem:
            raise Problem(f'{near(self.place / "plan.toml")} cannot be read: {problem}') from None

    @property
    def leads(self):
        """The highlights of the page, and for each of them how the entries begin that it stands for"""
        found = re.findall(r'^### (.+)$', self.page.partition('\n## ✨')[2].partition('\n## ')[0], re.M)
        return {sentence: self.plan.get('highlights', {}).get(sentence, [sentence]) for sentence in found}

    @property
    def shown(self):
        """The files that the page shows"""
        return dict.fromkeys(re.findall(rf'images/{re.escape(self.tag)}/([\w-]+\.(?:jpg|webp))', self.page))

    @property
    def pairs(self):
        """The files that show the version before and this one beside each other, in the pull request"""
        return [f'{name}-{when}.webp' for name, what in self.plan.get('picture', {}).items() if what.get('pair') for when in ('before', 'after')]

    def notes(self, **new):
        """What one step tells the ones after it"""
        file = self.place / 'notes.json'
        known = (json.loads(text(file)) if file.exists() else {}) | new
        if new:
            shared.note_down(file, json.dumps(known, indent=1))
        return known

    def files_before(self):
        """The files of the version before. They come from GitHub if they are not here."""
        before = self.plan['before']
        folder = Path(self.given.before).resolve() if self.given.before else self.all / before / 'files'
        if not folder.is_dir():
            workflows.fetched(folder, 'release', 'download', f'v{before}')
        return folder


@contextlib.contextmanager
def words_of(commit):
    """A folder with the entries, the changelog and the pages of that commit"""
    with tempfile.TemporaryDirectory() as folder:
        packed = subprocess.run(['git', '-C', str(ROOT), 'archive', commit, 'CHANGELOG.md', 'changelog.d', 'docs/releases'], capture_output=True)
        if packed.returncode:
            raise Problem(packed.stderr.decode().strip())
        with tarfile.open(fileobj=io.BytesIO(packed.stdout)) as archive:
            archive.extractall(folder, filter='data')
        yield Path(folder)


def as_published(it, commit):
    """The title and the text of the release from its page as that commit has it, with the addresses at the tag"""
    with words_of(commit) as root:
        title = re.search(r'<h2[^>]*>(.*?)</h2>', text(root / f'docs/releases/{it.tag}.md'))
        return f'{it.tag}: {title[1]}', release_notes.text_of(it.tag, root)


def shares(it, changed):
    """The commits of the plan with the files that each of them takes: (words, files)"""
    left, found = [*changed], []
    for commit in it.plan['commit']:
        mine = [name for name in left if any(place == '.' or name == place or name.startswith(place.rstrip('/') + '/') for place in commit['files'].split())]
        left = [name for name in left if name not in mine]
        found.append((commit['words'], mine))
    if left:
        raise Problem(f'No commit of the plan takes {", ".join(left[:5])}{" …" * (len(left) > 5)}. The last one may have files = ".".')
    return found


def too_large(it):
    """The films that take too long to load"""
    films = [it.place / f'pictures/{name}{when}.webp' for name, what in it.plan.get('picture', {}).items() if 'seconds' in what for when in ('', '-before', '-after')]
    return [f'{film.name} has {-(-film.stat().st_size // 1000)} KB, at most {LARGEST // 1000}: give it fewer `seconds`, or less `width` or `quality`'
            for film in films if film.exists() and film.stat().st_size > LARGEST]


def unclear(page):
    """What is wrong with the words of its pictures, which are all that somebody has who does not see them"""
    first, wrong = {}, []
    for picture in re.findall(r'<img\b[^>]*>', page):
        file, words = (found[1] if (found := re.search(rf'\b{name}="([^"]*)"', picture)) else '' for name in ('src', 'alt'))
        name = file.rpartition('/')[2]
        if 'TODO' in picture:
            continue
        if len(words) <= 20:
            wrong.append(f'{name} needs an alt text that says what is to be seen, not "{words}"')
        elif first.setdefault(words, name) != name:
            wrong.append(f'{first[words]} and {name} have the same alt text')
    return wrong + [f'"{title}" has no entry any more, so its list can go' for title in re.findall(r'<summary><b>([^<]*)</b> \(0\)', page)]


def lacks(it):
    """What the page and the plan need before anybody can cut, and what somebody should look at"""
    plan, need, taken = it.plan, [], set()
    if missing := [key for key in ('overview', 'commit', 'request') if key not in plan] or [key for key in ('checked', 'saves', 'open') if key not in plan['request']]:
        raise Problem(f'plan.toml has no {", ".join(missing)}. A new folder shows how it looks.')
    with words_of(it.state) as root:
        need += changelog.problems(root)
        entries = {sentence: f'{changelog.area(path)}/{path.name}' for path in changelog.files(root) for sentence, _ in changelog.entries_of(text(path))}
        out = ' '.join(text(root / 'CHANGELOG.md').split())
        again = [f'a version has begun an entry with the same sentence: {where}: {sentence}' for sentence, where in entries.items() if f'**{sentence}**' in out]
        if f'](v{plan["before"]}.md)' not in text(root / 'docs/releases/overview.md'):
            need.append(f'docs/releases/overview.md does not know {plan["before"]}, which plan.toml calls the version before')
    if todo := [str(number) for number, line in enumerate(it.page.splitlines(), 1) if 'TODO' in line]:
        need.append(f'page.md has a TODO in the lines {", ".join(todo)}')
    commits = {f'the commit with {files[0]}': words for words, files in shares(it, differ('origin/main', it.state)) if files}
    if todo := [name for name, words in {'overview': plan['overview'], **plan['request'], **commits}.items() if 'TODO' in words]:
        need.append(f'plan.toml has a TODO in {", ".join(todo)}')
    if '<h2' not in it.page or not it.leads:
        need.append('page.md has no title, or no highlights')
    for lead in (lead for leads in it.leads.values() for lead in leads if 'TODO' not in lead):
        mine = {entry for entry in entries if entry.startswith(lead)}
        taken |= mine
        if not mine:
            need.append(f'no entry begins with "{lead}", which is a highlight. [highlights] in plan.toml can name others for it')
    made = {file_of(name, what): what for name, what in plan.get('picture', {}).items()}
    need += [f'the page shows {file}, and plan.toml does not make it' for file in it.shown if file not in {*made, 'TODO.jpg'}]
    need += [f'plan.toml makes {file}, and neither the page nor a pair shows it' for file, what in made.items() if file not in it.shown and not what.get('pair')]
    need += [*unclear(it.page), *too_large(it)]
    look = again + [f'twice on the page: {sentence}' for sentence in entries if it.page.count(sentence) > 1]
    return need, look + [f'not on the page, or in other words there: {where}: {sentence}' for sentence, where in entries.items() if sentence not in taken and sentence not in it.page]


def looked_through(it):
    """The lines of a state, a page and a plan that may not be meant for everybody, and new files that are no text. Without --publish a step shows them and notes
    that somebody has read them. What nobody has read does not go out."""
    names = [re.escape(name) for name in (getpass.getuser(), socket.gethostname()) if len(name) > 3]
    own, seen, name, found = it.all / 'words.txt', it.place / 'seen.txt', '', []
    is_private = re.compile('|'.join([*PRIVATE, *names, *(filter(None, text(own).splitlines()) if own.exists() else ())]), re.I)
    said = [f'+{line}' for file in ('page.md', 'plan.toml') if (it.place / file).exists() for line in text(it.place / file).splitlines()]
    for line in ['+++ b/its page or plan', *said, *git('diff', '-U0', '--no-renames', 'origin/main', it.state).splitlines()]:
        if line.startswith('+++ '):
            name = line[6:]
        elif line.startswith('+') and is_private.search(line):
            found.append(f'{name}: {line[1:].strip()[:140]}')
    others = {}  # of each folder the new files that git can show nobody
    for line in git('diff', '--numstat', '--diff-filter=A', '--no-renames', 'origin/main', it.state).splitlines():
        if line.startswith('-'):
            folder, _, file = line.split('\t')[2].rpartition('/')
            others.setdefault(folder, []).append(file)
    found += [f'{folder}: new, and no text: {", ".join(files)}' for folder, files in others.items()]
    read = text(seen).splitlines() if seen.exists() else []
    unread = [line for line in found if line not in read]
    if it.given.publish and unread:
        raise Problem('\n'.join(['Perhaps not everybody should read this. Without --publish this step shows it and notes that you have:', *unread]))
    if it.place.is_dir() and not it.given.publish:
        shared.note_down(seen, '\n'.join(dict.fromkeys([*read, *found])))
    return [f'read this, perhaps not everybody should: {line}' for line in unread]


def unseen(it):
    """What `beyond.py check` does not know as right on exactly the files of this state"""
    if git('rev-parse', 'HEAD') != it.state or git('status', '--porcelain', '--untracked-files=no'):
        return ['Other files than those of this state are checked out here, so nobody knows here which checks were right on it.']
    names = changes.unseen('origin/main')
    return [f'Wrong, left out or never run on this state: {", ".join(names)} (`check --base origin/main`).'] * bool(names)


def begin(it):
    """Makes the folder with a draft of its plan and its page, as far as they are not there. Gives back what it has made."""
    made = []
    with words_of(it.state) as root:
        log = text(root / 'CHANGELOG.md')
        if changelog.section(log, it.version) is not None:
            raise Problem(f'{it.version} is in CHANGELOG.md already.')
        before = re.search(r'^## \[?(\d[\w.-]*)', log, re.M)[1]
        older = root / f'docs/releases/v{before}.md'
        commits = '\n'.join(f'[[commit]]\nwords = "TODO: what is better now"\nfiles = "{files}"\n' for files in AREAS)
        it.place.mkdir(parents=True, exist_ok=True)
        for name, words in (('plan.toml', PLAN.format(version=it.version, before=before, commits=commits)),
                            ('page.md', changelog.draft(it.version, changelog.unreleased(root), text(older) if it.is_pre and older.exists() else ''))):
            if not (it.place / name).exists():
                (it.place / name).write_text(words, encoding='utf-8')
                made.append(name)
    return made
