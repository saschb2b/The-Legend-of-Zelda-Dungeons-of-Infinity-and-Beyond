"""The steps from a state of the game to a version (tools/release.py), in a small repository with an origin of its own. Nothing here knows GitHub: a stand-in answers for gh."""
import contextlib
import hashlib
import io
import json
import plistlib
import re
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from zipfile import ZipFile, ZipInfo

import before
import beyond
import changes
import release
import release_plan
import shared
import trials
import workflows

from .test_pr_description import script as shape

VERSION, BEFORE = '1.0.0-beta.2', '1.0.0-beta.1'
FILES = {
    'CHANGELOG.md': f'# Changelog\n\n## Unreleased\n\n## {BEFORE} (2026-12-25)\n\nOld.\n\n### Highlights\n\n- **Old.** Yes.\n',
    'changelog.d/README.md': '# How\n',
    'docs/releases/overview.md': f'# Release notes\n\n- [{BEFORE}](v{BEFORE}.md): the first one.\n',
    f'docs/releases/v{BEFORE}.md': f'# Game {BEFORE}\n\n<h2 align="center">Old</h2>\n\n<p align="center">Old.</p>\n\n<p align="center">This is the first.</p>\n\n'
                                   '<p align="center">Bugs go there.</p>\n\n---\n\n## 🚧 Not in it yet\n\n- Everything.\n',
    'engine/view/tree.cpp': 'old\n', 'engine/app/start.cpp': 'old\n', 'engine/app/gone.cpp': 'old\n', 'game/link.gml': 'old\n', '.gitignore': '.build/\nbuild/\n',
}
NEWS = {
    'changelog.d/looks/trees.md': '- **Trees have bark.** In the HD-2D view.\n- **Leaves fall.** Now and then.\n',
    'changelog.d/controls/stick.md': '- **A stick under the thumb.** It is wherever\n  that lands.\n',
    'engine/view/tree.cpp': 'new\n', 'engine/view/bark.cpp': 'new\n', 'engine/app/start.cpp': 'new\n', 'tools/thing.py': 'new\n', 'engine/app/gone.cpp': None,
}
PLAN = f'''before = "{BEFORE}"
overview = "bark and a stick."
[highlights]
"The wood is alive." = ["Trees have bark", "Leaves fall"]
[picture.wood]
shot = "--at 1:1 --shots 260"
file = "shot_260.png"
shows = "Bark"
pair = true
[picture.stick]
tour = "taps"
file = "taps/stick.png"
width = 640
shows = "A stick"
[[commit]]
words = "The programs start"
files = "engine/app engine/system"
[[commit]]
words = "Trees with bark"
files = "engine/view"
[[commit]]
words = "TODO"
files = "game"
[[commit]]
words = "Tools"
files = "."
[request]
why = ""
checked = "- It runs."
saves = "unchanged."
open = "nothing."
'''
LIST = '\n<details markdown>\n<summary><b>Looks</b> ({1})</summary>\n\n{0}</details>\n'
PAGE = f'''# Game {VERSION}

<p align="center"><img src="../images/v{VERSION}/wood.jpg" width="640" alt="A tree whose bark one sees well"></p>

<h2 align="center">Bark</h2>

<p align="center">Trees have <b>bark</b>.</p>

---

## ✨ Highlights

### The wood is alive.

It is.

### A stick under the thumb.

<p align="center"><img src="../images/v{VERSION}/stick.jpg" width="640" alt="A stick that lies under a thumb"></p>

There.
'''


def mac_zip(mode=0o755, info=None):
    """The same bytes on every download, even after an interrupted upload."""
    data = io.BytesIO()
    app = 'Dungeons of Infinity and Beyond.app'
    with ZipFile(data, 'w') as archive:
        archive.writestr(ZipInfo('recomplauncher.json'), json.dumps({'start': {'program': [app]}}))
        archive.writestr(ZipInfo(app + '/Contents/Info.plist'), info or plistlib.dumps({'CFBundleShortVersionString': VERSION, 'CFBundleExecutable': 'beyond'}))
        archive.writestr(ZipInfo(app + '/Contents/_CodeSignature/CodeResources'), b'signed')
        program = ZipInfo(app + '/Contents/MacOS/beyond')
        program.external_attr = mode << 16
        archive.writestr(program, b'program')
    return data.getvalue()


