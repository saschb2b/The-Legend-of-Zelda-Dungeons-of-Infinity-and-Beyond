"""The entries of the next release (changelog.d/), what a release makes of them, and the pages for players (docs/releases/)."""
import re
import tempfile
import unittest
from pathlib import Path

import changelog
import release_notes

ROOT = Path(__file__).resolve().parents[2]
LOG = '# Changelog\n\nIntro.\n\n## Unreleased\n\n## [2.2.4](https://example.org/v2.2.4) - 2026-12-22\n\n- Old. Kept.\n'
PICTURE = re.compile(r'<img src="([^"]+)"[^>]* alt="([^"]*)"|!\[([^\]]*)\]\(([^)]+)\)')


class ChangelogTests(unittest.TestCase):
    def folder(self, **files):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        root = Path(place.name)
        for name, text in ({'CHANGELOG.md': LOG, 'changelog.d/README.md': '# How\n'} | {key.replace('__', '/') + '.md': text for key, text in files.items()}).items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding='utf-8')
        return root

    def test_a_release_moves_all_entries_in_the_order_of_the_areas(self):
        root = self.folder(**{'changelog.d__fixes__crash': '- **No crash.** Repaired.\n', 'changelog.d__village__b': '- **A hall.** With\n  machines.\n',
                              'changelog.d__village__a': '- **Roofs.** Of slates.\n- **Doors.** Open.\n'})
        self.assertEqual(list(changelog.problems(root)), [])
        self.assertEqual(changelog.release('3.0.0-beta.1', root, '2026-12-25'), 3)
        self.assertEqual((root / 'CHANGELOG.md').read_text(encoding='utf-8'), (
            '# Changelog\n\nIntro.\n\n## Unreleased\n\n## 3.0.0-beta.1 (2026-12-25)\n\n### Rebel Village and its arcade\n\n- **Roofs.** Of slates.\n'
            '- **Doors.** Open.\n- **A hall.** With\n  machines.\n\n### Fixes\n\n- **No crash.** Repaired.\n\n'
            '## [2.2.4](https://example.org/v2.2.4) - 2026-12-22\n\n- Old. Kept.\n'))
        self.assertEqual([path.name for path in (root / 'changelog.d').rglob('*')], ['README.md'])
        self.assertEqual(changelog.unreleased(root), '')
        self.assertRaises(SystemExit, changelog.release, '3.0.0-beta.2', root)  # nothing new

    def test_no_version_twice_and_no_wrong_entry(self):
        root = self.folder(**{'changelog.d__looks__rain': '- **Rain.** Wet.\n'})
        self.assertRaises(SystemExit, changelog.release, '2.2.4', root)
        wrong = {'changelog.d__looks__plain': 'Rain.\n', 'changelog.d__looks__margin': '- **Rain.** Wet\nand cold.\n', 'changelog.d__looks__gap': '- **A.** B.\n\n- **C.** D.\n',
                 'changelog.d__looks__thin': '- **A.** B.\n- C. D.\n', 'changelog.d__combat__x': '- **A.** B.\n', 'changelog.d__loose': '- **A.** B.\n'}
        for name, text in wrong.items():
            with self.subTest(name):
                root = self.folder(**{name: text})
                self.assertTrue(list(changelog.problems(root)))
                self.assertRaises(SystemExit, changelog.release, '3.0.0', root)
                self.assertEqual((root / 'CHANGELOG.md').read_text(encoding='utf-8'), LOG)

    def test_what_a_version_has_told_is_no_news(self):
        news = {'changelog.d__looks__rain': '- **Rain.** Wet\n  and cold.\n- **Snow.** White.\n'}
        root = self.folder(**news)
        changelog.release('3.0.0-beta.1', root)
        merged = self.folder(CHANGELOG=(root / 'CHANGELOG.md').read_text(encoding='utf-8'), **news, **{'changelog.d__looks__sun': '- **Snow.** Gone.\n'})  # git did not know that the release has taken them
        found = list(changelog.problems(merged))
        self.assertEqual(['- **Rain.** Wet', '- **Snow.** White.'], [one.partition('CHANGELOG.md: ')[2] for one in found])

    def test_the_section_of_a_version_in_both_forms_of_its_heading(self):
        text = LOG.replace('## [2.2.4]', '## 3.0.0-beta.10 (2027-01-02)\n\nTen.\n\n## 3.0.0-beta.1 (2026-12-25)\n\nOne.\n\n## [2.2.4]')
        self.assertEqual([changelog.section(text, version) for version in ('3.0.0-beta.1', '3.0.0-beta.10', '2.2.4', '3.0.0', '2.2')],
                         ['One.', 'Ten.', '- Old. Kept.', None, None])

    def test_the_draft_of_a_page_shows_highlights_and_folds_the_rest(self):
        text = LOG.replace('## [2.2.4]', '## 3.0.0 (2027-01-10)\n\nThe news\nin short.\n\n### Highlights\n\n- **Rain falls.** Into puddles,\n  see [how](docs/RAIN.md).\n\n'
                           '### Looks and sound\n\n- **Moss.** Green.\n- **Grass bends\n  over.** Yes.\n\n### Fixes\n\n- **No crash.** Repaired.\n- **Doors close**, if one waits.\n\n## [2.2.4]')
        root = self.folder()
        (root / 'CHANGELOG.md').write_text(text, encoding='utf-8')
        page = changelog.notes('3.0.0', root)
        self.assertIn('### Rain falls.\n\n<p align="center"><img src="../images/v3.0.0/TODO.jpg"', page)
        self.assertIn('The news in short.', page)
        self.assertIn('Into puddles, see [how](../RAIN.md).', page)
        self.assertIn('<summary><b>Looks and sound</b> (2)</summary>\n\n- Moss.\n- Grass bends over.\n\n</details>', page)
        self.assertTrue(page.endswith('## 🔧 Fixes\n\n- No crash.\n- Doors close.\n'))
        self.assertRaises(SystemExit, changelog.notes, '2.2.4', root)  # nobody chose its highlights

    def test_a_list_counts_its_entries(self):
        page = '# 1\n\n<details markdown>\n<summary><b>Looks</b> (7)</summary>\n\n- One.\n- Two - or three.\n\n</details>\n\n<details markdown>\n<summary><b>Sound</b> (1)</summary>\n\n</details>\n\n- (4) more\n'
        self.assertEqual(page.replace('(7)', '(2)').replace('(1)', '(0)'), changelog.counted(page))

    def test_the_highlights_come_first_and_nothing_is_said_twice(self):
        root = self.folder(**{'changelog.d__looks__a': '- **Rain falls.** Into\n  puddles.\n- **Moss.** Green.\n', 'changelog.d__fixes__b': '- **No crash.** Repaired.\n'})
        changelog.release('3.0.0', root, '2027-01-10')
        self.assertRaises(SystemExit, changelog.choose, '3.0.0', 'News.', [['Snow']], root)
        changelog.choose('3.0.0', 'News.', [['No crash.', 'Rain']], root)
        self.assertEqual(changelog.section((root / 'CHANGELOG.md').read_text(encoding='utf-8'), '3.0.0'),
                         'News.\n\n### Highlights\n\n- **No crash.** Repaired.\n- **Rain falls.** Into\n  puddles.\n\n### Looks and sound\n\n- **Moss.** Green.')
        self.assertIn('\n\n## [2.2.4]', (root / 'CHANGELOG.md').read_text(encoding='utf-8'))

    def test_the_text_of_a_release_has_the_addresses_of_its_tag(self):
        root = self.folder(**{'docs__releases__v3.0.0': '# Title\n\n<p><img src="../images/v3.0.0/a.jpg" alt="A"></p>\n\n[Saves](pre-releases.md#saves), [Platforms](../PLATFORMS.md), '
                                                        '[Log](../../CHANGELOG.md), [Site](https://example.org/a.md)\n'})
        raw, files = release_notes.RAW + '/v3.0.0/docs/', changelog.PLACE + '/blob/v3.0.0/'
        self.assertEqual(release_notes.text_of('v3.0.0', root),
                         f'<p><img src="{raw}images/v3.0.0/a.jpg" alt="A"></p>\n\n[Saves]({files}docs/releases/pre-releases.md#saves), [Platforms]({files}docs/PLATFORMS.md), '
                         f'[Log]({files}CHANGELOG.md), [Site](https://example.org/a.md)\n')
        self.assertEqual(release_notes.text_of('v2.2.4', root), '- Old. Kept.\n')
        self.assertRaises(SystemExit, release_notes.text_of, 'v9.9.9', root)


