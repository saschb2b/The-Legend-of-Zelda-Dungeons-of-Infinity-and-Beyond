"""The website that platforms/site.py puts together."""
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from platforms import build, site

HERE = re.compile(r'''(?:(?:src|srcset|href)="|url\(|['`])((?:\.\./)*(?:media|fonts)/[^"')`?]*|(?:\.\./)*[\w-]+\.(?:css|js|svg))''')
FILES = {f'{build.NAME}-{file}' for file in ('Android.apk', 'Linux.zip', 'macOS.zip', 'PortMaster.zip', 'Windows.zip')}


class SiteTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.site = self.folder / 'site'
        self.game, self.beta = self.folder / 'game', self.folder / 'beta'
        self.write(self.game, {'index.html': 'The game', 'licenses.txt': 'Its licences'})
        self.write(self.beta, {'index.html': 'The next version'})

    def write(self, folder, files):
        for name, text in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(text)

    def test_the_game_lies_beside_the_pages(self):
        self.write(self.folder / 'web', {'index.html': 'Version @@VERSION@@', 'play/switch.html': 'Not yet'})
        self.write(self.site, {'old.html': 'From the last time'})
        with mock.patch.object(site, 'ROOT', self.folder):
            site.stage(self.site, '3.0.0-beta.2', self.game, self.beta)
        self.assertEqual({str(file.relative_to(self.site)): file.read_text() for file in self.site.rglob('*') if file.is_file()}, {
            'index.html': 'Version 3.0.0-beta.2', 'play/index.html': 'The game', 'play/licenses.txt': 'Its licences', 'play/switch.html': 'Not yet',
            'beta/index.html': 'The next version'})

    def test_the_home_page_leads_to_files_that_a_release_has(self):
        text = (site.ROOT / 'web/home.js').read_text()
        named = {f'{build.NAME}-{file}' for file in re.findall(r"own\('([\w.]+)'\)", text)}
        self.assertEqual(named, FILES)
        self.assertEqual({file.replace('@@VERSION@@', '') for file in re.findall(r'[\w-]+\.(?:zip|apk)\b', (site.ROOT / 'web/index.html').read_text())} - FILES, set())

    def test_everything_that_the_pages_show_is_there(self):
        site.stage(self.site, '3.0.0', self.game, self.beta)
        for name in ('index.html', 'home.css', 'home.js', 'play/switch.html'):
            text = (self.site / name).read_text()
            self.assertNotIn('@@', text)
            for reference in set(HERE.findall(text)):
                with self.subTest(file=name, reference=reference):
                    folder = (self.site / name).parent
                    while reference.startswith('../'):
                        folder, reference = folder.parent, reference[3:]
                    self.assertTrue(any(folder.glob(re.sub(r'\$\{\w+\}', '*', reference))))

    def test_everything_in_media_is_shown(self):
        text = ''.join((site.ROOT / 'web' / name).read_text() for name in ('index.html', 'home.js'))
        shown = [re.escape(name) for name in re.findall(r'media/([^"\'`\s]+)', text)]
        shown = [re.compile(re.sub(r'\\\$\\\{\w+\\\}', r'\\w+', name)) for name in shown]
        for file in (site.ROOT / 'web/media').iterdir():
            with self.subTest(file=file.name):
                self.assertTrue(any(name.fullmatch(file.name) for name in shown))


if __name__ == '__main__':
    unittest.main()