def write_packages(folder, names):
    folder.mkdir()
    for name in sorted(names):
        (folder / name).write_bytes(mac_zip() if name == trials.MAC_ZIP else b'the game')
    (folder / release.SUMS).write_text(''.join(f'{shared.digest(folder / name)}  {name}\n' for name in sorted(names, key=str.casefold)))


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.origin, self.root = Path(folder.name, 'origin.git'), Path(folder.name, 'here')
        self.place = self.root / '.build/release' / VERSION
        self.asked, self.answers = [], {}
        for target, name, value in ((release_plan, 'ROOT', self.root), (release, 'ROOT', self.root), (release, 'READ', ()), (shared, 'shared', lambda: self.root / '.build/shared'),
                                    (changes, 'unseen', lambda since: []), (before, 'program', lambda tag: self.root / 'older' / tag), (shared, 'heavy', self.plays),
                                    (workflows, 'github', self.github), (workflows.time, 'sleep', lambda _: None), (shared, 'say', lambda *_: None)):
            self.enterContext(patch.object(target, name, value))
        subprocess.run(['git', 'init', '-q', '--bare', '-b', 'main', self.origin], check=True)
        subprocess.run(['git', 'init', '-q', '-b', 'main', self.root], check=True)
        for name, value in (('user.name', 'Somebody'), ('user.email', 'somebody@example.org'), ('commit.gpgsign', 'false'), ('tag.gpgsign', 'false')):
            self.git('config', name, value)
        self.git('remote', 'add', 'origin', self.origin)
        self.commit(FILES, 'What was there')
        self.git('push', '-q', 'origin', 'main', 'main:pr-media')
        self.git('switch', '-q', '-c', 'look')
        self.state = self.commit(NEWS, 'Everything that is new')

    def git(self, *words, tree=None):
        return subprocess.run(['git', '-C', tree or self.root, *words], check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, files, words, tree=None):
        for name, text in files.items():
            path = (tree or self.root) / name
            if text is None:
                path.unlink()
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding='utf-8')
        self.git('add', '-A', tree=tree)
        self.git('commit', '-q', '-m', words, tree=tree)
        return self.git('rev-parse', 'HEAD', tree=tree)

    def github(self, *words):
        """Stands in for gh. What it is asked is noted, and what a test has told it is the answer."""
        words = [str(word) for word in words]
        self.asked.append(' '.join(words))
        for begin, answer in self.answers.items():
            if self.asked[-1].startswith(begin):
                return answer(words) if callable(answer) else answer
        return ''

    def plays(self, command, **_):
        """Stands in for the program of a version, which writes its adventures"""
        self.played = [str(word) for word in command]
        folder = Path(self.played[-1])
        folder.mkdir(parents=True)
        (folder / 'tent').write_text('an adventure')
        return subprocess.CompletedProcess(command, 0, 'complete')

    def step(self, *words):
        """What a step says, or the problem that it has"""
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            code = beyond.main(['release', *words])
        self.assertLessEqual(len((code or said.getvalue()).splitlines()), 10 * len(words[0].split(',')))
        return code or said.getvalue()

    def write(self, plan=PLAN, page=PAGE):
        """What a person writes, and the pictures that the game would make of it"""
        (self.place / 'pictures').mkdir(parents=True, exist_ok=True)
        (self.place / 'plan.toml').write_text(plan, encoding='utf-8')
        (self.place / 'page.md').write_text(page, encoding='utf-8')
        for name in ('wood.jpg', 'stick.jpg', 'wood-before.webp', 'wood-after.webp'):
            (self.place / 'pictures' / name).write_text(name)

    def on_origin(self, name):
        return subprocess.run(['git', '-C', self.origin, 'rev-parse', '-q', '--verify', name], capture_output=True, text=True).stdout.strip()

    def test_the_plan_makes_a_folder_and_says_what_it_still_lacks(self):
        said = self.step('plan', VERSION)
        page, plan = ((self.place / name).read_text(encoding='utf-8') for name in ('page.md', 'plan.toml'))
        self.assertIn(f'before = "{BEFORE}"', plan)
        self.assertIn('<summary><b>Looks and sound</b> (2)</summary>\n\n- Trees have bark.\n- Leaves fall.', page)
        self.assertIn('TODO, is this right now? This is the first.', page)
        self.assertIn('TODO, is this right now?\n\n- Everything.', page)
        self.assertRegex(said, r'page\.md has a TODO in the lines \d')
        self.assertRegex(said, r'plan\.toml has a TODO in overview, checked, saves, open, the commit with engine/app/gone\.cpp')
        self.assertNotIn('game/link.gml', said)  # it has not changed
        self.assertIn('next: plan again', said)
        self.write()
        self.assertEqual(self.step('plan', VERSION).splitlines()[1:], ['next: check'])
        self.assertIn('There is no', self.step('cut', '1.0.0'))
        self.assertIn('is in CHANGELOG.md already', self.step('plan', BEFORE))
        self.assertIn('not "2"', self.step('plan', '2'))

    def test_it_finds_what_page_and_plan_do_not_agree_on(self):
        for plan, page, wanted in ((PLAN.replace('"Leaves fall"', '"Leaves rise"'), PAGE, 'no entry begins with "Leaves rise"'),
                                   (PLAN, PAGE.replace('A stick under the thumb', 'Another stick'), 'no entry begins with "Another stick."'),
                                   (PLAN, PAGE.replace('stick.jpg', 'thumb.jpg'), 'the page shows thumb.jpg, and plan.toml does not make it\nplan.toml makes stick'),
                                   (PLAN.replace(f'before = "{BEFORE}"', 'before = "0.9.0"'), PAGE, 'does not know 0.9.0'),
                                   (PLAN.replace('files = "."', 'files = "game"'), PAGE, 'No commit of the plan takes changelog.d/controls/stick.md, '),
                                   (PLAN, PAGE.replace('A stick that lies under a thumb', 'A tree whose bark one sees well'), 'wood.jpg and stick.jpg have the same alt text'),
                                   (PLAN, PAGE.replace('A stick that lies under a thumb', 'A stick and a thumb.'), 'stick.jpg needs an alt text that says what is to be seen, not "A stick and a thumb."'),
                                   (PLAN, PAGE.replace(' alt="A stick that lies under a thumb"', ''), 'stick.jpg needs an alt text that says what is to be seen, not ""'),
                                   (PLAN, PAGE + LIST.format('', 4), '"Looks" has no entry any more'),
                                   (PLAN.replace('width = 640', 'seconds = 3'), PAGE, 'the page shows stick.jpg, and plan.toml does not make it\nplan.toml makes stick.webp'),
                                   (PLAN.replace('open = "nothing."', ''), PAGE, 'plan.toml has no open'), (PLAN + 'why = ', PAGE, 'cannot be read')):
            with self.subTest(wanted):
                self.write(plan, page)
                self.assertIn(wanted, self.step('plan', VERSION))
                self.assertIn(wanted, self.step('cut', VERSION))
        self.assertIsNone(self.on_origin(f'refs/heads/release/{VERSION}') or None)

    def test_what_is_out_already_does_not_come_out_again(self):
        self.commit({'changelog.d/looks/old.md': '- **Old.** Yes.\n'}, 'It came back when somebody merged two branches')
        self.write()
        for step in ('plan', 'cut'):
            self.assertIn('changelog.d/looks/old.md: a version has told this already', self.step(step, VERSION))
        self.commit({'changelog.d/looks/old.md': '- **Old.** In other words.\n'}, 'Somebody had changed it meanwhile')
        self.assertIn('a version has begun an entry with the same sentence: looks/old.md: Old.', self.step('plan', VERSION))
        self.assertNotIn('Old.', self.step('cut', VERSION), 'that may be meant')

    def test_a_cut_has_the_state_by_area_and_the_release_on_top(self):
        self.write(page=PAGE + LIST.format('- Snow.\n\n', 4))
        said = self.step('cut', VERSION)
        tree = self.place / 'tree'
        self.assertEqual(self.git('log', '--format=%s', 'origin/main..', tree=tree).splitlines(), [VERSION, 'Tools', 'Trees with bark', 'The programs start'])
        self.assertEqual(self.git('show', '--name-only', '--format=', 'HEAD~2', tree=tree).splitlines(), ['engine/view/bark.cpp', 'engine/view/tree.cpp'])
        self.assertEqual(self.git('diff', '--name-status', self.state, 'HEAD', tree=tree).splitlines(), [
            'M\tCHANGELOG.md', 'D\tchangelog.d/controls/stick.md', 'D\tchangelog.d/looks/trees.md', f'A\tdocs/images/v{VERSION}/stick.jpg', f'A\tdocs/images/v{VERSION}/wood.jpg',
            'M\tdocs/releases/overview.md', f'A\tdocs/releases/v{VERSION}.md'])
        log = (tree / 'CHANGELOG.md').read_text(encoding='utf-8')
        self.assertRegex(log, rf'## Unreleased\n\n## {re.escape(VERSION)} \([\d-]+\)\n\nTrees have bark\. \[Its page\]\(docs/releases/v{re.escape(VERSION)}\.md\) has pictures and says what is not in it yet\.\n\n'
                              r'### Highlights\n\n- \*\*Trees have bark\.\*\* In the HD-2D view\.\n- \*\*Leaves fall\.\*\* Now and then\.\n- \*\*A stick under the thumb\.\*\* It is wherever\n  that lands\.\n\n## ')
        self.assertIn(f'- [{VERSION}](v{VERSION}.md): bark and a stick.\n- [{BEFORE}]', (tree / 'docs/releases/overview.md').read_text(encoding='utf-8'))
        self.assertTrue((tree / f'docs/releases/v{VERSION}.md').read_text(encoding='utf-8').endswith(LIST.format('- Snow.\n\n', 1)), 'a list counts its entries')
        self.assertIn('next: cut --publish', said)
        self.assertEqual((self.on_origin(f'refs/heads/release/{VERSION}'), self.asked), ('', []))  # nobody has seen it
        words, head = (self.place / 'request.md').read_text(encoding='utf-8'), self.git('rev-parse', 'HEAD', tree=tree)
        self.assertIn('- **The wood is alive.**\n- **A stick under the thumb.**\n', words)
        self.assertIn('- [x] It runs.\n', words)
        missing, _ = shape.check(shape.Request(VERSION, words, branch=f'release/{VERSION}'))
        self.assertEqual([point.what for point in missing], [])
        self.assertIn(f'| A stick | <img src="{release.release_notes.RAW}/{head}/docs/images/v{VERSION}/stick.jpg" width="320"> |', words)
        self.assertRegex(words, rf'\| Bark \| <img src="\S+/[0-9a-f]{{40}}/prs/release/{re.escape(VERSION)}/wood-before\.webp" width="400"> \| <img')
        self.assertIn('**Open:** nothing.', words)
        self.step('cut', VERSION)
        self.assertEqual(self.git('rev-parse', 'HEAD^{tree}', tree=tree), self.git('rev-parse', f'{head}^{{tree}}'))  # again, from the beginning
        self.assertEqual(len(self.git('log', '--format=%s', 'origin/main..', tree=tree).splitlines()), 4)

    def test_a_film_is_a_picture_that_moves(self):
        self.write(PLAN.replace('width = 640', 'from = 0.5\nseconds = 3').replace('pair = true', 'pair = true\nseconds = 2'), PAGE.replace('.jpg', '.webp'))
        self.assertIn('there is no wood.webp', self.step('cut', VERSION))
        for name in ('wood.webp', 'stick.webp'):
            (self.place / 'pictures' / name).write_text(name)
        said = self.step('cut', VERSION)
        self.assertIn('next: cut --publish', said)
        tree, words = self.place / 'tree', (self.place / 'request.md').read_text(encoding='utf-8')
        self.assertEqual(sorted(file.name for file in (tree / f'docs/images/v{VERSION}').iterdir()), ['stick.webp', 'wood.webp'])
        self.assertIn(f'/docs/images/v{VERSION}/stick.webp" width="640"> |', words)
        self.assertEqual(sorted(file.name for file in (self.root / f'.build/pr-media/prs/release/{VERSION}').iterdir()), ['wood-after.webp', 'wood-before.webp'])
        for name in ('stick.webp', 'wood-before.webp'):  # an hour on the train
            with self.subTest(name):
                (self.place / 'pictures' / name).write_bytes(b'x' * 1_000_001)
                self.assertIn(f'{name} has 1001 KB, at most 1000', self.step('cut', VERSION))
                (self.place / 'pictures' / name).write_text(name)

    def test_it_stops_before_it_cuts_something_wrong(self):
        self.write()
        (self.place / 'pictures/stick.jpg').unlink()
        self.assertIn('there is no stick.jpg', self.step('cut', VERSION))
        self.write()
        with patch.object(release, 'READ', ('tests.nowhere',)):
            self.assertIn('find mistakes', self.step('cut', VERSION))
        self.assertEqual(self.git('status', '--porcelain', tree=self.place / 'tree'), '')
        self.git('switch', '-q', 'main')
        self.commit({'README.md': 'new\n'}, 'Somebody else')
        self.git('push', '-q', 'origin', 'main')
        self.git('switch', '-q', 'look')
        self.assertIn('origin/main has something', self.step('cut', VERSION))

    def test_nothing_goes_out_that_nobody_has_read(self):
        self.write(PLAN.replace('"TODO"', '"Link"'))
        self.commit({'game/link.gml': 'my mail is somebody@' 'mail.org\n// write to nobody@example.org\n', 'game/new.bin': '\0', 'game/new.mm': 'x'}, 'Something private')
        self.assertIn('Perhaps not everybody should read this', self.step('check', VERSION, '--publish'))
        self.assertIn('Perhaps not everybody should read this', self.step('cut', VERSION, '--publish'))
        self.assertEqual((self.on_origin(f'refs/heads/release/{VERSION}'), self.asked), ('', []))
        said = self.step('check', VERSION)
        self.assertIn('game/link.gml: my mail is somebody@' 'mail.org', said)
        self.assertIn('game: new, and no text: new.bin', said)
        self.assertNotIn('nobody', said)
        self.assertNotIn('everybody', self.step('check', VERSION))

    def test_from_the_pull_request_to_the_next_version(self):
        self.write()
        self.step('cut', VERSION)
        self.answers['pr create'] = 'https://github.com/x/y/pull/7'
        said = self.step('cut', VERSION, '--publish')
        head = self.on_origin(f'refs/heads/release/{VERSION}')
        self.assertIn(f'gh pr merge 7 --auto --merge --match-head-commit {head}', said)
        self.assertEqual(self.git('show', f'{self.on_origin("refs/heads/pr-media")}:prs/release/{VERSION}/wood-after.webp', tree=self.origin), 'wood-after.webp')
        self.assertIn('is not merged', self.step('tag', VERSION))
        self.assertIn('is not in main', self.step('tag', VERSION, '--state', 'look', '--publish'))

        # Somebody goes on with the game, and somebody merges the release
        self.commit({'changelog.d/fixes/door.md': '- **Doors close.** Again.\n', 'game/link.gml': 'later\n'}, 'Later')
        self.git('switch', '-q', '--detach', 'origin/main')
        self.git('merge', '-q', '--no-ff', '-m', 'Merge pull request #7', head)
        merge = self.git('rev-parse', 'HEAD')
        self.git('push', '-q', 'origin', 'HEAD:main')
        self.git('switch', '-q', 'look')

        run = {'databaseId': 5, 'url': 'https://github.com/x/y/actions/runs/5'}
        view = {'status': 'completed', 'conclusion': 'failure', 'jobs': [{'name': 'linux', 'conclusion': 'failure'}, {'name': 'mac', 'conclusion': 'success'}]}
        self.answers |= {f'run list --workflow ci.yml --commit {merge}': json.dumps([run]), 'run view': json.dumps(view)}
        self.assertIn('would tag', self.step('tag', VERSION))
        self.assertIn('linux: failure', self.step('tag', VERSION, '--publish'))
        self.assertEqual(self.on_origin(f'refs/tags/v{VERSION}'), '')
        self.answers['run view'] = json.dumps(view | {'conclusion': 'success', 'jobs': [{'name': 'CI gate', 'conclusion': 'success'}]})
        said = self.step('tag', VERSION, '--publish')
        self.assertIn('next: files', said)
        self.assertNotIn('Mac', said)
        self.assertEqual(self.on_origin(f'refs/tags/v{VERSION}^{{commit}}'), merge)
        self.assertEqual(self.git('tag', '-l', '--format=%(contents:subject)', f'v{VERSION}'), f'v{VERSION}: Bark')
        self.assertIn('is on GitHub already', self.step('tag', VERSION, '--publish'))

        late = {trials.MAC_DMG: b'the game', trials.MAC_ZIP: mac_zip()}

        def download(words):
            folder = Path(words[-1])
            if 'macos' in words:
                folder.mkdir()
                for name, data in late.items():
                    (folder / name).write_bytes(data)
            else:
                write_packages(folder, release.REQUIRED - release.MAC)
            return ''

        self.answers |= {f'run list --workflow ci.yml --branch v{VERSION}': json.dumps([run]), 'api': json.dumps({'artifacts': [{'expired': False}]}),
                         'run download': download}
        right = {'status': 'completed', 'conclusion': 'success', 'jobs': [{'name': 'mac', 'conclusion': 'success'}]}
        broken = {'name': 'start (linux)', 'conclusion': 'failure'}
        self.answers['run view'] = json.dumps(right | {'conclusion': 'failure', 'jobs': [broken]})
        self.assertIn('start (linux): failure', self.step('files', VERSION))
        self.assertFalse((self.place / 'files').exists())
        self.answers['run view'] = json.dumps(right | {'jobs': [{'name': 'mac-arm', 'conclusion': 'cancelled'}]})
        self.assertIn('9 files', self.step('files', VERSION))
        self.assertIn('run download 5 --name release-v', ' '.join(self.asked))
        self.answers['api'] = json.dumps({'artifacts': []})
        ready = [{'name': name, 'conclusion': 'success'} for name in ('CI gate', 'iphone')]
        waiting = {'name': 'mac', 'conclusion': '', 'status': 'in_progress'}
        self.answers['run view'] = lambda args: json.dumps(right if str(args[2]) != '5' else {'status': 'in_progress', 'jobs': [*ready, waiting]})
        self.answers['workflow run files.yml'] = 'https://github.com/x/y/actions/runs/6'
        self.assertIn('release mac', self.step('files', VERSION, '--publish'))
        self.assertIn('workflow run files.yml --ref main -f run=5', self.asked)
        self.assertIn('run download 6 --name release-v', ' '.join(self.asked))
        self.assertIn('Wait for the Mac', self.step('mac', VERSION))
        self.answers['api'] = json.dumps({'artifacts': [{'expired': False}]})
        self.answers['run view'] = json.dumps(right | {'jobs': [{'name': 'simulator (iPad)', 'conclusion': 'failure'}]})
        self.assertIn('9 files', self.step('files', VERSION))
        self.answers['run view'] = json.dumps(right)
        self.asked.clear()

        def try_here(trial, name):
            if name == 'mac-zip':
                return original(trial, name)
            return 'left out, nobody is here' if name == 'switch' else 'right, after 3 s'

        original = trials.Trials.one
        with patch.object(trials.Trials, 'one', try_here), patch.object(shared, 'download'):
            self.assertIn('missing or failed', self.step('publish', VERSION, '--publish'))
            results = self.step('try', VERSION)
            self.assertIn('switch: left out, nobody is here', results)
            self.assertIn('mac-zip: left out, GitHub has no Mac files yet', results)
            self.assertIn('There is no toaster to try', self.step('try', VERSION, 'toaster'))
            with patch.object(trials.Trials, 'one', lambda *_: 'WRONG, it does not start'):
                self.step('try', VERSION, 'linux')
            self.assertIn('linux: WRONG', self.step('publish', VERSION))
            self.assertIn('linux: WRONG', self.step('publish', VERSION, '--publish'))
            self.assertFalse([line for line in self.asked if re.match('workflow|release', line)])
            self.step('try', VERSION, 'linux')

            def view_release(_):
                raise shared.Problem('release not found')
            runs = iter([[run], [run], [run | {'databaseId': 8}]])
            self.answers |= {'release view': view_release, 'run list --workflow pages.yml': lambda _: json.dumps(next(runs))}
            self.assertIn('finds it: right', self.step('publish', VERSION, '--publish'))
        done = [line for line in self.asked if re.match('workflow|release create|run view 8', line)]
        self.assertRegex(done[0], rf'^release create v{re.escape(VERSION)} .* --verify-tag --title v\S+: Bark --notes-file \S+ --prerelease --latest=false$')
        self.assertEqual([line.split(' --')[0] for line in done][1:], ['workflow run pages.yml', 'run view 8'])
        self.assertIn('The disk image and ZIP for macOS will follow.', (self.place / 'words.md').read_text())

        self.git('switch', '-q', '--detach', 'origin/main')
        self.commit({f'docs/releases/v{VERSION}.md': PAGE.replace('There.', 'There it is.')}, 'Better words')
        self.git('push', '-q', 'origin', 'HEAD:main')
        self.git('switch', '-q', 'look')
        assets = [{'name': f.name, 'state': 'uploaded', 'digest': 'sha256:' + shared.digest(f)} for f in (self.place / 'files').iterdir()]
        self.answers['release view'] = json.dumps({'assets': assets, 'isDraft': False})
        self.asked.clear()
        with patch.object(trials.Trials, 'one', return_value='right'), patch.object(shared, 'download'), patch.object(release, 'website') as website:
            for missing in release.MAC:
                data = late.pop(missing)
                self.assertIn('incomplete', self.step('mac', VERSION, '--publish'))
                late[missing] = data
            late[trials.MAC_ZIP] = mac_zip(0o644)
            self.assertIn('cannot be started', self.step('mac', VERSION, '--publish'))
            late[trials.MAC_ZIP] = mac_zip()
            self.assertIn('would complete', self.step('mac', VERSION))
            self.assertFalse([line for line in self.asked if line.startswith(('release upload', 'release edit'))])
            self.assertIn('now includes', self.step('mac', VERSION, '--publish'))
            website.assert_called_once()
            uploads = [s for s in self.asked if s.startswith('release upload')]
            self.assertEqual(len(uploads), 2)
            self.assertEqual({Path(name).name for name in uploads[0].split()[3:]}, release.MAC)
            self.assertRegex(self.asked[-2], r'^release upload v\S+ \S+/SHA256SUMS\.txt --clobber$')
            self.assertIn('There it is.', (self.place / 'mac-words.md').read_text())
            self.assertNotIn('macOS will follow', (self.place / 'mac-words.md').read_text())
            sums = (self.place / 'mac' / release.SUMS).read_text().splitlines()
            self.assertEqual([line[66:] for line in sums], sorted(release.REQUIRED, key=str.casefold))
            for name in sorted(release.MAC):
                digest = shared.digest(self.place / 'mac' / name)
                self.assertIn(f'{digest}  {name}', sums)
                assets.append({'name': name, 'state': 'uploaded', 'digest': 'sha256:' + digest})
                self.answers['release view'] = json.dumps({'assets': assets, 'isDraft': False})
                self.asked.clear()
                self.assertIn('now includes', self.step('mac', VERSION, '--publish'))
                uploads = [s for s in self.asked if s.startswith('release upload')]
                self.assertEqual(len(uploads), 2 if name == trials.MAC_DMG else 1)
                if name == trials.MAC_DMG:
                    self.assertTrue(uploads[0].endswith('/' + trials.MAC_ZIP))
                self.assertIn('SHA256SUMS.txt --clobber', uploads[-1])
            assets[0]['digest'] = 'wrong'
            self.answers['release view'] = json.dumps({'assets': assets, 'isDraft': False})
            self.assertIn('differs from the public release', self.step('mac', VERSION, '--publish'))

        players, wrong = f'engine/tests/players/{VERSION}', subprocess.CompletedProcess([], 1, 'tent: it has not saved')
        with patch.object(shared, 'heavy', lambda *_, **__: wrong):
            said = self.step('back', VERSION)
        self.assertIn('could not be written: tent: it has not saved\nnext: back again', said)
        self.assertEqual(self.git('diff', '--name-only', 'origin/main', 'HEAD').splitlines(), ['changelog.d/fixes/door.md', 'game/link.gml'])
        self.assertIn('next: plan, for the next version', self.step('back', VERSION))
        self.assertEqual(self.played[2:], [f'{self.root}/older/v{VERSION}/engine/tools/leave_saves.py', VERSION, '--build', f'{self.root}/older/v{VERSION}/build', '--out', f'{self.root}/{players}'])
        self.assertEqual(self.git('show', '--name-only', '--format=%s').splitlines(), [f'The adventures of {VERSION} for later versions', '', f'{players}/tent'])
        self.assertEqual(self.git('branch', '--list', 'release/*'), '')
        self.assertFalse((self.place / 'tree').exists())
        self.assertEqual(self.step('back', VERSION).splitlines(), [f'{VERSION} is in this branch already', 'next: plan, for the next version'])

    def test_a_tag_waits_for_everything_but_a_mac_that_is_not_there(self):
        gate, mac = {'name': 'CI gate', 'status': 'completed', 'conclusion': 'success'}, {'name': 'mac', 'status': 'queued', 'conclusion': ''}
        phone, failed = {'name': 'simulator (iPhone)', 'status': 'queued', 'conclusion': ''}, {'status': 'completed', 'conclusion': 'failure'}
        works, idle = {'status': 'in_progress', 'conclusion': ''}, [{'name': 'version', 'status': 'completed', 'conclusion': 'success'}, {'name': 'release', 'status': 'completed', 'conclusion': 'skipped'}]
        for jobs, is_enough in (([gate, mac, *idle], True), ([gate, mac, {'name': 'mac-arm', 'status': 'waiting', 'conclusion': ''}], True), ([gate, mac | works], True), ([gate | works, mac], False), ([mac], False),
                                ([gate, mac, {'name': 'start (linux)'} | works], False), ([gate, mac, {'name': 'unit'} | failed], False), ([gate, *idle], False),
                                ([gate, *idle, phone], True), ([gate, *idle, phone | works], True), ([gate, mac, phone | failed], True), ([gate, mac | works, phone | works], True), ([gate, phone | {'name': 'iphone'} | works], True)):
            with self.subTest(jobs=jobs):
                self.assertIs(workflows.only_optional_jobs(jobs), is_enough)
        # Its Mac comes at last and finds a mistake, or none comes
        run, ends = {'databaseId': 5, 'url': 'there'}, {**failed, 'jobs': [gate, mac | failed, phone | failed]}
        for views, wanted in (([[gate | works, mac], [gate, mac | works]], ['mac: still running']),
                              ([[gate | works, mac], [gate, mac]], ['mac: not begun']),
                              ([[gate, phone | works]], ['simulator (iPhone): still running']),
                              ([ends], ['mac: failure', 'simulator (iPhone): failure']),
                              ([[gate | works], ends | {'jobs': [gate, phone | failed]}], ['simulator (iPhone): failure'])):
            answers = iter([view if isinstance(view, dict) else {'status': 'in_progress', 'conclusion': '', 'jobs': view} for view in views])
            self.answers['run view'] = lambda _: json.dumps(next(answers))
            with self.subTest(wanted), contextlib.nullcontext() if wanted else self.assertRaisesRegex(shared.Problem, 'mac: failure'):
                self.assertEqual(workflows.ended(run, enough=workflows.only_optional_jobs), wanted)
            self.assertEqual([*answers], [])

    def test_signature_needs_a_verified_package_and_the_previous_certificate(self):
        trial = trials.Trials(None, self.place)
        with patch.object(trial, 'package'), patch.object(trial, 'before'), patch.object(trials, 'signer', side_effect=['old', 'new']):
            self.assertIn('signing certificate changed', trial.one('signature'))
        with patch.object(trials.shutil, 'which', return_value='apksigner'), patch.object(subprocess, 'run') as check:
            check.return_value = subprocess.CompletedProcess([], 1, 'Signer #1 certificate SHA-256 digest: ' + 'a' * 64, 'broken')
            with self.assertRaisesRegex(shared.Problem, 'Cannot verify'):
                trials.signer(self.place / 'game.apk')

    def test_a_mac_zip_failure_blocks_publication_until_the_trial_passes(self):
        self.write()
        files = self.place / 'files'
        write_packages(files, release.REQUIRED)
        self.assertIn('already included', self.step('mac', VERSION))
        with patch.object(trials, 'check_mac_zip', side_effect=shared.Problem('unreadable')):
            self.assertIn('mac-zip: WRONG', self.step('try', VERSION, 'mac-zip'))
        with patch.object(release, 'as_published', return_value=('Game', PAGE)):
            self.assertIn('mac-zip: WRONG', self.step('publish', VERSION))
        self.assertNotIn('macOS will follow', (self.place / 'words.md').read_text())
        self.assertIn('mac-zip: WRONG', self.step('publish', VERSION, '--publish'))
        self.assertIn('mac-zip: right', self.step('try', VERSION, 'mac-zip'))
        waiting = self.step('publish', VERSION, '--publish')
        self.assertIn('linux: nobody has tried it', waiting)
        self.assertNotIn('mac-zip:', waiting)
        self.assertFalse(any(line.startswith('release upload') for line in self.asked))

    def test_changed_checksums_invalidate_earlier_trials(self):
        self.write()
        files = self.place / 'files'
        files.mkdir()
        (files / release.SUMS).write_text('first')
        with patch.object(release, 'check_packages'), patch.object(trials, 'use', return_value={'linux': 'right'}):
            self.step('try', VERSION, 'linux')
            (files / release.SUMS).write_text('second')
            self.assertIn('linux: nobody has tried it', self.step('publish', VERSION, '--publish'))

    def test_ahead_joins_the_requested_heads_without_changing_the_checkout(self):
        self.git('push', '-q', 'origin', 'HEAD:refs/pull/42/head')
        self.assertIn('refs/release-tests/', self.step('ahead', VERSION, '42'))
        self.assertEqual(self.git('rev-parse', f'refs/release-tests/{VERSION}^{{tree}}'), self.git('rev-parse', 'HEAD^{tree}'))
        self.assertEqual(self.git('branch', '--show-current'), 'look')
        self.assertIn('request numbers', self.step('ahead', VERSION, 'main'))

    def test_only_optional_jobs_can_finish_after_the_gate(self):
        jobs = [{'name': name, 'conclusion': 'success'} for name in ('CI gate', 'iphone')]
        self.assertTrue(release.ready_to_assemble(jobs[:1]))
        self.assertFalse(release.ready_to_assemble(jobs + [{'name': 'start (linux)', 'conclusion': 'failure'}]))
        for name in ('mac', 'wiiu', '3ds', 'vita', 'add-3ds', 'add-vita', 'add-wiiu'):
            pending = jobs + [{'name': name, 'conclusion': ''}]
            self.assertTrue(release.ready_to_assemble(pending))
            self.assertTrue(workflows.only_optional_jobs(pending))
        self.assertFalse(workflows.optional_job('add-unknown'))

    def test_a_check_leaves_no_branch(self):
        (self.place).mkdir(parents=True)
        self.answers |= {'run list': json.dumps([{'databaseId': 5, 'url': 'there'}]), 'run view': json.dumps({'status': 'completed', 'conclusion': 'failure', 'jobs': [{'name': 'mac', 'conclusion': 'failure'}]})}
        seen = []
        self.answers['workflow run'] = lambda words: seen.append(self.on_origin(f'refs/heads/{words[-1]}^{{tree}}')) or ''
        self.assertIn('mac: failure', self.step('check', VERSION, '--publish'))
        self.assertEqual(seen, [self.git('rev-parse', 'HEAD^{tree}')])
        self.assertEqual(self.git('for-each-ref', '--format=%(refname:short)', 'refs/heads', tree=self.origin).splitlines(), ['main', 'pr-media'])

    def test_it_names_the_checks_that_were_not_right_on_this_state(self):
        self.write()
        with patch.object(changes, 'unseen', lambda since: ['same', 'tour']):
            for step in ('check', 'cut'):
                self.assertIn('Wrong, left out or never run on this state: same, tour (`check --base origin/main`).', self.step(step, VERSION))
            self.commit({'game/link.gml': 'later\n'}, 'Later')
            self.assertIn('nobody knows here which checks were right on it', self.step('check', VERSION, '--state', self.state))

    def test_the_steps_are_the_ones_of_the_help_and_name_each_other(self):
        self.assertEqual(re.findall(r'^  (\w+) +\w', release.HELP, re.M), [*release.STEPS])
        self.assertEqual(re.search(r'only these of (.+)', release.HELP)[1].split(', '), trials.NAMES)
        self.assertIn('There is no step cute', self.step('plan,cute', VERSION))

    def test_a_shot_for_a_page_is_large_and_has_a_day(self):
        self.assertEqual(release.as_a_picture(['--at', '1:7']), ['--size', '1280x960', '--quality', '4', '--do', '1 day 5 10', '--at', '1:7'])
        self.assertEqual(release.as_a_picture(['--size', '1080x2340', '--do', '1 day 12 31', '--', '--quality']), ['--quality', '4', '--size', '1080x2340', '--do', '1 day 12 31', '--', '--quality'])