class RepositoryTests(unittest.TestCase):
    def test_the_entries_of_the_next_release(self):
        self.assertEqual(list(changelog.problems()), [])
        self.assertIn(f'\n{changelog.UNRELEASED}\n', (ROOT / 'CHANGELOG.md').read_text(encoding='utf-8'))
        table = (ROOT / 'changelog.d/README.md').read_text(encoding='utf-8')
        self.assertEqual(re.findall(r'^ *\| `(\w+)` \| ([^|]+?) \|', table, re.M), list(changelog.AREAS.items()))

    def test_the_pages_of_the_releases(self):
        log, overview = ((ROOT / name).read_text(encoding='utf-8') for name in ('CHANGELOG.md', 'docs/releases/overview.md'))
        for path in sorted((ROOT / 'docs/releases').glob('v*.md')):
            with self.subTest(path.name):
                page = path.read_text(encoding='utf-8')
                self.assertIsNotNone(changelog.section(log, path.stem[1:]))
                self.assertIn(f']({path.name})', overview)
                self.assertNotIn('TODO', page)
                self.assertTrue(PICTURE.search(page))
                for found in PICTURE.finditer(page):
                    self.assertTrue((path.parent / (found[1] or found[4])).is_file(), found[0])
                    self.assertGreater(len(found[2] or found[3]), 20, 'a picture says what is in it')
                texts = [found[2] or found[3] for found in PICTURE.finditer(page)]
                self.assertEqual(len(texts), len({*texts}), 'two pictures say the same')
                self.assertEqual(page.count('<details'), page.count('</details>'))
                for count, body in re.findall(r'</b> \((\d+)\)</summary>\n\n(.*?)\n\n</details>', page, re.S):
                    self.assertEqual(int(count), len(re.findall(r'^- ', body, re.M)))


if __name__ == '__main__':
    unittest.main()
