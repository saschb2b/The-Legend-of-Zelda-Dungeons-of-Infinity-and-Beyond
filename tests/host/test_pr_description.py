"""What the script says about the text of a pull request, and whether the template, the example, the forms and the script ask for the same things."""
import importlib.util
import io
import json
import re
import subprocess
import sys
import tempfile
import time
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / '.claude/skills/pr-description/scripts/check_pr_description.py'
SPEC = importlib.util.spec_from_file_location('check_pr_description', SCRIPT)
script = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(script)

TEMPLATE = (ROOT / '.github/PULL_REQUEST_TEMPLATE.md').read_text(encoding='utf-8')
PAGE = (ROOT / 'docs/PULL-REQUESTS.md').read_text(encoding='utf-8')
EXAMPLE = re.search(r'```markdown\n(.*?)\n```', PAGE, re.S)[1]
TITLE = 'The lantern stays lit in a doorway'
VIEW = ['engine/view/lights.cpp', 'tests/host/test_harness.py']
FORMS = sorted((ROOT / '.github/ISSUE_TEMPLATE').glob('*.yml'))
PICTURE = 'https://github.com/user-attachments/assets/11111111-2222-3333-4444-555555555555'


def with_proof(part):
    """The example with something else as its proof."""
    return re.sub(r'## Proof\n.*?(?=\n## Checked)', lambda _: f'## Proof\n\n{part}\n' if part else '', EXAMPLE, flags=re.S)


def missing(text, **more):
    return [point.what for point in script.check(script.Request(**{'title': TITLE, 'text': text, 'files': VIEW, **more}))[0]]


def advice(text, **more):
    return [point.what for point in script.check(script.Request(**{'title': TITLE, 'text': text, 'files': VIEW, **more}))[1]]


class ShapeTests(unittest.TestCase):
    def test_the_example_on_the_page_has_everything(self):
        self.assertEqual((missing(EXAMPLE), advice(EXAMPLE)), ([], []))
        self.assertEqual(missing(EXAMPLE.replace('\n', '\r\n')), [])  # as GitHub gives it

    def test_a_template_that_nobody_has_filled_in_lacks_everything(self):
        self.assertEqual(missing(TEMPLATE, title=''), ['Your own work', 'The licence', 'A short title', 'The first lines', 'What changed', 'Proof', 'Checked',
                                                         'Adventures and saves'])
        self.assertEqual(missing('', title=''), missing(TEMPLATE, title=''))

    def test_template_page_and_script_ask_for_the_same(self):
        for wanted in ('## What changed', '## Proof', '## Checked', '**Adventures and saves:**', '**Open:**', '## Decision for the owner', '**Looks the same:**', script.OWN, script.TERMS):
            for name, words in (('template', TEMPLATE), ('page', PAGE), ('script', re.sub(r'"\n +"', '', SCRIPT.read_text(encoding='utf-8')))):
                with self.subTest(wanted=wanted, where=name):
                    self.assertIn(wanted, words)
        for number in (script.TITLE, *script.FIRST, *script.WHOLE):
            self.assertRegex(PAGE, rf'\b{number}\b')

    def test_the_template_closes_no_issue_of_ours(self):
        self.assertNotRegex(TEMPLATE, r'#\d')  # GitHub reads comments, too

    def test_what_is_in_a_comment_or_in_code_does_not_count(self):
        self.assertIn('What changed', missing(EXAMPLE.replace('## What changed', '<!-- ## What changed -->')))
        self.assertIn('Checked', missing(EXAMPLE.replace('## Checked', '```\n## Checked\n```')))
        self.assertEqual(missing(EXAMPLE + '\n<!-- a remark that\n\n## goes over some lines -->\n'), [])

    def test_only_a_ticked_line_with_words_was_checked(self):
        for line in ('- [ ] `python3 tools/beyond.py check`: all right', '- [x] …', '- [x] `python3 tools/beyond.py check`: …', '- `check`: all right'):
            with self.subTest(line=line):
                self.assertIn('Checked', missing(re.sub(r'(?<=## Checked\n\n).*?(?=\n\n\*\*Adv)', lambda _: line, EXAMPLE, flags=re.S)))

    def test_how_long_it_may_be(self):
        self.assertIn('Shorter first lines', missing('word ' * 51 + EXAMPLE))
        self.assertIn('Fewer words', missing(EXAMPLE + '\n\n' + 'word ' * 300))
        self.assertIn('Words', advice(EXAMPLE + '\n\n' + 'word ' * 120))
        self.assertIn('A long paragraph', advice(EXAMPLE + '\n\n' + 'word ' * 61))
        self.assertIn('A short title', missing(EXAMPLE, title='x' * 81))
        self.assertIn('The title', advice(EXAMPLE, title='fix(view): lantern'))
        self.assertEqual(missing(EXAMPLE + f'\n\n```\n{"word " * 400}\n```\n\n![{"word " * 50}]({PICTURE})'), [])  # code and pictures are none

    def test_a_release_may_be_long(self):
        long = EXAMPLE.replace(script.OWN, '').replace(script.TERMS, '') + '\n\n' + 'word ' * 500
        self.assertEqual(missing(long, title='x' * 90, branch='release-3.0.0'), [])
        self.assertEqual(missing(long, title='x' * 90, branch='release-3.0.0', fork=True), ['Your own work', 'The licence', 'A short title', 'Fewer words'])

    def test_every_issue_needs_its_own_word(self):
        for words, wanted in (('Fixes #99 and #98.', 'Fixes #99, fixes #98'), ('closes #1, #2, and #3', 'Fixes #1, fixes #2, fixes #3')):
            points, _ = script.check(script.Request(TITLE, EXAMPLE.replace('Fixes #99.', words), VIEW))
            self.assertEqual([(point.what, point.lines) for point in points], [('The issues that this closes', wanted)])
        self.assertEqual(missing(EXAMPLE.replace('Fixes #99.', 'Fixes #99, fixes #98.')), [])

    def test_the_two_promises(self):
        for what, promise, half in (('Your own work', script.OWN, "or from Nintendo's files"), ('The licence', script.TERMS, 'under other terms')):
            line = f'- [x] {promise}'
            self.assertIn(line, EXAMPLE)
            for other in (line.replace('[x]', '[ ]'), '', line.replace(half, 'and so on'), f'```\n{line.replace("[x]", "[ ]")}\n```'):
                with self.subTest(line=other):
                    self.assertEqual(missing(EXAMPLE.replace(line, other)), [what])
            for same in (line.replace('[x]', '[X]'), line.replace("'", '’'), f'- [x] **{promise}**', line.replace(', ', ',\n  ', 1)):
                with self.subTest(line=same):
                    self.assertEqual(missing(EXAMPLE.replace(line, same)), [])