class TrialTests(unittest.TestCase):
    def test_the_mac_files_arrive_together_and_the_zip_has_the_signed_app(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            trial = trials.Trials(SimpleNamespace(files=folder, version=VERSION), folder / 'results')
            self.assertIn('left out, GitHub has no Mac files yet', trial.one('mac-zip'))
            (folder / trials.MAC_DMG).write_bytes(b'image')
            self.assertTrue(trial.one('mac-zip').startswith('WRONG'))
            (folder / trials.MAC_ZIP).write_bytes(mac_zip(info=b'<?xml version="1.0"?><plist><dict>'))
            self.assertIn('WRONG, Cannot read the Mac ZIP', trial.one('mac-zip'))
            for mode in (0o644, 0o755):
                (folder / trials.MAC_ZIP).write_bytes(mac_zip(mode))
                self.assertTrue(trial.one('mac-zip').startswith('right' if mode == 0o755 else 'WRONG'))

    def test_a_release_may_lack_both_mac_files_but_never_only_one(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            for missing in release.MAC:
                folder = root / missing
                write_packages(folder, release.REQUIRED - {missing})
                with self.assertRaisesRegex(shared.Problem, missing):
                    release.check_packages(folder)
            write_packages(root / 'late', release.REQUIRED - release.MAC)
            self.assertFalse(release.check_packages(root / 'late'))
            write_packages(root / 'neither', release.REQUIRED - release.MAC - {release.IPA})
            self.assertFalse(release.check_packages(root / 'neither'))
            write_packages(root / 'mac-only', release.REQUIRED - {release.IPA})
            self.assertTrue(release.check_packages(root / 'mac-only'))
            write_packages(root / 'ready', release.REQUIRED)
            self.assertTrue(release.check_packages(root / 'ready'))
            (root / 'ready' / trials.MAC_ZIP).write_bytes(b'changed')
            with self.assertRaisesRegex(shared.Problem, trials.MAC_ZIP):
                release.check_packages(root / 'ready')

    def test_the_sums_of_the_files(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            for file, text in (('a', '1'), ('b', '2'), ('c', '3')):
                (folder / file).write_text(text)
            hashes = {file: hashlib.sha256(text).hexdigest() for file, text in (('a', b'1'), ('b', b'other'), ('d', b'4'))}
            (folder / 'SHA256SUMS.txt').write_text(''.join(f'{value}  {file}\n' for file, value in hashes.items()))
            self.assertEqual(trials.sums(folder), ['b', 'c', 'd'])


if __name__ == '__main__':
    unittest.main()