class ProofTests(unittest.TestCase):
    words = '| Before | After |\n| --- | --- |\n| dark | lit |'
    output = '```text\n12 tests, 0 wrong\n```'

    def test_what_one_sees_needs_a_picture(self):
        for proof, shows_it in ((self.words, True), (self.output, True), ('', False)):
            with self.subTest(proof=proof[:12]):
                self.assertEqual(missing(with_proof(proof)), ['Proof'])
                self.assertEqual(missing(with_proof(f'**Looks the same:** it is only faster.\n\n{proof}')), [] if shows_it else ['Proof'])
        self.assertEqual(missing(with_proof(f'![The doorway]({PICTURE})')), [])
        self.assertEqual(missing(with_proof(PICTURE)), [])  # a film stands there as its bare address

    def test_the_rest_needs_numbers_or_lines_of_a_test(self):
        files = ['engine/library/files.cpp']
        for proof in (self.words, self.output):
            self.assertEqual(missing(with_proof(proof), files=files), [])
        for proof in ('It works.', '```text\n…\n```', '| Before | After |\n| --- | --- |\n| … | … |'):
            with self.subTest(proof=proof):
                self.assertEqual(missing(with_proof(proof), files=files), ['Proof'])

    def test_words_in_documents_need_none(self):
        self.assertEqual(missing(with_proof(''), files=['docs/GUIDE.md', 'README.md', 'game/text/it.po']), [])
        self.assertEqual(missing(with_proof(''), files=['docs/GUIDE.md', 'tools/beyond.py']), ['Proof'])

    def test_where_pictures_may_lie(self):
        commit, page = '0123456789abcdef0123456789abcdef01234567', 'The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond'
        for address, is_right in (
                (PICTURE, True),
                (f'https://raw.githubusercontent.com/{script.OURS}/{commit}/prs/pots/pots.jpg', True),
                (f'https://github.com/{script.OURS}/raw/{commit}/prs/pots/pots.jpg', True),
                (f'https://raw.githubusercontent.com/Writer/{page}/{commit}/pots.jpg', True),
                (f'https://raw.githubusercontent.com/another/{page}/{commit}/pots.jpg', False),
                (f'https://raw.githubusercontent.com/writer/{page}/main/pots.jpg', False),
                ('https://example.org/pots.png', False),
                ('build/pairs/village.png', False),
                ('C:\\pots.png', False)):
            with self.subTest(address=address):
                self.assertEqual(missing(with_proof(f'![Pots]({address})'), writer='writer', fork=True), [] if is_right else ['Pictures that stay'])


class ProgramTests(unittest.TestCase):
    def test_long_and_strange_texts_take_no_time(self):
        most = 16384  # GitHub takes four times as many letters
        for piece in ('[', '![', '![a](', '<!--', '-->', '|', '| - ', '#1, ', 'fixes #1, #2 and ', '`', '```\n', '~~~', '**', '- [x] ', '<', 'https://', '\n#', ' ', '\n', '_*', '](', 'a'):
            for text in (piece * (most // len(piece)), EXAMPLE + piece * ((most - len(EXAMPLE)) // len(piece))):
                with self.subTest(piece=piece):
                    begun = time.monotonic()
                    script.check(script.Request(TITLE, text, VIEW))
                    self.assertLess(time.monotonic() - begun, 4)

    def test_words_of_the_writer_stay_words(self):
        self.assertEqual(script.quote('a `b`\n@everyone <img>\x1b[31m'), '`a b @everyone <img> [31m`')

    def test_as_a_command(self):
        with tempfile.TemporaryDirectory() as folder:
            draft = Path(folder, 'request.md')
            for text, code, wanted in ((EXAMPLE, 0, '0 missing, 0 advice.'), (TEMPLATE, 1, 'MISSING  The first lines.')):
                draft.write_text(text, encoding='utf-8')
                for given, sent in ((str(draft), None), ('-', text)):
                    done = subprocess.run([sys.executable, str(SCRIPT), given, '--title', TITLE, '--base', 'HEAD'], input=sent, capture_output=True, encoding='utf-8', cwd=ROOT)
                    self.assertEqual((done.returncode, done.stderr), (code, ''))
                    self.assertIn(wanted, done.stdout)

    def test_a_request_that_is_on_GitHub(self):
        pull = {'title': TITLE, 'body': None, 'user': {'login': 'somebody'}, 'head': {'ref': 'release-mine', 'repo': None}}
        asked = []

        def said(*command):
            asked.append(command)
            return 'engine/view/lights.cpp\n' if '--paginate' in command else json.dumps(pull)
        with patch.object(script, 'said', said), redirect_stdout(io.StringIO()) as out:
            self.assertEqual(script.main(['--pull', '7']), 1)
        self.assertIn('MISSING  Your own work.', out.getvalue())  # a fork that is gone, so its name makes it no release
        self.assertEqual({command[:2] for command in asked}, {('gh', 'api')})  # and it only reads
        self.assertFalse([word for command in asked for word in command if word in ('-X', '--method', '-f', '-F', '--field', '--raw-field', '--input')])


class FormTests(unittest.TestCase):
    def test_every_form_that_a_page_names_is_there(self):
        known = {form.name for form in FORMS}
        self.assertEqual(known, {'bug.yml', 'idea.yml', 'config.yml'})
        for path in (ROOT / 'CONTRIBUTING.md', ROOT / 'README.md', ROOT / 'docs/releases/pre-releases.md', *FORMS):
            for name in re.findall(r'issues/new\?template=([\w.-]+)', path.read_text(encoding='utf-8')):
                with self.subTest(page=path.name, form=name):
                    self.assertIn(name, known)

    def test_links_in_forms_lead_somewhere(self):
        for form in FORMS:
            for name in re.findall(rf'https://github\.com/{re.escape(script.OURS)}/blob/main/([\w./-]+)', form.read_text(encoding='utf-8')):
                with self.subTest(form=form.name, link=name):
                    self.assertTrue((ROOT / name).is_file())


if __name__ == '__main__':
    unittest.main()
